#!/usr/bin/env python3
"""The Starbase's hull and shields as each player's screen had them when a step ended,
original beside ours. steps.json holds only the players' ships; this reads the pilots'
own rows, so recordings already flown can be asked.

    python tools/starbase_health.py ORIGINAL_RUN... --against OUR_RUN...

It gives figures and no verdict: "apart" only says that no run of ours read what any
original run read. Where a screen listed no Starbase at the step's end (it is gone, or
the round is over) the run has no figure there and is counted as such.
"""
import os
import re
import sys

import stock_controls as grader

SCREENS = ("alpha", "beta")


def rows(path):
    """[(time, hull, [shields])] of the Starbase in one game's log."""
    out = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for x in (line.rstrip("\r\n").split("\t") for line in f):
            if len(x) > 14 and x[2] == "ship" and x[3] == "Starbase":
                hull = {"*": "100", "-": ""}.get(x[12], x[12])
                out.append((float(x[1]), float(hull) if hull else None,
                            [float(v) for v in x[13].split(",") if v]))
    return out


def at_end(found, ended):
    """The last row a step's end can still speak of, None if the screen listed none."""
    last = None
    for row in found:
        if row[0] > ended:
            break
        last = row
    return last if last and ended - last[0] <= grader.FRESH else None


def read(folder):
    """[(step's order, {screen: (hull, shields) or None})] of one run."""
    steps, _ = grader.load(folder)
    logs = {}
    for screen in SCREENS:
        # A player who leaves and comes again goes on in beta2.log, then beta3.log.
        files = [f for f in os.listdir(folder)
                 if re.fullmatch(screen + r"\d*\.log", f)]
        if files:
            logs[screen] = sorted((row for f in files for row in rows(os.path.join(folder, f))),
                                  key=lambda row: row[0])
    out = []
    for step in steps:
        here = {}
        for screen, found in logs.items():
            row = at_end(found, step["ended"]) if step.get("ended") else None
            here[screen] = (row[1], row[2]) if row else None
        out.append((step["what"], here))
    return out


def span(values):
    low, high = min(values), max(values)
    return f"{low:g}" if low == high else f"{low:g}..{high:g}"


def table(theirs, ours, room=1.0):
    """Lines, one for each step and screen and figure that either side has. theirs and
    ours are [read(run)]."""
    lines = []
    for i, (do, _) in enumerate(theirs[0]):
        for screen in SCREENS:
            sides = [[run[i][1].get(screen) for run in side if i < len(run)]
                     for side in (theirs, ours)]
            figures = [[("hull", x[0])] + [(f"shield {n}", v) for n, v in enumerate(x[1])]
                       for x in sides[0] + sides[1] if x]
            for name in dict.fromkeys(n for one in figures for n, v in one if v is not None):
                values = []
                for side in sides:
                    got = [x[0] if name == "hull" else (x[1][int(name[7:])]
                           if int(name[7:]) < len(x[1]) else None) for x in side if x]
                    values.append([v for v in got if v is not None])
                said = [f"{span(v)} ({len(v)} of {len(side)})" if v else f"none of {len(side)}"
                        for v, side in zip(values, sides)]
                a, b = values
                apart = a and b and (min(b) > max(a) + room or max(b) < min(a) - room)
                lines.append(f"step {i + 1} '{do}', {screen}, {name}: original {said[0]}"
                             f" | ours {said[1]}{'  apart' if apart else ''}")
    return lines


def main():
    args = sys.argv[1:]
    if "--against" not in args:
        sys.exit(__doc__)
    cut = args.index("--against")
    theirs, ours = [read(f) for f in args[:cut]], [read(f) for f in args[cut + 1:]]
    if not theirs or not ours:
        sys.exit("runs are needed on both sides")
    print("\n".join(table(theirs, ours)) or "no screen listed a Starbase at any step's end")


if __name__ == "__main__":
    main()
