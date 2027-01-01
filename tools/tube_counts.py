#!/usr/bin/env python3
"""The projectile inventory's depletion column: torpedoes left and loaded, step by step.

    python tools/tube_counts.py --original RUN RUN RUN --ours RUN RUN RUN

Reads the pilot's "tubes" lines (ammunition type, torpedoes left of each type, loaded
count of each tube) of each player's log, and takes what the player's game last said of
each ship when each step ended (steps.json). At every step each run of ours is held against the original's runs:

    ammo    the type chosen: one the original showed
    left    torpedoes left of each type: the original's range, widened by LEFT
    ready   how many tubes are loaded (not which): the original's range, widened by READY

The widths are the original against itself (12 runs of 31 December 2026): how many a held trigger
fires, and which tube has reloaded as a step ends, differ from run to run.

Exit 0 all the same, 1 something differs, 2 nothing to compare.
"""
import argparse
import json
import os
import re
import sys


LEFT, READY = 1, 2


def within(field, mine, theirs):
    """Is a value of ours one the original's runs allow?"""
    if mine is None or None in theirs:
        return mine in theirs
    if field == "ammo":
        return mine in theirs
    if field == "ready":
        n = [sum(map(int, t.split(","))) for t in theirs]
        return min(n) - READY <= sum(map(int, mine.split(","))) <= max(n) + READY
    rows = [list(map(int, t.split(","))) for t in theirs]
    own = list(map(int, mine.split(",")))
    return (all(len(r) == len(own) for r in rows) and
            all(min(c) - LEFT <= v <= max(c) + LEFT for v, c in zip(own, zip(*rows))))


def lines(run, viewer):
    """[(clock, ship, {field: text})] of one player's logs, in time order."""
    out = []
    for name in sorted(os.listdir(run)):
        if not re.fullmatch(viewer + r"\d*\.log", name):
            continue
        with open(os.path.join(run, name), encoding="latin-1") as f:
            for line in f:
                p = line.rstrip("\r\n").split("\t")
                if len(p) >= 5 and p[2] == "tubes":
                    out.append((float(p[1]), p[3], dict(w.split("=", 1) for w in p[4].split())))
    return sorted(out, key=lambda row: row[0])


def at_steps(rows, ends):
    """{(step, ship, field): text}: what was last said of each ship when each step ended."""
    out, now, i = {}, {}, 0
    for step, end in enumerate(ends):
        while i < len(rows) and rows[i][0] <= end:
            now[rows[i][1]] = rows[i][2]
            i += 1
        for ship, fields in now.items():
            for field, text in fields.items():
                out[step, ship, field] = text
    return out


def read(run):
    """(step names, {(viewer, step, ship, field): text}) of one run folder."""
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    ends = [s["ended"] for s in steps]
    out = {}
    for viewer in ("alpha", "beta"):
        for (step, ship, field), text in at_steps(lines(run, viewer), ends).items():
            out[viewer, step, ship, field] = text
    return [s["what"] for s in steps], out


def compare(original, ours):
    """[(viewer, step, ship, field, the original's values, ours)] that differ."""
    wrong = []
    for key in sorted(set().union(*original, *ours)):
        theirs = [run.get(key) for run in original]
        mine = [run.get(key) for run in ours]
        if not all(within(key[3], value, theirs) for value in mine):
            wrong.append((*key, theirs, mine))
    return wrong


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--original", nargs="+", required=True, metavar="RUN")
    ap.add_argument("--ours", nargs="+", required=True, metavar="RUN")
    a = ap.parse_args(argv)
    original, ours = [read(r) for r in a.original], [read(r) for r in a.ours]
    names = original[0][0]
    if any(n != names for n, _ in original + ours):
        print("NO COMPARISON: the runs did not go through the same steps")
        return 2
    if not all(values for _, values in original + ours):
        print("NO COMPARISON: a run has no tubes line (flown with an older pilot?)")
        return 2
    wrong = compare([v for _, v in original], [v for _, v in ours])
    for viewer, step, ship, field, theirs, mine in wrong:
        print("DIFFERS %-5s step %3d (%s) %s %s: original %s ours %s" % (
            viewer, step, names[step], ship, field, " | ".join(map(str, theirs)),
            " | ".join(map(str, mine))))
    print("%d differences" % len(wrong))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
