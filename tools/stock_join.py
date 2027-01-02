#!/usr/bin/env python3
"""Join as a player does from the main menu, through the game's own LAN browser (LAB-06).

The client starts with no server named. The pilot opens the multiplayer pane,
chooses LAN, searches, picks the game it finds and starts; the search stays on
this PC (tools/steady_clock). Then it takes a ship.

    stock_join.py LAB --launcher openbc-play.exe --bin DIR --out DIR
                      [--server ours|stock] [--port N] [--mission 1|2|3|5]
                      [--server-port N] [--restart] [--password right|wrong]

--port is where every game of the flight is sent in place of 22101; --server-port puts
the server alone elsewhere, so that the searching client has to find it on the network.
--restart ends the server and starts it again before the client searches. --password
gives the server a fixed test word and the client that word or another.

Run it through the lab's queue for fights, like any other.
"""
import argparse
import contextlib
import glob
import json
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_controls                                       # noqa: E402
import stock_lab                                            # noqa: E402

ROOT = stock_controls.ROOT
# A round's limits, as stock_lab's original and our command line take them: 5 minutes with
# 2 in score, 2 kills, and kills with none. Without one: no time limit, score with none.
LIMITS = {"none": {}, "score": {"time": 5, "frags": 2},
          "kills": {"frags": 2, "points": 0}, "nokills": {"points": 0}}


def limit_words(limits):
    """Those limits for our server's command line."""
    return [*(["--time-limit", str(limits["time"])] if "time" in limits else []),
            *(["--frag-limit", str(limits["frags"])] if "frags" in limits else []),
            *(["--kill-limit"] if limits.get("points") == 0 else [])]


STEPS = ("menu", "join", "lan", "search", "found", "start", "in", "ship")
SHIP = 3            # the species the player takes, unless --ship says another
PASSWORD, WRONG = "openbc", "notit"             # test words, no one's secret
# Where --server-port may put a server: inside what the game's search asks (22101 to
# 22201), and away from every port a server of ours is kept on.
SERVER_PORTS = range(22140, 22200)
# What our server writes when it will not have a ship, or a player.
REJECTED = re.compile(r"slot=(\d+) .*(ship created|chose a) .*rejecting")
ACCEPTED = re.compile(r"slot=(\d+) ship initialized: (.+?) \(species=(\d+),")
REFUSED = re.compile(r"slot=(\d+) refused: (.*)")
SLOT = re.compile(r"-> slot (\d+) ")
WITNESS = re.compile(r"slot=(\d+) player name: Witness")


def class_name(data, species):
    """What the server's own data calls this species: the same number is another ship in
    each mod. None if the data has no such ship."""
    for path in glob.glob(os.path.join(data, "ships", "*", "ship.json")):
        with open(path, encoding="utf-8") as f:
            ship = json.load(f)
        if ship.get("species_id") == species:
            return ship.get("name")
    return None


def proof(log, spawns=1, ship=SHIP, name=None):
    """How far the player got (the witness apart), by our server's own log: a client that says it flies
    is no join. "ship accepted" takes `spawns` ships of the species taken and no
    rejection after the first of them."""
    said, ships, witness = "never connected", [], set()
    for line in log.splitlines():
        if SLOT.search(line):               # whoever had this seat is gone
            witness.discard(SLOT.search(line).group(1))
            said = "connected" if said == "never connected" else said
            continue
        if WITNESS.search(line):
            witness.add(WITNESS.search(line).group(1))
        for kind in (ACCEPTED, REJECTED, REFUSED):
            got = kind.search(line)
            if not got or got.group(1) in witness:
                continue
            if kind is ACCEPTED:
                ships.append((got.group(2), int(got.group(3))))
            elif kind is REJECTED:
                return "ship rejected"
            else:
                said = "refused: " + got.group(2).strip()
    if any(species != ship or (name and called != name) for called, species in ships):
        return "another ship than taken"
    return "ship accepted" if len(ships) >= spawns else said


def as_expected(result):
    """What the exit code says. A refusal counts only if the client got to the gate: one
    that never found the server proves nothing about it."""
    if result.get("expect") == "refused":
        return not result["flew"] and result["proof"].startswith("refused: ")
    if result.get("expect") == "kept out":      # it found the game and asked to be let in
        return not result["flew"] and "start" in result["reached"] and not result["crashes"]
    return joined(result)


