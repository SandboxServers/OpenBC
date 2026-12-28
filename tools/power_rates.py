#!/usr/bin/env python3
"""What the batteries of one ship did in runs of the scene drain (POWER-02).

  power_rates.py RUN_FOLDER...

Reads the client's "draws" rows, one a second, and prints for each run how fast each
battery fell and rose, which fell first, and what each system was given while there was
nothing left in the backup battery. The figures are the flying client's own.
"""
import collections
import os
import re
import sys

SYSTEM = re.compile(r"(.*)=(\d+),(\d+)%,([\d.]+),(\d)$")


def read(path):
    """[(game time, main, backup, {system: power received})]"""
    rows = []
    with open(path, encoding="latin-1") as log:
        for line in log:
            p = line.rstrip("\n").split("\t")
            if len(p) < 7 or p[2] != "draws":
                continue
            main, backup = (float(x) for x in p[5].split()[:2])
            got = {}
            for part in p[6].split("|"):
                found = SYSTEM.match(part)      # the last one may be cut off
                if found:
                    got[found[1]] = float(found[4])
            rows.append((float(p[3]), main, backup, got))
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
    given = collections.defaultdict(list)
    for r in rows[empty:low]:
        for name, power in r[3].items():
            given[name].append(power)
    given = {name: sum(v) / len(v) for name, v in given.items()}
    return {
        "backup falls": slope(drain),
        "main then falls": slope(main_down),
        "main rises": slope(main_up),
        "backup rises": slope(backup_up),
        "main left when the backup was empty, %": 100 * rows[empty][1] / full_main,
        "given to all while dry": sum(given.values()),
        **{f"of that {name}": power for name, power in given.items()},
    }


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    for folder in sys.argv[1:]:
        rows = read(os.path.join(folder, "alpha.log"))
        if not rows:
            print(f"{folder}: no draws rows")
            return 1
        print(os.path.basename(os.path.normpath(folder)) + "  " + "; ".join(
            f"{k} {'?' if v is None else format(v, '.0f')}" for k, v in figures(rows).items()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
