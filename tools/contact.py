#!/usr/bin/env python3
"""Measure on a running original how near two ships come before they collide.

  contact.py LAB --ships 7,5 --out touch/ --launcher openbc-play.exe

A player in the second ship of --ships sits still; a player in the first is put ever
nearer to it from each of several sides, all attitudes as they started, until the game
reports a collision. Written to OUT/<a>-<b>.json: the distance of the ships' places for
each side, to within 0.02. Windows only, like the game.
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

# From behind, ahead, either side, above and below, and two ways aslant
SIDES = [(0, -1, 0), (0, 1, 0), (1, 0, 0), (-1, 0, 0), (0, 0, 1), (0, 0, -1),
         (1, -1, 0), (0, -1, 1)]
STEPS = (0.25, 0.02)        # first roughly, then again from just outside
FROM = 13.0                 # no two of the ships players fly reach this far


def measure(a):
    os.makedirs(a.out, exist_ok=True)
    mover, still = (int(n) for n in a.ships.split(","))
    name = f"{mover}-{still}"
    path = lambda file: os.path.join(a.out, f"{name}-{file}")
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
            time.sleep(0.05)

    found = {}
    try:
        dedi = start(stock_lab.dedi(a.lab, path("server.log"), a.launcher, 3, frags=100))
        if not dedi.state("hosting", 40):
            raise SystemExit("the original server did not start")
        beta = start(stock_lab.client(a.lab, path("beta.log"), a.launcher, name="Beta",
                                      copy="client2", ship=still, at="0 0 0", do="hold"),
                     "127.0.0.2")
        if not beta.state("flying", 40):
            raise SystemExit("Beta got no ship")
        alpha = start(stock_lab.client(a.lab, path("alpha.log"), a.launcher, name="Alpha",
                                       ship=mover, at=f"0 {-FROM:g} 0", do="hold"))
        alpha.order(collisions=1)
        if not alpha.state("flying", 40):
            raise SystemExit("Alpha got no ship")
        watch(3)

        def touches_at(side, far):
            """Put Alpha there, and say whether that set off a collision."""
            length = math.sqrt(sum(v * v for v in side))
            seen = len(alpha.lines)
            placed = alpha.act("beside Beta " +
                               " ".join(f"{v * far / length:.3f}" for v in side))
            if placed != "done":
                raise SystemExit(f"Alpha was not put {far:g} away: {placed}")
            watch(a.wait)
            return any(f[2] == "collision" for f in alpha.lines[seen:])

        for side in SIDES:
            far = FROM
            for step in STEPS:
                touches_at(side, FROM)          # apart, so that the next one is new
                near = far
                while near > 0.0 and not touches_at(side, near):
                    near -= step
                if near <= 0.0:
                    break
                far = near + step
            found[" ".join(map(str, side))] = round(near, 3) if near > 0.0 else None
            print(name, side, found[" ".join(map(str, side))], flush=True)
    finally:
        stopped = close_all([g.__exit__ for g in reversed(games)], every=True)
        if stopped:
            raise stopped
    with open(os.path.join(a.out, f"{name}.json"), "w", encoding="utf-8") as f:
        json.dump(found, f, indent=2)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("lab")
    parser.add_argument("--ships", required=True, help="moving,still: species numbers")
    parser.add_argument("--out", required=True)
    parser.add_argument("--launcher")
    parser.add_argument("--port", type=int, default=22101)
    parser.add_argument("--lane", type=int, default=0)
    parser.add_argument("--wait", type=float, default=0.4, help="seconds at each place")
    measure(parser.parse_args())


if __name__ == "__main__":
    main()
