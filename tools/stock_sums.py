#!/usr/bin/env python3
"""Whether the figure a ship sends with its whole position stays the same through a long
fight: two stock clients of given kinds fight on our server, blow themselves up now and
then to get new ships, and move everything a player can move.

    OPENBC_NO_DRAW=64 OPENBC_GAME_SPEED=4 python tools/stock_sums.py LAB \\
        --launcher openbc-play.exe --bin build-win --ships A B --out DIR [--minutes M]

Minutes are of the games' time. Our server notes each value a ship sends that differs
from the last one of that player, so a value that ever changes is in its log. sums.json
has, for each kind, the values heard, how long it flew, how many ships it was given, how
many seconds it had a damaged system, and whether anybody was thrown out. Loopback only.
"""
import argparse
import json
import os
import re
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_clock                                           # noqa: E402
import stock_lab                                            # noqa: E402
from stock_world import ROOT, Table                         # noqa: E402

# What a player can move while flying; a ship without the thing says so and flies on.
MOVES = ("power Shield_Generator 125", "power Sensor_Array 0", "ammo 1", "spread 1",
         "phasers 1", "cloak 1", "alert 0", "cloak 0", "alert 2", "ammo 0",
         "power Shield_Generator 100", "spread 0", "phasers 0", "power Sensor_Array 100")
# Kinds with a second torpedo type, and those with no torpedoes at all: asked for what it
# has not got, a game ends.
TWO_TYPES, NO_TORPEDOES = (1, 5, 7), (9, 15, 16)


def moves(kind):
    return [m for m in MOVES
            if not (m.startswith("ammo") and kind not in TWO_TYPES)
            and not (m.startswith("spread") and kind in NO_TORPEDOES)]


class Fight(Table):
    """Our server behind the launcher, which gives it the games' clock."""

    def __exit__(self, *came):
        if self.server:         # ending the launcher alone leaves the server running
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(self.server.pid)],
                           capture_output=True, check=False)
        return super().__exit__(*came)

    def start_ours(self, *words):
        a = self.a
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as free:
            free.bind(("127.0.0.1", a.port))    # an old server here would be flown against
        own = {k: v for k, v in os.environ.items() if k not in
               ("OPENBC_GAME_PORT", "OPENBC_GAME_ADDRESS", "OPENBC_NO_DRAW",
                "OPENBC_FRAME_LOG")}
        self.server = subprocess.Popen(
            [os.path.abspath(a.launcher), os.path.abspath(os.path.join(a.bin, "openbc-server.exe")),
             "-p", str(a.port), "--no-master", "--bind", "127.0.0.1",
             "--data", os.path.abspath(os.path.join(a.bin, "data", "vanilla-1.1")),
             "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json"),
             "--log-file", self.path("server.log"), "-v", "--system", str(self.system),
             "-m", "Multiplayer.Episode.Mission1.Mission1"],
            cwd=ROOT, env=own, stdin=subprocess.DEVNULL,
            stdout=open(self.path("server.out"), "w"), stderr=subprocess.STDOUT)
        time.sleep(1)


def heard(server_log):
    """{species: [values]} as our server noted them, and how often somebody was put out."""
    with open(server_log, encoding="latin-1") as f:
        text = f.read()
    values = {}
    for value, species in re.findall(r"ship data checksum (0x[0-9a-f]+), species (\d+)",
                                     text):
        values.setdefault(int(species), set()).add(value)
    return {k: sorted(v) for k, v in values.items()}, text.count("thrown out")


def flew(pilot_log, name):
    """Game seconds this copy was flying, ships it was given, and reports of its own
    ship with a damaged system in them."""
    seconds, ships, damaged = 0.0, 0, 0
<<<<<<< HEAD
    since, ident = None, None
=======
    since, ident, when = None, None, 0.0
>>>>>>> origin/main
    with open(pilot_log, encoding="latin-1") as f:
        for line in f:
            row = line.rstrip("\n").split("\t")
            if len(row) < 4:
                continue
            when = float(row[1])
            if row[2] == "state":
                if since is not None:
                    seconds += when - since
                since = when if row[3] == "flying" else None
                ships += row[3].startswith("ship ")
            elif row[2] == "ship" and row[3] == name:
                ident = row[4]
            elif row[2] == "parts" and row[3] == ident:
                damaged += any(c.isdigit() for c in "|".join(row[5:]))
<<<<<<< HEAD
=======
    if since is not None:                       # still flying when the log ends
        seconds += when - since
>>>>>>> origin/main
    return round(seconds), ships, damaged


def fight(table, a):
    games = []
    for name, own, copy, ship, at in (("Alpha", "127.0.0.1", "client", a.ships[0], "0 0 0"),
                                      ("Beta", "127.0.0.2", "client2", a.ships[1], "0 30 0")):
        game = table.start(stock_lab.client(
            a.lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="attack", team=0), own)
        if not game.state("flying", 90):
            raise SystemExit(f"{name} did not fly")
        games.append(game)
    end = game_clock.now() + 60 * a.minutes
    turn = 0
    while game_clock.now() < end:
        for game, kind in zip(games, a.ships):
            own = moves(kind)
            game.act(own[turn % len(own)], 5)
        turn += 1
        if turn % 8 == 0:                       # each in turn, every other time
            games[turn // 8 % 2].act("selfdestruct", 5)
        game_clock.sleep(6)
        for game in games:
            game.poll()
            if game.process.poll() is not None:
                raise SystemExit("a game ended")


def faults(found):
    """What keeps a fight from counting: a kind with no value heard or with two, one
    that never flew or took no damage or got no second ship, or a player put out."""
    lines = [f"{found['thrown out']} thrown out"] if found["thrown out"] else []
    for name in ("Alpha", "Beta"):
        side = found[name]
        if len(side["values"]) != 1:
            lines.append(f"{name}: values {side['values']}")
        if not side["seconds flown"] or side["ships"] < 2 or not side["reports with damage"]:
            lines.append(f"{name}: too little happened to it")
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--ships", type=int, nargs=2, required=True)
    ap.add_argument("--minutes", type=float, default=20)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args(argv)
    a.server = "ours"
    with Fight(a, 3) as table:
        fight(table, a)
    values, out = heard(table.path("server.log"))
    found = {"thrown out": out}
    for name, kind in zip(("Alpha", "Beta"), a.ships):
        seconds, ships, damaged = flew(table.path(f"{name}.log"), name)
        found[name] = {"kind": kind, "values": values.get(kind, []), "seconds flown": seconds,
                       "ships": ships, "reports with damage": damaged}
    with open(table.path("sums.json"), "w", encoding="utf-8") as f:
        json.dump(found, f, indent=1)
    print(json.dumps(found))
    for line in faults(found):
        print(line, file=sys.stderr)
    return 1 if faults(found) else 0


if __name__ == "__main__":
    sys.exit(main())
