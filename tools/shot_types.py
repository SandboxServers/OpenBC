#!/usr/bin/env python3
"""The projectile inventory, type by type: does a torpedo or bolt of ours fly as the original's?

    python tools/shot_types.py --original RUN RUN RUN --ours RUN RUN RUN [-v]

Reads the pilot's "shot" lines (game time, object, projectile, damage, position) of each
player's log, so each value is taken as each player's own game has the shot. For each
projectile and viewer, one value a run:

    damage    the damage the shot carries
    speed     units a second, the median over its flights' steps
    turn      degrees a second it turns, the 90th percentile (0 for one that flies straight)
    life      the longest a shot was seen, seconds of game time
    seen      how many different shots the viewer's game had

A value of ours differs when the median of our runs lies outside the original's runs
widened by SLACK. The limits are fixed here, before the renewal flights, from the
original's own runs. Exit 0 all within, 1 something differs, 2 a type one side never had.

Not measured here: the launcher a shot left from, what it hit (the hull, shield and part
readings of the scene grade say that) and depletion (the pilot logs no ammunition count).
"""
import argparse
import collections
import math
import os
import re
import statistics
import sys

# value: (absolute, share of the original's). Damage is a number from a script: exact.
SLACK = {"damage": (0.0, 0.0), "speed": (0.2, 0.03), "turn": (5.0, 0.15),
         "life": (1.0, 0.0), "seen": (2.0, 0.15)}
MIN_STEP = 0.02     # seconds; two looks closer than this say nothing of speed


def flights(path):
    """{object: (type, damage, [(game time, position)])} of one log."""
    out = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            p = line.rstrip("\r\n").split("\t")
            if len(p) < 8 or p[2] != "shot":
                continue
            try:
                at = tuple(float(v) for v in p[7].split())
                when, damage = float(p[3]), float(p[6])
            except ValueError:
                continue            # a position that is no number
            out.setdefault(p[4], (p[5], damage, []))[2].append((when, at))
    return out


def measure(shots):
    """{type: {value: number}} of one viewer's flights in one run."""
    by = collections.defaultdict(list)
    for kind, damage, track in shots:
        by[kind].append((damage, sorted(track)))
    out = {}
    for kind, own in by.items():
        speeds, turns = [], []
        for _, track in own:
            last = None
            for (t0, a), (t1, b) in zip(track, track[1:]):
                dt = t1 - t0
                if dt < MIN_STEP:
                    continue
                v = tuple((y - x) / dt for x, y in zip(a, b))
                speed = math.hypot(*v)
                speeds.append(speed)
                if last and speed > 0 and last[0] > 0:
                    cos = sum(x * y for x, y in zip(v, last[1])) / (speed * last[0])
                    turns.append(math.degrees(math.acos(max(-1.0, min(1.0, cos)))) / dt)
                last = (speed, v)
        out[kind] = {
            "damage": statistics.median(d for d, _ in own),
            "speed": statistics.median(speeds) if speeds else 0.0,
            "turn": sorted(turns)[int(0.9 * (len(turns) - 1))] if turns else 0.0,
            "life": max(t[-1][0] - t[0][0] for _, t in own),
            "seen": float(len(own)),
        }
    return out


def read(run):
    """{(viewer, type): {value: number}} of one run folder."""
    out = {}
    for viewer in ("alpha", "beta"):
        shots = []
        for name in sorted(os.listdir(run)):
            if re.fullmatch(viewer + r"\d*\.log", name):
                shots += flights(os.path.join(run, name)).values()
        for kind, values in measure(shots).items():
            out[viewer, kind] = values
    return out


def compare(original, ours):
    """[(viewer, type, value, the original's, ours)] that differ, and the keys one side lacks."""
    wrong, lacking = [], []
    for key in sorted(set().union(*original, *ours)):
        a = [run[key] for run in original if key in run]
        b = [run[key] for run in ours if key in run]
        if not a or not b:
            lacking.append((*key, "the original" if not a else "ours"))
            continue
        for value, (plus, share) in SLACK.items():
            theirs = [r[value] for r in a]
            mine = statistics.median(r[value] for r in b)
            low, high = min(theirs), max(theirs)
            if not low - plus - share * abs(low) <= mine <= high + plus + share * abs(high):
                wrong.append((*key, value, theirs, [r[value] for r in b]))
    return wrong, lacking


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--original", nargs="+", required=True, metavar="RUN")
    ap.add_argument("--ours", nargs="+", required=True, metavar="RUN")
    ap.add_argument("-v", action="store_true", help="every value, not only what differs")
    a = ap.parse_args(argv)
    original, ours = [read(r) for r in a.original], [read(r) for r in a.ours]
    if not any(original) or not any(ours):
        print("NO COMPARISON: a side has no shot at all")
        return 2
    wrong, lacking = compare(original, ours)
    show = lambda values: " ".join("%g" % round(v, 1) for v in values)
    if a.v:
        for key in sorted(set().union(*original, *ours)):
            for value in SLACK:
                print("%-5s %-18s %-6s original %s | ours %s" % (
                    *key, value, show(r[key][value] for r in original if key in r),
                    show(r[key][value] for r in ours if key in r)))
    for viewer, kind, value, theirs, mine in wrong:
        print("DIFFERS %-5s %-18s %-6s original %s ours %s" % (viewer, kind, value,
                                                              show(theirs), show(mine)))
    for viewer, kind, side in lacking:
        print("MISSING %-5s %-18s %s never had one" % (viewer, kind, side))
    return 2 if lacking else 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
