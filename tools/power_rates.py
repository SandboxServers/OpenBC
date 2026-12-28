#!/usr/bin/env python3
"""What the power of one ship did in runs of the scene drain (POWER-02).

  power_rates.py RUN_FOLDER...
  power_rates.py --stock RUN_FOLDER... --ours RUN_FOLDER...

Reads the client's "draws" rows, one sample a second, and prints for each run how fast
each battery fell and rose, which fell first, and what each system was given in each
stretch. With --stock and --ours the two are held against each other: every figure of
every run of ours has to lie where those of the original lie. The figures are the flying
client's own.

A sample is written in numbered parts (tools/stock_pilot/Local.py, Draws). A run with a
sample of which anything is missing is refused, and so are recordings made before the
pilot wrote parts: their rows were cut off after five systems.
"""
import os
import re
import statistics
import sys

SYSTEM = re.compile(r"([^|=]+)=(\d+),(\d+)%,(-?[\d.]+),([01])")
ORIGINALS = 3           # runs of the original it takes to know where its figures lie
ROOM = 0.02, 1.0        # a figure may lie this share of itself, or this much, outside them


class Incomplete(Exception):
    pass


def read(path):
    """[(game time, main, backup, {system: (wanted, set %, received, on)})], one entry
    per sample. Raises Incomplete unless every part of every sample is there."""
    samples = {}
    with open(path, encoding="latin-1") as log:
        for line in log:
            p = line.rstrip("\n").split("\t")
            if len(p) < 3 or p[2] != "draws":
                continue
            if len(p) != 8 or not re.fullmatch(r"\d+/\d+/\d+", p[6]):
                raise Incomplete(f"a draws row without its part number: {line[:60]!r}")
            part, parts, systems = (int(x) for x in p[6].split("/"))
            got = samples.setdefault((float(p[3]), p[4]), {"of": (parts, systems, p[5]),
                                                           "parts": {}})
            if got["of"] != (parts, systems, p[5]) or part in got["parts"]:
                raise Incomplete(f"the parts of the sample at {p[3]} do not belong together")
            found = {}
            for entry in p[7].split("|"):
                m = SYSTEM.fullmatch(entry)
                if not m:
                    raise Incomplete(f"at {p[3]}, a system that cannot be read: {entry!r}")
                found[m[1]] = (float(m[2]), float(m[3]), float(m[4]), float(m[5]))
            got["parts"][part] = found
    rows, names = [], None
    for (t, ship), got in sorted(samples.items()):
        parts, systems, power = got["of"]
        if sorted(got["parts"]) != list(range(1, parts + 1)):
            raise Incomplete(f"of the sample at {t:.2f} only the parts "
                             f"{sorted(got['parts'])} of {parts} are there")
        all_of = {}
        for found in got["parts"].values():
            all_of.update(found)
        if len(all_of) != systems:
            raise Incomplete(f"the sample at {t:.2f} has {len(all_of)} of {systems} systems")
        if names is not None and set(all_of) != names:
            raise Incomplete(f"the sample at {t:.2f} has other systems than the one before")
        names = set(all_of)
        main, backup = (float(x) for x in power.split()[:2])
        rows.append((t, main, backup, all_of))
    return rows


def slope(rows):
    """Charge a second of (time, charge) pairs, fitted through all of them."""
    if len(rows) < 10:
        return None
    t = sum(x for x, _ in rows) / len(rows)
    c = sum(y for _, y in rows) / len(rows)
    return sum((x - t) * (y - c) for x, y in rows) / sum((x - t) ** 2 for x, _ in rows)