def joined(result):
    """Does the run show a join? Ours: by the server's word. The original writes none, so
    by another player who saw the ship."""
    if not result["flew"] or result["missing"]:
        return False
    if result["server"] == "ours":
        return result["proof"] == "ship accepted"
    return result["seen"] == "seen by another"


def reached(lines):
    """The steps of the menu the pilot reports done, and the games it was shown."""
    done, games = [], []
    for f in lines:
        if f[2] != "join":
            continue
        if f[3] == "found":
            games.append(f[4])
        if f[3] not in done:
            done.append(f[3])
    return done, games


def rejoin_limit(step, seconds, wait):
    """How long a step after leaving may take: the game starts only once it has waited at
    the menu as long as it was asked to, so that is not the step's own time."""
    return seconds + (wait if step == "start" else 0)


@contextlib.contextmanager
def listening_on(port):
    """A game started inside takes `port` for 22101, whatever the others were told."""
    before = os.environ.get("OPENBC_GAME_PORT")
    os.environ["OPENBC_GAME_PORT"] = str(port)
    try:
        yield
    finally:
        if before is None:
            del os.environ["OPENBC_GAME_PORT"]
        else:
            os.environ["OPENBC_GAME_PORT"] = before


def wait_for_port(port, seconds=30):
    """The seconds until nobody holds the port: a server just ended lets go of it."""
    began = time.time()
    while stock_lab.port_taken(port):
        if time.time() - began > seconds:
            raise SystemExit(f"port {port} still held {seconds} s after the server ended")
        time.sleep(0.2)
    return round(time.time() - began, 1)


