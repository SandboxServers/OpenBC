#!/usr/bin/env python3
"""Join as a player does from the main menu, through the game's own LAN browser (LAB-06).

The client starts with no server named. The pilot opens the multiplayer pane,
chooses LAN, searches, picks the game it finds and starts; the search stays on
this PC (tools/steady_clock). Then it takes a ship.

    stock_join.py LAB --launcher openbc-play.exe --bin DIR --out DIR
                      [--server ours|stock] [--port N] [--mission 1|2|3|5]

Run it through the lab's queue for fights, like any other.
"""
import argparse
import json
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_controls                                       # noqa: E402
import stock_lab                                            # noqa: E402

ROOT = stock_controls.ROOT
STEPS = ("menu", "join", "lan", "search", "found", "start", "in", "ship")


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


def run(a):
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    os.environ.pop("OPENBC_GAME_PORT", None)
    if a.port != stock_controls.PORT:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
    os.environ["OPENBC_GAME_ADDRESS"] = "127.0.0.1"
    stock_lab.FIRST_WINDOW, stock_lab.MINIMIZE = 2 * a.lane, a.minimize
    games, programs = [], []

    def start(game):
        game.together = games
        game.__enter__()
        games.append(game)
        return game

    data = os.path.join(a.bin, "data", "vanilla-1.1")
    try:
        if a.server == "ours":
            with open(path("openbc-server.exe.out"), "w", encoding="utf-8") as out:
                programs.append(subprocess.Popen(
                    [os.path.abspath(os.path.join(a.bin, "openbc-server.exe")),
                     "-p", str(a.port), "--no-master", "--bind", "127.0.0.1",
                     "--data", os.path.abspath(data), "--log-file", path("server.log"),
                     "-n", "Cold join", "-m",
                     f"Multiplayer.Episode.Mission{a.mission}.Mission{a.mission}",
                     "-v"], cwd=ROOT, stdout=out,
                    stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL))
            time.sleep(1)
        else:
            dedi = start(stock_lab.dedi(a.lab, path("server.log"), a.launcher,
                                        mission=f"Mission{a.mission}"))
            if not dedi.state("hosting", 40):
                raise SystemExit("the original server did not start")
        # No -Client and no -IP: the player starts at the main menu. -Name only names them.
        player = start(stock_lab.StockGame(
            os.path.join(a.lab, "client"), ["-Name", "Stock"], path("alpha.log"), a.launcher,
            join="1", ship=3, do="hold", team=0))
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
                                         and f in player.lines[mark:], a.seconds))
                after[step] = round(time.time() - left, 1) if again else None
            again = None not in after.values()      # a step not seen is not passed over
            flew = again
        for game in games:
            game.poll()
        done, shown = reached(player.lines)
        listed = [f[3:6] for f in player.lines if f[2] == "listed"]    # mission, ping, players
        result = dict(server=a.server, mission=a.mission, reached=done, shown=shown, listed=listed,
                      flew=bool(flew), again=again, after_leaving=after,
                      crashes=player.crashes(),
                      missing=[s for s in STEPS if s not in done])
    finally:
        stopped = stock_controls.close_all(
            [g.__exit__ for g in reversed(games)]
            + [lambda p=p: stock_controls.end(p) for p in programs])
        if stopped:
            raise stopped
    with open(path("join.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=1)
    print(json.dumps(result))
    return 0 if flew and not result["missing"] else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True,
                    help="without it the search would go out on the network")
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", required=True)
    ap.add_argument("--server", choices=("ours", "stock"), default="ours")
    ap.add_argument("--mission", type=int, choices=(1, 2, 3, 5), default=1,
                    help="the mission of the game that is joined")
    ap.add_argument("--port", type=int, default=stock_controls.PORT)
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
