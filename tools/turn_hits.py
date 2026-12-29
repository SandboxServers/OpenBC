#!/usr/bin/env python3
"""Where on a turning ship do shots land? Scene turnhits, or any with its records.

    python tools/turn_hits.py RUN... [--target Beta] [--from Alpha]

Each hit the server counted on the target, a point on the hull in the ship's own frame, is
held against the way the shooter lay from the ship at that moment as the ship's own game
had it: its place and the way its nose points, from the pilot's log. The difference is how
far round the hull the server put the shot from where the ship itself had it. It does not
depend on when a shot was fired, so two servers can be compared over runs that were not in
step. The ship has to fly level: only its heading is read. "late" is the difference in the
direction of the turn (plus: the shot lands as on a nose that has not come round yet),
"late s" that in seconds of the turn. The hull is long, so even a still ship is not at 0.

The hits are the original host's own (limits survey=5, server.log) or ours (the debug
lines of server.log). Our log counts from its start; it is set on the PC's clock by the
moments the shooter's game pressed fire and the server logged the StartFiring.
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
FIRING = re.compile(r"\[(\d+):(\d+):([\d.]+)\] .* opcode=0x07 \(StartFiring\)")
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


def our_zero(run, shooter):
    """The PC's time at our log's 0, or None."""
    with open(os.path.join(run, shooter.lower() + ".log"), encoding="latin-1") as f:
        pressed = [float(x[1]) for x in (line.rstrip("\n").split("\t") for line in f)
                   if len(x) > 4 and x[2] == "act" and x[3] == "fire primary 1"]
    with open(os.path.join(run, "server.log"), encoding="utf-8", errors="replace") as f:
        logged = [seconds(m) for m in map(FIRING.search, f) if m]
    if not pressed or len(pressed) != len(logged):
        return None
    return middle([p - q for p, q in zip(pressed, logged)])


def seconds(match):
    return int(match[1]) * 3600 + int(match[2]) * 60 + float(match[3])


def our_hits(run, target, shooter):
    zero = our_zero(run, shooter)
    if zero is None:
        return
    who = None
    with open(os.path.join(run, "server.log"), encoding="utf-8", errors="replace") as f:
        for line in f:
            if m := TARGET.search(line):
                who = m[2]
            elif who == target and (m := OURS.search(line)):
                yield (zero + seconds(m), "phaser" if m[4] == "phasers" else "torpedo",
                       float(m[5]), float(m[6]))


def turning(poses_, times, i):
    """Degrees a second clockwise (towards the right) over the second before row i."""
    j = max(bisect.bisect_left(times, times[i] - 1.0) - 1, 0)
    if times[i] - times[j] < 0.5:
        return 0.0
    a, b = (math.degrees(math.atan2(p[3], p[4])) for p in (poses_[j], poses_[i]))
    return ((b - a + 180.0) % 360.0 - 180.0) / (times[i] - times[j])


def judge(run, target, shooter):
    """[(weapon, degrees round, face hit, face by the ship's own pose, degrees late,
    seconds late)] of one run. The last two are None where the ship was not turning."""
    mine = poses(os.path.join(run, target.lower() + ".log"), target)
    theirs = poses(os.path.join(run, shooter.lower() + ".log"), shooter)
    if not mine or not theirs:
        return []
    ours = "-ours" in os.path.basename(run.rstrip("/\\"))
    times, other = [p[0] for p in mine], [p[0] for p in theirs]
    out = []
    for t, weapon, x, y in (our_hits(run, target, shooter) if ours
                            else stock_hits(run, target)):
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
        rate = turning(mine, times, i)
        late = round_ * math.copysign(1.0, rate) if abs(rate) > 5.0 else None
        out.append((weapon, round_, int(((hit + 45.0) % 360.0) // 90),
                    int(((true + 45.0) % 360.0) // 90), late,
                    None if late is None else late / abs(rate)))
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
    print("%-44s %-8s %5s %8s %8s %8s %s" % ("run", "weapon", "hits", "late", "late s",
                                             "|round|", "same face"))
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
        print("%63s %s" % ("faces hit:", "  ".join("%s %d%%" % (n, 100 * counts[n] / len(hits))
                                                   for n in FACES)))
    return 0


def row(name, weapon, hits):
    late = [h[4] for h in hits if h[4] is not None]
    print("%-44s %-8s %5d %8s %8s %8.1f %8.0f%%" % (
        name, weapon, len(hits), "%.1f" % middle(late) if late else "-",
        "%.1f" % middle([h[5] for h in hits if h[5] is not None]) if late else "-",
        middle([abs(h[1]) for h in hits]),
        100.0 * sum(h[2] == h[3] for h in hits) / len(hits)))


if __name__ == "__main__":
    sys.exit(main())
