#!/usr/bin/env python3
"""What each screen of a run had in flight, step by step (the order shots=1).

    python tools/shot_report.py RUN...
    python tools/shot_report.py --compare ORIGINAL... -- OURS

For every step in which something was fired: the projectiles by the script that made them,
how many, their damage, the speed measured from their places, and how long each was seen.
With --compare, the steps in which ours is outside what the original's runs showed.
"""
import collections
import glob
import json
import math
import os
import re
import sys

COUNT_ROOM, SPEED_ROOM, SEEN_ROOM = 0, 1.5, 0.6  # projectiles; units a second; seconds


def shots(run, screen):
    """{id: [(wall, game, kind, damage, place)]} of a screen, over all its logs."""
    found = collections.defaultdict(list)
    logs = [p for p in sorted(glob.glob(os.path.join(run, screen + "*.log")))
            if re.fullmatch(screen + r"\d*\.log", os.path.basename(p))]
    for number, path in enumerate(logs):
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) == 8 and p[2] == "shot":
                    found[(number, p[4])].append(
                        (float(p[1]), float(p[3]), p[5], float(p[6]),
                         tuple(map(float, p[7].split()))))
    return found


def summary(run):
    """{(step, what, screen, kind): (count, damage, speed, seconds seen)}"""
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    out = {}
    for screen in ("alpha", "beta"):
        groups = collections.defaultdict(list)
        for rows in shots(run, screen).values():
            first = rows[0][0]
            # A projectile belongs to the step that was running when it was first seen.
            at = max((i for i, s in enumerate(steps) if s["began"] <= first), default=0)
            # One that left as the trigger was let go belongs to that pull: a launch and
            # the release can fall on the same tick.
            while at and re.match(r"(do|order .*) hold\b", steps[at]["what"]):
                at -= 1
            groups[(at, rows[0][2])].append(rows)
        for (at, kind), flights in groups.items():
            speeds, seen = [], []
            for rows in flights:
                seen.append(rows[-1][1] - rows[0][1])
                path = sum(math.dist(a[4], b[4]) for a, b in zip(rows, rows[1:]))
                if seen[-1] > 0.15:
                    speeds.append(path / seen[-1])
            out[(at, steps[at]["what"], screen, kind)] = (
                len(flights), max(r[3] for rows in flights for r in rows),
                sorted(speeds)[len(speeds) // 2] if speeds else None,
                sorted(seen)[len(seen) // 2])
    return out


def line(key, value):
    at, what, screen, kind = key
    count, damage, speed, seen = value
    speed = "-" if speed is None else f"{speed:.1f}"
    return (f"{at:3} {what:30} {screen:5} {kind:20} x{count} damage {damage:.0f} "
            f"speed {speed} seen {seen:.2f} s")


def compare(originals, ours):
    known = [summary(run) for run in originals]
    mine = summary(ours)
    bad = 0
    for key in sorted(set(mine).union(*known)):
        values = [k.get(key) for k in known]
        here = mine.get(key)
        there = [v for v in values if v]
        why = []
        if not there:
            why.append("never on the original")
        elif not here:
            if len(there) == len(values):
                why.append("missing on ours")
        else:
            for n, name, room in ((0, "count", COUNT_ROOM), (1, "damage", 0),
                                  (2, "speed", SPEED_ROOM), (3, "seen", SEEN_ROOM)):
                have = [v[n] for v in there if v[n] is not None]
                if have and here[n] is not None and not (
                        min(have) - room <= here[n] <= max(have) + room):
                    why.append(f"{name} {here[n]:.2f}, original {min(have):.2f} to "
                               f"{max(have):.2f}")
        if why:
            bad += 1
            print(line(key, here or there[0]) + "  -- " + "; ".join(why))
    total = len(set(mine).union(*known))
    print(f"{total - bad} of {total} step/screen/kind rows within the original's "
          f"{len(originals)} run(s)")
    return 1 if bad or not total else 0


def main(argv):
    if argv[:1] == ["--compare"] and "--" in argv:
        cut = argv.index("--")
        return compare(argv[1:cut], argv[cut + 1])
    if not argv or argv[0].startswith("-"):
        print(__doc__)
        return 2
    for run in argv:
        print(run)
        for key, value in sorted(summary(run).items()):
            print(line(key, value))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