def figures(rows):
    """The run has three stretches: the backup battery drains, then the main one, and with
    little demanded both fill again, the main one first."""
    full_main, full_backup = max(r[1] for r in rows), max(r[2] for r in rows)
    empty = next((i for i, r in enumerate(rows) if r[2] < 0.01 * full_backup), None)
    if empty is None:
        return {"backup emptied": 0}
    low = min(range(empty, len(rows)), key=lambda i: rows[i][1])
    drain = [(r[0], r[2]) for r in rows[:empty]
             if 0.05 * full_backup < r[2] < 0.95 * full_backup]
    main_down = [(r[0], r[1]) for r in rows[empty:low + 1]]
    # it stays at its lowest until the cloak is off: the rise starts after that
    start = low
    for i in range(low, len(rows)):
        if rows[i][1] > 0.99 * full_main:
            break
        if rows[i][1] <= 1.006 * rows[low][1]:
            start = i
    main_up = []
    for r in rows[start:]:
        if r[1] > 0.99 * full_main:
            break
        main_up.append((r[0], r[1]))
    backup_up = [(r[0], r[2]) for r in rows[low:]
                 if 0.02 * full_backup < r[2] < 0.95 * full_backup]
    out = {
        "backup falls": slope(drain),
        "main then falls": slope(main_down),
        "main rises": slope(main_up),
        "backup rises": slope(backup_up),
        "main left when the backup was empty, %": 100 * rows[empty][1] / full_main,
    }
    # What each system wants, is given, and whether it is on: the middle of each stretch,
    # so that the moment of a change does not count
    for stretch, part in (("fed", rows[:empty]), ("dry", rows[empty:low]),
                          ("after", rows[low:])):
        if not part:
            continue
        for name in part[0][3]:
            for i, what in ((0, "wanted"), (2, "given"), (3, "on")):
                out[f"{stretch}, {name} {what}"] = statistics.median(r[3][name][i] for r in part)
    out["given to all while dry"] = sum(v for k, v in out.items()
                                        if k.startswith("dry, ") and k.endswith(" given"))
    return out


def compare(stock, ours):
    """Where ours differ from the original's, as lines; none if they match. Each side is a
    list of what figures() said of a run. Nothing is taken for alike that is not there."""
    wrong = []
    if len(stock) < ORIGINALS or not ours:
        return [f"needs {ORIGINALS} runs of the original and one of ours, has "
                f"{len(stock)} and {len(ours)}"]
    keys = set().union(*stock, *ours)
    for needed in ("backup falls", "main then falls", "main rises", "backup rises",
                   "given to all while dry"):
        keys.add(needed)
    if not any(k.startswith("dry, ") for k in keys):
        wrong.append("no system's power was read while the backup battery was empty")
    for key in sorted(keys):
        lacking = sum(run.get(key) is None for run in stock + ours)
        if lacking:
            wrong.append(f"{key}: not there in {lacking} of {len(stock + ours)} runs")
            continue
        low, high = min(r[key] for r in stock), max(r[key] for r in stock)
        room = max(ROOM[0] * max(abs(low), abs(high)), ROOM[1])
        if key.endswith(" on"):
            room = 0.0
        outside = [r[key] for r in ours if not low - room <= r[key] <= high + room]
        if outside:
            wrong.append(f"{key}: original {low:.1f} to {high:.1f}, ours "
                         + ", ".join(f"{v:.1f}" for v in outside))
    return wrong


def run_figures(folder):
    rows = read(os.path.join(folder, "alpha.log"))
    if not rows:
        raise Incomplete("no draws rows")
    return figures(rows)


def main():
    args = sys.argv[1:]
    sides = {"--stock": [], "--ours": [], None: []}
    side = None
    for arg in args:
        if arg in sides:
            side = arg
        else:
            sides[side].append(arg)
    if not args or (sides[None] and (sides["--stock"] or sides["--ours"])):
        print(__doc__)
        return 2
    found = {}
    for side, folders in sides.items():
        for folder in folders:
            name = os.path.basename(os.path.normpath(folder))
            try:
                run = run_figures(folder)
            except Incomplete as why:
                print(f"{name}: refused, {why}")
                return 1
            found.setdefault(side, []).append(run)
            print(name + "  " + "; ".join(
                f"{k} {'?' if v is None else format(v, '.0f')}" for k, v in run.items()))
    if None in found:
        return 0
    wrong = compare(found.get("--stock", []), found.get("--ours", []))
    print("\n".join(["DIFFERENT"] + wrong) if wrong else "MATCH")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
