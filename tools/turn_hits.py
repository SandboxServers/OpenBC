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
moments the shooter's game pressed fire and the server logged the StartFiring, less the
way there on a slowed line (run.json's link).

The verdict grades the phaser hits' "late s", over at least three runs a server: ours
must lie within the range of the original's runs, widened by that range or by 0.1 s,
whichever is more. Torpedoes are too few a run to be graded.
"""
import argparse
import bisect
import collections
import json
import math
import os
import re
import sys

OURS = re.compile(r"\[(\d+):(\d+):([\d.]+)\] \[DEBUG\] \[combat\] (\w+) at (\S+) (\S+) (\S+) ")
TARGET = re.compile(r"\[combat\] (\w+) counts: \S+ -> (\S+),")
FIRING = re.compile(r"\[(\d+):(\d+):([\d.]+)\] .* opcode=0x07 \(StartFiring\)")
FACES = ("ahead", "right", "astern", "left")
GAP = 0.5       # seconds; further apart, two rows do not say which way a ship faced
RUNS = 3        # a server, for a verdict
FLOOR = 0.1     # seconds; the least room around the original's runs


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


def about(run):
    """What run.json says; the server from the folder's name where it says nothing."""
    try:
        with open(os.path.join(run, "run.json"), encoding="utf-8") as f:
            said = json.load(f)
    except (OSError, ValueError):
        said = {}
    name = os.path.basename(run.rstrip("/\\"))
    said.setdefault("server", "ours" if "-ours" in name else "stock")
    return said


def way_there(link):
    """Seconds a game's word took to the server, on average: 0 on a clean line."""
    return (float(link[0]) + float(link[1])) / 2000.0 if link else 0.0


def our_zero(run, shooter):
    """The PC's time at our log's 0, or None."""
    with open(os.path.join(run, shooter.lower() + ".log"), encoding="latin-1") as f:
        pressed = [float(x[1]) for x in (line.rstrip("\n").split("\t") for line in f)
                   if len(x) > 4 and x[2] == "act" and x[3] == "fire primary 1"]
    with open(os.path.join(run, "server.log"), encoding="utf-8", errors="replace") as f:
        logged = [seconds(m) for m in map(FIRING.search, f) if m]
    if not pressed or len(pressed) != len(logged):
        return None
    return middle([p - q for p, q in zip(pressed, logged)]) + way_there(about(run).get("link"))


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


def pose_at(rows, times, t):
    """(x, y, heading x, heading y) between the rows on both sides of t, or None."""
    i = bisect.bisect_right(times, t)
    if i == 0 or i == len(times) or times[i] - times[i - 1] > GAP:
        return None
    f = (t - times[i - 1]) / (times[i] - times[i - 1])
    return tuple(a + f * (b - a) for a, b in zip(rows[i - 1][1:], rows[i][1:]))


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
    ours = about(run)["server"] == "ours"
    times, other = [p[0] for p in mine], [p[0] for p in theirs]
    out = []
    for t, weapon, x, y in (our_hits(run, target, shooter) if ours
                            else stock_hits(run, target)):
        here, there = pose_at(mine, times, t), pose_at(theirs, other, t)
        if not here or not there:
            continue
        i = bisect.bisect_right(times, t)
        px, py, hx, hy = here
        dx, dy = there[0] - px, there[1] - py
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


def verdict(late):
    """late: {server: [each run's median "late s" of its phaser hits]}. (word, why)."""
    stock, ours = late.get("stock", []), late.get("ours", [])
    if len(stock) < RUNS or len(ours) < RUNS:
        return "TOO FEW", "%d runs of the original and %d of ours" % (len(stock), len(ours))
    room = max(max(stock) - min(stock), FLOOR)
    low, high = min(stock) - room, max(stock) + room
    ours_is = middle(ours)
    return ("MATCHED" if low - 1e-9 <= ours_is <= high + 1e-9 else "DIFFERENT",
            "ours %.2f s, the limit %.2f to %.2f s from %d runs of the original"
            % (ours_is, low, high, len(stock)))


def once(runs):
    """Each folder once, however often and however it was named: one game is one run."""
    return list({os.path.normcase(os.path.realpath(r)): r.rstrip("/\\")
                 for r in runs}.values())


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", nargs="+")
    ap.add_argument("--target", default="Beta")
    ap.add_argument("--from", dest="shooter", default="Alpha")
    a = ap.parse_args()
    pooled = collections.defaultdict(list)
    late = collections.defaultdict(list)
    print("%-44s %-8s %5s %8s %8s %8s %s" % ("run", "weapon", "hits", "late", "late s",
                                             "|round|", "same face"))
    for run in once(a.run):
        hits = judge(run, a.target, a.shooter)
        name = os.path.basename(run)
        server = about(run)["server"]
        mine = [h[5] for h in hits if h[0] == "phaser" and h[5] is not None]
        if mine:
            late[server].append(middle(mine))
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
    print("\nverdict, phaser hits: %s (%s)" % verdict(late))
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
