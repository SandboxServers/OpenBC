#!/usr/bin/env python3
"""The projectile inventory's depletion column: torpedoes left and loaded, step by step.

    python tools/tube_counts.py --original RUN RUN RUN --ours RUN RUN RUN

Reads the pilot's "tubes" lines (ammunition type, torpedoes left of each type, loaded
count of each tube) of each player's log, and takes what the player's game last said of
each ship when each step ended (steps.json). At every step each run of ours is held against the original's runs:

    ammo    the type chosen: one the original showed
    left    torpedoes left of each type: the original's range
    ready   how many tubes are loaded (not which): the original's range

A range is widened only where the original itself does not stay inside it: each of its runs is
held against the others, and what the worst one lies outside is the width for that field in
this scene (held triggers and reloads at a step's end differ from run to run). The widths come
from the original's runs alone and are printed. A width above 0 on "left" means a single missed
or extra torpedo is not seen, and a check that asks for the exact count does not close on it.

Exit 0 all the same, 1 something differs, 2 nothing to compare.
"""
import argparse
import json
import os
import re
import sys


def numbers(field, text):
    """What of a value is held to a range: each type's count, or how many tubes are loaded."""
    row = [int(v) for v in text.split(",")]
    return [sum(row)] if field == "ready" else row


def outside(field, mine, theirs):
    """How far a value of ours lies outside the original's; None if no width could allow it."""
    if mine is None or None in theirs:
        return 0 if mine in theirs else None
    if field == "ammo":
        return 0 if mine in theirs else None
    own, rows = numbers(field, mine), [numbers(field, t) for t in theirs]
    if any(len(r) != len(own) for r in rows):
        return None
    return max([max(min(c) - v, v - max(c), 0) for v, c in zip(own, zip(*rows))] or [0])


def widths(original):
    """{field: width}: how far one original run lies outside the others, at its worst."""
    out = {"left": 0, "ready": 0}
    for i, run in enumerate(original):
        others = original[:i] + original[i + 1:]
        for key, value in run.items():
            rest = [other[key] for other in others if key in other]
            if rest and key[3] in out:
                out[key[3]] = max(out[key[3]], outside(key[3], value, rest) or 0)
    return out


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
    wrong, allowed = [], widths(original)
    for key in sorted(set().union(*original, *ours)):
        theirs = [run.get(key) for run in original]
        far = [outside(key[3], run.get(key), theirs) for run in ours]
        if any(f is None or f > allowed.get(key[3], 0) for f in far):
            wrong.append((*key, theirs, [run.get(key) for run in ours]))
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
    allowed = widths([v for _, v in original])
    print("widths from the original's %d runs: left %d, loaded tubes %d%s" % (
        len(original), allowed["left"], allowed["ready"],
        "; a single missed or extra torpedo is not seen" if allowed["left"] else ""))
    for viewer, step, ship, field, theirs, mine in wrong:
        print("DIFFERS %-5s step %3d (%s) %s %s: original %s ours %s" % (
            viewer, step, names[step], ship, field, " | ".join(map(str, theirs)),
            " | ".join(map(str, mine))))
    print("%d differences" % len(wrong))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
