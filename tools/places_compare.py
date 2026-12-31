#!/usr/bin/env python3
"""Warp between places: where does each game have each ship at the end of each step?

    places_compare.py --stock RUN [RUN ...] --ours RUN [RUN ...]

Reads the pilot's "in" lines (place, ship, position) of each player's log and steps.json.
For every step, viewer and ship: the place it is in, and how far it lies from where the
original's runs have it. MATCHED (exit 0) if every place of ours is one the original showed,
every position lies no further from an original's than the originals lie from each other,
and no further inside or outside their distances from the middle than those differ; APART
units are allowed either way. DIFFERENT (1) if not; NO COMPARISON (2) if a run cannot be read.
"""
import argparse
import json
import math
import os
import sys

VIEWERS = ("alpha", "beta")
APART = 350.0   # units; a warp comes out at random within 100 of the middle on each axis
FRESH = 1.0     # seconds; an older line says nothing of where the ship is at a step's end


def read(run):
    """[{(viewer, ship): (place, position)}], one for each step, at its end. A ship a game
    has in no place then is left out."""
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    out = [{} for _ in steps]
    for viewer in VIEWERS:
        path = os.path.join(run, viewer + ".log")
        if not os.path.exists(path):
            continue
        lines = []
        with open(path, encoding="latin-1") as f:
            for line in f:
                x = line.rstrip("\r\n").split("\t")
                if len(x) > 7 and x[2] == "in":
                    lines.append((float(x[1]), x[3], x[4], tuple(float(v) for v in x[5:8])))
        for seen, step in zip(out, steps):
            for when, place, ship, at in lines:
                if step["ended"] - FRESH < when <= step["ended"]:
                    seen[(viewer, ship)] = (place, at)
    if not steps or not any(out):
        raise ValueError(f"{run}: no step has a ship in a place")
    return out


def compare(stock, ours, names):
    """What differs, as lines. stock and ours: lists of read(); names: the steps' words."""
    wrong = []
    for n, word in enumerate(names):
        for key in sorted(set().union(*(run[n] for run in stock + ours))):
            there = [run[n].get(key) for run in stock]
            places = {x[0] if x else None for x in there}
            apart = max([math.dist(a[1], b[1]) for a in there for b in there
                         if a and b and a[0] == b[0]], default=0.0)
            for i, run in enumerate(ours, 1):
                mine = run[n].get(key)
                who = f"step {n + 1} '{word}', {key[0]} sees {key[1]}, ours {i}: "
                if (mine[0] if mine else None) not in places:
                    wrong.append(who + f"in {mine[0] if mine else 'no place'}, the original "
                                 + " or ".join(sorted(str(p or "no place") for p in places)))
                elif mine:
                    same = [x[1] for x in there if x and x[0] == mine[0]]
                    off = min(math.dist(mine[1], x) for x in same)
                    # also how far out: originals thrown in different directions lie far
                    # apart, and a ship left in the middle would pass as one of them
                    out = [math.hypot(*x) for x in same]
                    far = math.hypot(*mine[1])
                    short = max(min(out) - far, far - max(out))
                    if off > max(APART, apart):
                        wrong.append(who + f"{off:.0f} from the original's in {mine[0]}, "
                                     f"which lie {apart:.0f} apart")
                    elif short > max(APART, max(out) - min(out)):
                        wrong.append(who + f"{far:.0f} from the middle of {mine[0]}, the "
                                     f"original {min(out):.0f} to {max(out):.0f}")
    return wrong


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--stock", nargs="+", required=True)
    ap.add_argument("--ours", nargs="+", required=True)
    a = ap.parse_args(argv)
    try:
        with open(os.path.join(a.stock[0], "steps.json"), encoding="utf-8") as f:
            names = [step.get("what", "") for step in json.load(f)]
        runs = [read(run) for run in a.stock + a.ours]
        if len({len(run) for run in runs}) != 1:
            raise ValueError("the runs do not have the same number of steps")
    except (OSError, ValueError, KeyError) as error:
        print(f"NO COMPARISON: {error}")
        return 2
    wrong = compare(runs[:len(a.stock)], runs[len(a.stock):], names)
    print("\n".join(wrong))
    print(f"{'DIFFERENT' if wrong else 'MATCHED'}: {len(names)} steps, {len(a.stock)} runs of "
          f"the original, {len(a.ours)} of ours, {len(wrong)} readings differ")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
