#!/usr/bin/env python3
"""What planets, suns and nebulae do to ships and shots, on either server.

    python tools/stock_world.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --scene planet|sun|nebula|tow --out DIR [--port PORT]

planet: shots at a ship behind a planet and at the same ship in the open, then into the
planet. sun: along it, low, one ship with its shields up and one without. nebula: a
minute in the one that burns, the same. tow: a tractor beam on a ship at rest and on one
that flies. What was seen goes to steps.json and the screen.
"""

import argparse
import json
import math
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_controls                                       # noqa: E402
import stock_lab                                            # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GALAXY, SOVEREIGN, VORCHA, MARAUDER = 3, 5, 7, 9


class Table:
    """A server and the original clients on it."""

    def __init__(self, a, system, seats=0):
        os.makedirs(a.out)
        self.a, self.system, self.seats = a, system, seats
        self.games, self.server, self.dedi, self.found = [], None, None, {}
        self.words = []                     # more of our server's command line
        self.settings = None                # of the original host, lines of its options
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        stock_lab.FIRST_WINDOW, stock_lab.MINIMIZE = 2 * a.lane, stock_lab.minimized()

    def path(self, name):
        return os.path.join(self.a.out, name)

    def start(self, game, own="127.0.0.1"):
        os.environ["OPENBC_GAME_ADDRESS"] = own
        game.together = self.games
        game.__enter__()
        self.games.append(game)
        return game

    def __enter__(self):
        a = self.a
        if a.server == "stock":
            orders = {"seats": self.seats} if self.seats else {}
            self.dedi = self.start(stock_lab.dedi(a.lab, self.path("server.log"),
                                                  a.launcher, self.system,
                                                  settings=self.settings, **orders))
            if not self.dedi.state("hosting", 60):
                self.__exit__()
                raise SystemExit("the original server did not start")
            return self
        self.start_ours(*self.words,
                        *(["--max", str(self.seats + 1)] if self.seats else []))
        return self

    def start_ours(self, *words):
        """Our server, with these words of the command line besides the usual ones."""
        a = self.a
        self.server = subprocess.Popen(
            [os.path.abspath(os.path.join(a.bin, "openbc-server.exe")), "-p", str(a.port),
             "--no-master", "--bind", "127.0.0.1",
             "--data", os.path.abspath(os.path.join(a.bin, "data", "vanilla-1.1")),
             "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json"),
             *words,
             "--log-file", self.path("server.log"), "-v", "--system", str(self.system),
             "-m", "Multiplayer.Episode.Mission1.Mission1"],
            cwd=ROOT, env=dict(os.environ, __COMPAT_LAYER="RunAsInvoker"),
            stdin=subprocess.DEVNULL, stdout=open(self.path("server.out"), "w"),
            stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        time.sleep(1)

    def __exit__(self, *_):
        stopped = stock_controls.close_all(
            [g.__exit__ for g in reversed(self.games)]
            + ([self.server.kill, self.server.wait] if self.server else []))
        with open(self.path("steps.json"), "w", encoding="utf-8") as f:
            json.dump(self.found, f, indent=1)
        for what, came in self.found.items():
            print(f"{what}: {came}")
        if stopped:
            raise stopped

    def player(self, name, ship, at, copy="client", own="127.0.0.1", lab=None):
        game = self.start(stock_lab.client(
            lab or self.a.lab, self.path(name.lower() + ".log"), self.a.launcher,
            "127.0.0.1", name, copy, ship=ship, at=at, do="hold", team=0), own)
        self.found[f"{name} got in"] = bool(game.state("flying", 60))
        return game

    def watch(self, seconds):
        end = time.time() + seconds
        while time.time() < end:
            for game in self.games:
                game.poll()
            time.sleep(0.1)


def health(game, name):
    ship = game.last("ship", name)
    return None if ship is None else f"hull {ship[12]} shields {ship[13]}".replace("*", "100")


def again(table, *moves):
    """Everybody named gives up the ship and gets the next one at another place."""
    for game, at in moves:
        game.order(at=at)
        game.act("selfdestruct")
    table.watch(26)
    for game, _ in moves:
        table.found.setdefault("back again", []).append(
            game.last("state")[3] == "flying")


def shoot(table, alpha, beta, what):
    table.found[f"{what}: aimed"] = alpha.act("target Beta")
    for weapon, hold in (("primary", 5), ("secondary", 1)):
        alpha.act(f"fire {weapon} 1")
        table.watch(hold)
        alpha.act(f"fire {weapon} 0")
        table.watch(8)
        table.found[f"{what}: Beta after {weapon}"] = [health(g, "Beta")
                                                       for g in (alpha, beta)]


