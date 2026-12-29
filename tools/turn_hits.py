#!/usr/bin/env python3
"""Where on a turning ship do shots land? Scene turnhits, or any with its records.

    python tools/turn_hits.py RUN... [--target Beta] [--from Alpha]

Each hit the server counted on the target, a point on the hull in the ship's own frame, is
held against the way the shooter lay from the ship at that moment as the ship's own game
had it: its place and the way its nose points, from the pilot's log. The difference is how
far round the hull the server put the shot from where the ship itself had it. It does not
depend on when a shot was fired, so two servers can be compared over runs that were not in
step. The ship has to fly level: only its heading is read.

The hits are the original host's own (limits survey=5, server.log) or ours (the debug
lines of server.log, timed by the first ship of server.tsv).
"""
import argparse
import bisect
import collections
import math
import os
import re
import sys

OURS = re.compile(r"\[(\d+):(\d+):([\d.]+)\] \[DEBUG\] \[combat\] (\w+) at (\S+) (\S+) (\S+) ")
TARGET = re.compile(r"\[combat\] (\w+) counts: \S+ -> (\S+),")
READY = re.compile(r"\[(\d+):(\d+):([\d.]+)\] .*ship initialized")
FACES = ("ahead", "right", "astern", "left")
GAP = 0.5       # seconds; further apart, two rows do not say which way a ship faced


def poses(path, name):
    """[(time, x, y, heading x, heading y)] of a ship from the log of its own game."""
    out = []
    with open(path, encoding="latin-1") as f:
        for line in f:
            field = line.rstrip("\n").split("\t")
            if len(field) > 15 and field[2] == "ship" and field[3] == name and field[14] == "0":
                face = field[15].split()
                out.append((float(field[1]), float(field[6]), float(field[7]),
                            float(face[0]), float(face[1])))
    return out


def stock_hits(run, target):
    with open(os.path.join(run, "server.log"), encoding="latin-1") as f:
        for line in f:
            field = line.rstrip("\n").split("\t")
            if len(field) > 9 and field[2] == "hit" and field[4] == target:
                x, y, _ = (float(v) for v in field[9].split())
                yield float(field[1]), "phaser" if field[5] == "0" else "torpedo", x, y


def our_hits(run, target):
    def seconds(match):
        return int(match[1]) * 3600 + int(match[2]) * 60 + float(match[3])

    zero = None
    with open(os.path.join(run, "server.tsv"), encoding="utf-8") as f:
        for line in f:
            field = line.split("\t")
            if len(field) > 2 and field[2] == "spawn":
                first = int(field[0]) / 1000.0
                break
        else:
            return
    who = None
    with open(os.path.join(run, "server.log"), encoding="utf-8", errors="replace") as f:
        for line in f:
            if zero is None and (m := READY.search(line)):
                zero = first - seconds(m)
            if m := TARGET.search(line):
                who = m[2]
            elif zero is not None and who == target and (m := OURS.search(line)):
                yield (zero + seconds(m), "phaser" if m[4] == "phasers" else "torpedo",
                       float(m[5]), float(m[6]))


def judge(run, target, shooter):
    """[(weapon, degrees round, face hit, face by the ship's own pose)] of one run."""
    mine = poses(os.path.join(run, target.lower() + ".log"), target)
    theirs = poses(os.path.join(run, shooter.lower() + ".log"), shooter)
    if not mine or not theirs:
        return []
    ours = "-ours" in os.path.basename(run.rstrip("/\\"))
    times, other = [p[0] for p in mine], [p[0] for p in theirs]
    out = []
    for t, weapon, x, y in (our_hits if ours else stock_hits)(run, target):
        i = bisect.bisect_right(times, t)
        if i == 0 or i == len(times) or times[i] - times[i - 1] > GAP:
            continue
        f = (t - times[i - 1]) / (times[i] - times[i - 1])
        px, py, hx, hy = (a + f * (b - a) for a, b in zip(mine[i - 1][1:], mine[i][1:]))
        j = min(bisect.bisect_left(other, t), len(other) - 1)
        dx, dy = theirs[j][1] - px, theirs[j][2] - py
        size = math.hypot(hx, hy)
        if size < 0.5:
            continue                        # the nose is off the level
        hx, hy = hx / size, hy / size
        # In the ship's frame X is to the right and Y ahead; bearings from the nose.
        true = math.degrees(math.atan2(dx * hy - dy * hx, dx * hx + dy * hy))
        hit = math.degrees(math.atan2(x, y))
        round_ = (hit - true + 180.0) % 360.0 - 180.0
        out.append((weapon, round_, int(((hit + 45.0) % 360.0) // 90),
                    int(((true + 45.0) % 360.0) // 90)))
    return out


def middle(values, share=0.5):
    values = sorted(values)
    return values[min(len(values) - 1, int(share * len(values)))]


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", nargs="+")
    ap.add_argument("--target", default="Beta")
    ap.add_argument("--from", dest="shooter", default="Alpha")
    a = ap.parse_args()
    pooled = collections.defaultdict(list)
    print("%-44s %-8s %5s %8s %8s %s" % ("run", "weapon", "hits", "round", "|round|",
                                         "same face"))
    for run in a.run:
        hits = judge(run.rstrip("/\\"), a.target, a.shooter)
        name = os.path.basename(run.rstrip("/\\"))
        server = "ours" if "-ours" in name else "stock"
        if not hits:
            print("%-44s no hits that can be judged" % name)
        for weapon in ("phaser", "torpedo"):
            mine = [h for h in hits if h[0] == weapon]
            if mine:
                pooled[server, weapon] += mine
                row(name, weapon, mine)
    print()
    for (server, weapon), hits in sorted(pooled.items()):
        row(server, weapon, hits)
        counts = collections.Counter(FACES[h[2]] for h in hits)
        print("%54s %s" % ("faces hit:", "  ".join("%s %d%%" % (n, 100 * counts[n] / len(hits))
                                                   for n in FACES)))
    return 0


def row(name, weapon, hits):
    """round: the median way round, signed; |round|: the median size of it."""
    print("%-44s %-8s %5d %8.1f %8.1f %8.0f%%" % (
        name, weapon, len(hits), middle([h[1] for h in hits]),
        middle([abs(h[1]) for h in hits]),
        100.0 * sum(h[2] == h[3] for h in hits) / len(hits)))


if __name__ == "__main__":
    sys.exit(main())
