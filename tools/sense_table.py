"""What the sensors saw at the end of each step of a scene flown with "senses": 1.

    python tools/sense_table.py --original RUN... --ours RUN...

A RUN is a client folder with steps.json and alpha.log. Each cell: Alpha's sensor
range, the other ship's distance, whether it is visible, near, far and known, and
T while Alpha has it targeted. Exit 1 if any run of ours differs from all of the
<<<<<<< HEAD
original's in the range, a flag or the target, 2 if a run holds no readings.
=======
original's in the range, a flag or the target, 2 if there is nothing to compare: a
run holds no readings, or the runs do not have the same steps in the same order.
>>>>>>> origin/main
"""
import argparse
import json
import os
import sys


def read(folder):
    with open(os.path.join(folder, "steps.json")) as f:
        steps = json.load(f)
    with open(os.path.join(folder, "alpha.log"), errors="replace") as f:
        lines = [x.rstrip("\r\n").split("\t") for x in f]
    at, reach, seen, rows = 0, None, None, []
    for step in steps:
        while at < len(lines) and (len(lines[at]) < 2 or float(lines[at][1]) <= step["ended"]):
            part = lines[at]
            if len(part) > 3 and part[2] == "senses":
                reach = round(float(part[-1]))
            if len(part) > 8 and part[2] == "sensed":
                seen = part[4:]
            at += 1
        gear = step["alpha"]["ships"].get("Alpha", {}).get("gear", "")
        flags = "" if seen is None else "".join("1" if x in ("1", "true") else "0"
                                                for x in seen[1:5])
        distance = None if seen is None else round(float(seen[0]))
        rows.append((step["what"], (reach, flags, "target=" in gear), distance))
    return rows


def delay(folder):
    """Seconds from the first line with the other ship near to the first with it known."""
    near = None
    with open(os.path.join(folder, "alpha.log"), errors="replace") as f:
        for line in f:
            part = line.rstrip("\r\n").split("\t")
            if len(part) > 8 and part[2] == "sensed":
                if near is None and part[6] in ("1", "true"):
                    near = float(part[1])
                if near is not None and part[8] in ("1", "true"):
                    return round(float(part[1]) - near, 1)
    return None


def differing(original, ours):
    """The steps at which a run of ours reads what no run of the original does."""
    out = []
    for i in range(len(original[0])):
        stock = {run[i][1] for run in original}
        if any(run[i][1] not in stock for run in ours):
            out.append(i)
    return out


def blind(run):
    """Whether a run lacks sensor readings: two such would be alike without a comparison."""
    return (all(reach is None for _, (reach, _, _), _ in run)
            or not any(flags for _, (_, flags, _), _ in run))


<<<<<<< HEAD
=======
def other_steps(runs):
    """Whether the runs do not all have the same steps in the same order: they are
    compared by place, so only runs of one scene, all of it, can be."""
    return len({tuple(row[0] for row in run) for run in runs}) != 1


>>>>>>> origin/main
def cell(row):
    _, (reach, flags, target), distance = row
    return f"{reach} d={distance} {flags or '----'}{'T' if target else '-'}"


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--original", nargs="+", required=True)
    p.add_argument("--ours", nargs="+", required=True)
    a = p.parse_args()
    original, ours = [read(x) for x in a.original], [read(x) for x in a.ours]
    unread = [x for x, run in zip(a.original + a.ours, original + ours) if blind(run)]
    if unread:
<<<<<<< HEAD
        print("no sensor readings, so nothing to compare:", *unread)
=======
        print("NO COMPARISON, no sensor readings in:", *unread)
        return 2
    if other_steps(original + ours):
        print("NO COMPARISON, the runs do not have the same steps:")
        for folder, run in zip(a.original + a.ours, original + ours):
            print(" ", len(run), "steps", folder)
>>>>>>> origin/main
        return 2
    bad = differing(original, ours)
    for i, row in enumerate(original[0]):
        print("%2d %-28s original %-20s ours %-20s %s" % (
            i, row[0][:28], cell(row), cell(ours[0][i]), "DIFF" if i in bad else ""))
    print("identified after (s): original", [delay(x) for x in a.original],
          "ours", [delay(x) for x in a.ours])
    print(f"{len(bad)} step(s) differ; {len(original)} original and {len(ours)} of ours")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
