#!/usr/bin/env python3
"""Measure the shield bubble of a ship on the original server.

    python tools/shield_box.py LAB --launcher openbc-play.exe --ship 5 --out shields/

The bubble is an ellipsoid, sqrt(3) times the box of the ship's collision model, which no
script can read. Every hit on a shield lies on it, and the host writes each one down. So a
ship of the given species stands still at the middle of the map, a second player fires
phasers at it from fourteen sides, and the box that fits the hits goes to SHIP.json.

  shield_box.py --write shields/ data/vanilla-1.1     put the boxes into ships/*/hull.json
"""
import argparse
import json
import math
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402
from stock_controls import close_all                        # noqa: E402

FAR = 20.0
SIDES = [(x, y, z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1)
         if abs(x) + abs(y) + abs(z) in (1, 3)]
ROOT3 = math.sqrt(3.0)


def solve(rows, b):
    """Gaussian elimination with pivoting."""
    n = len(b)
    m = [r + [v] for r, v in zip(rows, b)]
    for c in range(n):
        p = max(range(c, n), key=lambda i: abs(m[i][c]))
        m[c], m[p] = m[p], m[c]
        for i in range(n):
            if i != c:
                f = m[i][c] / m[c][c]
                m[i] = [a - f * d for a, d in zip(m[i], m[c])]
    return [m[i][n] / m[i][i] for i in range(n)]


def fit(points):
    """Centre and half size of the ellipsoid, along the ship's own axes, through points:
    A x^2 + B y^2 + C z^2 + D x + E y + F z = 1, by least squares."""
    rows = [[x * x, y * y, z * z, x, y, z] for x, y, z in points]
    normal = [[sum(r[i] * r[j] for r in rows) for j in range(6)] for i in range(6)]
    k = solve(normal, [sum(r[i] for r in rows) for i in range(6)])
    centre = [-k[3 + i] / (2.0 * k[i]) for i in range(3)]
    scale = 1.0 + sum(k[i] * centre[i] ** 2 for i in range(3))
    half = [math.sqrt(scale / k[i]) for i in range(3)]
    worst = max(abs(math.sqrt(sum(((p[i] - centre[i]) / half[i]) ** 2 for i in range(3)))
                    - 1.0) for p in points)
    return centre, half, worst


def measure(a):
    os.makedirs(a.out, exist_ok=True)
    path = lambda name: os.path.join(a.out, f"{a.ship}-{name}")
    if a.port != 22101:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
    stock_lab.FIRST_WINDOW = 2 * a.lane
    stock_lab.MINIMIZE = True
    games = []

    def start(game, own="127.0.0.1"):
        os.environ["OPENBC_GAME_ADDRESS"] = own
        game.together = games
        game.__enter__()
        games.append(game)
        return game

    def watch(seconds):
        end = time.time() + seconds
        while time.time() < end:
            for game in games:
                game.poll()
            time.sleep(0.1)

    try:
        dedi = start(stock_lab.dedi(a.lab, path("server.log"), a.launcher, 3,
                                    survey=5, frags=100))
        if not dedi.state("hosting", 40):
            raise SystemExit("the original server did not start")
        beta = start(stock_lab.client(a.lab, path("beta.log"), a.launcher, name="Beta",
                                      copy="client2", ship=a.ship, at="0 0 0", do="hold"),
                     "127.0.0.2")
        if not beta.state("flying", 40):
            raise SystemExit("Beta got no ship")
        alpha = start(stock_lab.client(a.lab, path("alpha.log"), a.launcher, name="Alpha",
                                       ship=3, at=f"0 {-FAR:g} 0", do="hold"))
        if not alpha.state("flying", 40):
            raise SystemExit("Alpha got no ship")
        watch(3)
        for side in SIDES:
            far = FAR / math.sqrt(sum(v * v for v in side))
            alpha.act("place " + " ".join(f"{v * far:.3f}" for v in side))
            alpha.order(do="phasers", target="Beta")
            watch(4)
            alpha.order(do="hold")
            watch(1)
    finally:
        stopped = close_all([g.__exit__ for g in reversed(games)], every=True)
        if stopped:
            raise stopped
    points = []
    with open(path("server.log"), encoding="latin-1") as f:
        for line in f:
            w = line.rstrip("\n").split("\t")
            # who, weapon (0 = phaser), on the hull, damage, radius, point
            if len(w) > 9 and w[2] == "hit" and w[4] == "Beta" and w[6] == "0":
                points.append(tuple(float(v) for v in w[9].split()))
    if len(set(points)) < 12:
        raise SystemExit(f"only {len(set(points))} points on the shields")
    centre, half, worst = fit(points)
    box = {"low": [round(c - h / ROOT3, 4) for c, h in zip(centre, half)],
           "high": [round(c + h / ROOT3, 4) for c, h in zip(centre, half)],
           "points": len(points), "off": round(worst, 5)}
    with open(os.path.join(a.out, f"{a.ship}.json"), "w", encoding="utf-8") as f:
        json.dump(box, f)
    print(a.ship, box)


def write(folder, data):
    ships = os.path.join(data, "ships")
    for name in sorted(os.listdir(ships)):
        with open(os.path.join(ships, name, "ship.json"), encoding="utf-8") as f:
            species = json.load(f)["species_id"]
        found = os.path.join(folder, f"{species}.json")
        path = os.path.join(ships, name, "hull.json")
        if not os.path.exists(found) or not os.path.exists(path):
            print(f"{name}: not measured")
            continue
        with open(found, encoding="utf-8") as f:
            box = json.load(f)
        with open(path, encoding="utf-8") as f:
            shape = json.load(f)
        shape["shield_low"], shape["shield_high"] = box["low"], box["high"]
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(shape, f, indent=2)
            f.write("\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("lab", nargs="?")
    parser.add_argument("--ship", type=int)
    parser.add_argument("--out")
    parser.add_argument("--launcher")
    parser.add_argument("--port", type=int, default=22101)
    parser.add_argument("--lane", type=int, default=0)
    parser.add_argument("--write", nargs=2, metavar=("MEASURED", "DATA"))
    a = parser.parse_args()
    if a.write:
        write(*a.write)
    else:
        measure(a)


if __name__ == "__main__":
    main()