def run(a):
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    os.environ.pop("OPENBC_GAME_PORT", None)
    if a.port != stock_controls.PORT:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
    os.environ["OPENBC_GAME_ADDRESS"] = "127.0.0.1"
    stock_lab.FIRST_WINDOW, stock_lab.MINIMIZE = 2 * a.lane, stock_lab.minimized(a.minimize)
    games, programs = [], []

    def start(game):
        game.together = games
        game.__enter__()
        games.append(game)
        return game

    data = os.path.join(a.bin, "data", "vanilla-1.1")
    listen = a.server_port or a.port
    word = {None: None, "right": PASSWORD, "wrong": WRONG}[a.password]
    restarted = None

    def serve(log, out_name):
        """The server, started: our process, or the original's game that hosts."""
        if a.server == "ours":
            with open(path(out_name), "w", encoding="utf-8") as out:
                programs.append(subprocess.Popen(
                    [os.path.abspath(os.path.join(a.bin, "openbc-server.exe")),
                     *stock_lab.server_words(
                         ["-p", str(listen), "--no-master", "--bind", "127.0.0.1",
                          "--data", os.path.abspath(data), "--log-file", path(log),
                          "-n", "Cold join", "--system", "3",
                          "-m",
                          f"Multiplayer.Episode.Mission{a.mission}.Mission{a.mission}", "-v",
                          *(["--password", PASSWORD] if a.password else []),
                          *limit_words(LIMITS[a.limits])],
                         a.ours)],
                    cwd=ROOT, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL))
            time.sleep(1)
            return None
        with listening_on(listen):
            dedi = start(stock_lab.dedi(a.lab, path(log), a.launcher,
                                        mission=f"Mission{a.mission}",
                                        password=PASSWORD if a.password else None,
                                        **LIMITS[a.limits]))
        if not dedi.state("hosting", 40):
            raise SystemExit("the original server did not start")
        return dedi

    try:
        if a.restart:       # only the server this flight has just started is ended
            first = serve("server-before.log", "openbc-server-before.out")
            if first:
                games.remove(first)
                first.__exit__(None, None, None)
            else:
                stock_controls.end(programs.pop())
            restarted = {"port free after": wait_for_port(listen)}
        serve("server.log", "openbc-server.exe.out")
        # No -Client and no -IP: the player starts at the main menu. -Name only names them.
        player = start(stock_lab.StockGame(
            os.path.join(a.lab, "client"), ["-Name", "Stock"], path("alpha.log"), a.launcher,
            join="1", ship=a.ship, do="hold", team=0, box=word or ""))
        flew = player.state("flying", a.seconds)
        again, after = None, {}
        if flew and a.again:
            mark = len(player.lines)
            player.act(f"rejoin {a.again_wait}")
            left = time.time()
            # When each step was seen: from "start" to "in" is what a server's answer takes.
            for step, kind, what in (("start", "join", "start"), ("in", "join", "in"),
                                     ("flying", "state", "flying")):
                again = bool(player.wait(lambda f: f[2] == kind and f[3] == what
                                         and f in player.lines[mark:],
                                         rejoin_limit(step, a.seconds, a.again_wait)))
                after[step] = round(time.time() - left, 1) if again else None
            again = None not in after.values()      # a step not seen is not passed over
            flew = again
        # Somebody else has to see the ship: a game that says "flying" is its own word.
        seen = "not seen by another"
        if flew and os.path.isdir(os.path.join(a.lab, "client2")):
            os.environ["OPENBC_GAME_ADDRESS"] = "127.0.0.2"
            with listening_on(listen):     # it goes straight in, so it is told where
                witness = start(stock_lab.client(
                    a.lab, path("witness.log"), a.launcher, "127.0.0.1", "Witness",
                    "client2", password=PASSWORD if a.password else None,
                    ship=5, at="0 40 0", do="hold", team=0))
            if witness.wait(lambda f: f[2] == "ship" and f[3] == "Stock", a.seconds):
                seen = "seen by another"
        for game in games:
            game.poll()
        done, shown = reached(player.lines)
        listed = [f[3:6] for f in player.lines if f[2] == "listed"]    # mission, ping, players
        info = [f[3] for f in player.lines if f[2] == "info" and len(f) > 3]    # the panel
        result = dict(server=a.server, mission=a.mission, reached=done, shown=shown, listed=listed,
                      info=info, limits=a.limits,
                      flew=bool(flew), again=again, after_leaving=after,
                      crashes=player.crashes(),
                      missing=[s for s in STEPS if s not in done],
                      seen=seen, proof="not ours",
                      server_port=a.server_port, restart=restarted, password=a.password,
                      told=[f[3] for f in player.lines if f[2] == "told"])
    finally:
        stopped = stock_controls.close_all(
            [g.__exit__ for g in reversed(games)]
            + [lambda p=p: stock_controls.end(p) for p in programs])
        if stopped:
            raise stopped
    if a.server == "ours":          # its log is whole once it has ended
        with open(path("server.log"), encoding="utf-8", errors="replace") as f:
            log = f.read()
        named = data
        for at, word in enumerate(a.ours[:-1]):
            if word == "--data":
                named = a.ours[at + 1]
        result["ship"] = class_name(os.path.join(ROOT, named), a.ship)
        result["proof"] = proof(log, 2 if a.again else 1, a.ship, result["ship"])
    result["expect"] = "kept out" if a.password == "wrong" else a.expect
    result["joined"] = joined(result)
    with open(path("join.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=1)
    print(json.dumps(result))
    return 0 if as_expected(result) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True,
                    help="without it the search would go out on the network")
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", required=True)
    ap.add_argument("--server", choices=("ours", "stock"), default="ours")
    ap.add_argument("--ours", nargs=argparse.REMAINDER, default=[],
                    help="last: more options for our server, as --manifest of a mod")
    ap.add_argument("--ship", type=int, default=SHIP, help="the species the player takes")
    ap.add_argument("--expect", choices=("joined", "refused"), default="joined",
                    help="refused (ours only): 0 if the server's gate turned the player away")
    ap.add_argument("--mission", type=int, choices=(1, 2, 3, 5), default=1,
                    help="the mission of the game that is joined")
    ap.add_argument("--port", type=int, default=stock_controls.PORT)
    ap.add_argument("--server-port", type=int, choices=SERVER_PORTS, metavar="N",
                    help="the server listens here, 22140 to 22199; the client still "
                         "searches as ever")
    ap.add_argument("--restart", action="store_true",
                    help="end the server and start it again before the search")
    ap.add_argument("--password", choices=("right", "wrong"),
                    help="the server asks for a test word; the client gives it, or another")
    ap.add_argument("--limits", choices=tuple(LIMITS), default="none",
                    help="the round's limits on either server")
    ap.add_argument("--seconds", type=float, default=90)
    ap.add_argument("--minimize", action="store_true")
    ap.add_argument("--again-wait", type=float, default=0.0,
                    help="seconds more at the main menu before going in again")
    ap.add_argument("--lane", type=int, default=0, help="where its windows go, beside others")
    ap.add_argument("--again", action="store_true",
                    help="once flying, back to the main menu and in again in the same game")
    return run(ap.parse_args())


if __name__ == "__main__":
    sys.exit(main())