def planet(table):
    """Planet 4 of Multi2 is at (777, 500, 128), 110 to its surface."""
    alpha = table.player("Alpha", VORCHA, "777 455 236")
    beta = table.player("Beta", SOVEREIGN, "777 545 236", "client2", "127.0.0.2")
    table.watch(5)
    shoot(table, alpha, beta, "behind the planet")
    again(table, (alpha, "777 455 250"), (beta, "777 545 250"))
    shoot(table, alpha, beta, "in the open")
    again(table, (alpha, "740 385 50"))
    alpha.order(often=1)            # to see where it ends
    before = time.time()
    table.found["score before"] = alpha.last("scores")[3]
    alpha.act("fly 100")
    lost = alpha.wait(lambda f: f[2] == "ship" and f[3] == "Alpha" and f[14] == "1" and
                      float(f[1]) > before, 60)
    way = [[float(x) for x in f[6:9]] for f in alpha.lines if f[2] == "ship" and f[3] == "Alpha" and
           float(f[1]) > before]
    last = lost and [float(x) for x in lost[6:9]] or way[-1]
    table.found["flown into the planet"] = [
        bool(lost), "at", last, "from its centre",
        round(math.dist(last, (777, 500, 128)), 2)]
    table.watch(3)
    table.found["score after"] = [g.last("scores")[3] for g in (alpha, beta)]
    table.found["messages"] = [f[3:] for f in alpha.lines if f[2] == "message" and
                               float(f[1]) > before]


def burn(table, alpha, beta, seconds):
    beta.act("alert 0")
    table.watch(3)
    table.found["moved over"] = [f[3] for g in (alpha, beta) for f in g.lines
                                 if f[2] == "moved over"]
    for n in range(seconds // 5 + 1):
        table.found[f"after {5 * n} s"] = [health(alpha, "Alpha"), health(beta, "Beta"),
                                           beta.last("ship", "Beta")[6:9]]
        table.watch(5)


def sun(table):
    """Star 10 of Multi4 is at (557, -662, -135), 139 to its surface; the glow burns up
    to 125 above that, and the game puts nobody into it. Both ships fly in from outside,
    side by side, and pass 60 to 70 above the surface after about 25 s."""
    alpha = table.player("Alpha", VORCHA, "393 -862 -235")
    beta = table.player("Beta", SOVEREIGN, "409 -862 -235", "client2", "127.0.0.2")
    alpha.act("fly 100")
    beta.act("fly 100")
    burn(table, alpha, beta, 55)


def nebula(table):
    alpha = table.player("Alpha", VORCHA, "50 0 0")
    beta = table.player("Beta", SOVEREIGN, "50 25 0", "client2", "127.0.0.2")
    burn(table, alpha, beta, 60)


def look(table, alpha, beta, what, times, every=4):
    """How far apart they are, how fast both go and what Alpha's batteries hold."""
    rows = []
    for _ in range(times):
        table.watch(every)
        a, b = alpha.last("ship", "Alpha"), beta.last("ship", "Beta")
        gap = math.dist([float(x) for x in a[6:9]], [float(x) for x in b[6:9]])
        speed = [round(math.hypot(*map(float, s[9:12])), 2) for s in (a, b)]
        gear = alpha.last("gear", "Alpha")[4]
        rows.append([round(gap, 1), *speed, alpha.act("battery"),
                     gear.partition("tractor=")[2].split()[0]])
    table.found[what] = rows


def tow(table):
    """A Marauder and a Galaxy ahead of it: at rest, then with either of them flying."""
    alpha = table.player("Alpha", MARAUDER, "0 0 0")
    beta = table.player("Beta", GALAXY, "0 50 0", "client2", "127.0.0.2")
    table.watch(5)
    table.found["aimed"] = alpha.act("target Beta")
    look(table, alpha, beta, "before", 1)
    table.found["beam on"] = alpha.act("tow 1")
    look(table, alpha, beta, "towing one at rest", 10)
    beta.act("fly 100")
    look(table, alpha, beta, "it tries to get away", 6)
    table.found["beam off"] = alpha.act("tow 0")
    look(table, alpha, beta, "let go", 3)
    beta.act("fly 0")
    alpha.act("fly 100")
    look(table, alpha, beta, "Alpha flies without the beam", 3)
    alpha.act("tow 1")
    look(table, alpha, beta, "Alpha flies with the beam", 3)


SCENES = {"tow": (tow, 3), "planet": (planet, 2), "sun": (sun, 4), "nebula": (nebula, 6)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--scene", choices=sorted(SCENES), required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    scene, system = SCENES[a.scene]
    with Table(a, system) as table:
        scene(table)
        table.found["crashes"] = sum(g.crashes() for g in table.games)
        table.found["pilot errors"] = sorted({f[3] for g in table.games for f in g.lines
                                              if f[2] == "error"})


if __name__ == "__main__":
    main()
