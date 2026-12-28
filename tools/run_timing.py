#!/usr/bin/env python3
"""How fast the game of a recorded run went, to hold runs made under different
conditions against each other (LAB-11).

    python tools/run_timing.py RUN [RUN ...]

For each run of stock_controls.py, from Alpha's log (the scene has to have "often" and
"banks", as arcs does):
  ticks/s    reports a second: the pilot writes one at every tick of the game
  gap        the longest time between two of them, in seconds
  shots      how often a phaser bank began to fire
  apart      the middle time between two beginnings of the same bank, in seconds
  drain      charge a firing bank loses a second, the middle of what was seen
  fill       charge a resting bank gains a second, the same
  step       the largest jump of Beta beyond what its speed says, on Alpha's screen
  hulls      Alpha's and Beta's at the end
"""
import os
import statistics
import sys


def rows(path, kind, name):
    with open(path, encoding="latin-1") as f:
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) > 4 and p[2] == kind and p[3] == name:
                yield p


def timing(folder):
    log = os.path.join(folder, "alpha.log")
    out = {}
    times, before, shots, begun, apart = [], None, 0, {}, []
    drain, fill = [], []
    for p in rows(log, "banks", "Alpha"):
        t = float(p[1])
        banks = [(float(c), f == "1") for c, _, f in (b.split("/") for b in p[6].split())]
        times.append(t)
        if before and 0 < t - before[0] < 1:
            for i, ((charge, firing), (old, was)) in enumerate(zip(banks, before[1])):
                if firing and not was:
                    shots += 1
                    if i in begun:
                        apart.append(t - begun[i])
                    begun[i] = t
                change = charge - old       # over a whole second, for charge comes in steps
                if change and firing and was:
                    drain.append((t, i, change))
                elif change > 0 and not firing and not was:
                    fill.append((t, i, change))
        before = t, banks
    if len(times) > 1:
        out["ticks/s"] = (len(times) - 1) / (times[-1] - times[0])
        out["gap"] = max(b - a for a, b in zip(times, times[1:]))
    out["shots"] = shots
    if apart:
        out["apart"] = statistics.median(apart)
    for name, changes in (("drain", drain), ("fill", fill)):
        rate = rates(changes)
        if rate:
            out[name] = statistics.median(rate)
    step, last = 0.0, None
    for p in rows(log, "ship", "Beta"):
        t, at = float(p[1]), [float(x) for x in p[6:9]]
        speed = sum(float(x) ** 2 for x in p[9:12]) ** 0.5
        if last and p[4] == last[3] and 0 < t - last[0] < 1:
            moved = sum((a - b) ** 2 for a, b in zip(at, last[1])) ** 0.5
            step = max(step, abs(moved - speed * (t - last[0])))
        last = t, at, speed, p[4]
    out["step"] = step
    for name in ("Alpha", "Beta"):
        hull = None
        for p in rows(log, "ship", name):
            if len(p) > 14:
                hull = 100.0 if p[12] == "*" else float(p[12])
        out[f"{name} hull"] = hull
    return out


def rates(changes):
    """Charge a second, of each bank over each stretch of a second or more."""
    out, stretch = [], {}
    for t, i, change in changes:
        if i not in stretch or t - stretch[i][1] > 1.0:
            stretch[i] = t, t, 0.0      # what changed before this was over an unknown time
            continue
        first, last, total = stretch[i]
        total += abs(change)
        if t - first >= 1.0:
            out.append(total / (t - first))
            first, total = t, 0.0
        stretch[i] = first, t, total
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    columns = ("ticks/s", "gap", "shots", "apart", "drain", "fill", "step", "Alpha hull",
               "Beta hull")
    print("run".ljust(36) + "".join(c.rjust(11) for c in columns))
    for folder in sys.argv[1:]:
        t = timing(folder)
        print(os.path.basename(folder.rstrip("/\\")).ljust(36) + "".join(
            ("-" if t.get(c) is None else f"{t[c]:.2f}").rjust(11) for c in columns))
    return 0


if __name__ == "__main__":
    sys.exit(main())
