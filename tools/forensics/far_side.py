#!/usr/bin/env python3
"""Hull hits of our server that landed on the far side of the ship from the side the shot
came in by: through the front shield and onto the back of the hull, and the like. That is
how a part of a hull that is missing from our data shows (the Shuttle's nose).

    python tools/forensics/far_side.py ROOT [--new-hull COMMIT] > report.md

Read from server.log's debug lines. Only a hit that came through a shield facing says
which side it came in by; one that met a bare hull at once does not and is not judged.
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import runs                                         # noqa: E402

ROOT = runs.grader.ROOT
FACINGS = ("front", "rear", "top", "bottom", "left", "right")
AXIS = ((1, 1), (1, -1), (2, 1), (2, -1), (0, -1), (0, 1))     # of a ship's x, y, z
FAR = -0.5      # of the half box: in the quarter of the hull farthest from that side
COUNTS = re.compile(r"\[combat\] (\w+) counts: (.+?) -> (.+?), shields")
AT = re.compile(r"\[combat\] (\w+) at (\S+) (\S+) (\S+) radius \S+ damage \S+ "
                r"facing (-?\d+) through (\S+)")


def along(at, facing, box):
    """Where a point is along a facing's axis: 1 the box's face on that side, -1 the
    opposite one."""
    axis, sign = AXIS[facing]
    low, high = box["low"][axis], box["high"][axis]
    return sign * (at[axis] - (low + high) / 2) / ((high - low) / 2)


def hits(lines):
    """(target's name, facing or -1, point) of every hit that reached a hull."""
    target = None
    for line in lines:
        found = COUNTS.search(line)
        if found:
            target = found.group(1), found.group(3)
            continue
        found = AT.search(line)
        if found and target and target[0] == found.group(1):
            if float(found.group(6)) > 0:
                yield target[1], int(found.group(5)), [float(found.group(i)) for i in (2, 3, 4)]
            target = None


def classes(folder):
    """{name: ship class}, of the names that were one class all through the run."""
    seen = collections.defaultdict(set)
    try:
        with open(os.path.join(folder, "server.tsv"), encoding="utf-8", errors="replace") as f:
            next(f, None)                       # the column names
            for line in f:
                row = line.split("\t", 6)
                if len(row) > 5 and row[5] != "-":
                    seen[row[4]].add(row[5])
    except OSError:
        pass
    return {name: kinds.pop() for name, kinds in seen.items() if len(kinds) == 1}


def boxes():
    out, ships = {}, os.path.join(ROOT, "data", "vanilla-1.1", "ships")
    for name in os.listdir(ships):
        hull = runs.read_json(os.path.join(ships, name, "hull.json"))
        if hull:
            out[name] = hull
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root")
    ap.add_argument("--new-hull", default="13a566c")
    a = ap.parse_args()
    hulls, newer = boxes(), {}

    def has_new_hull(build):
        word = re.search(r"\b[0-9a-f]{7,40}\b", build or "")
        if not word:
            return None
        if word.group(0) not in newer:
            done = subprocess.run(["git", "-C", ROOT, "merge-base", "--is-ancestor",
                                   a.new_hull, word.group(0)], capture_output=True)
            newer[word.group(0)] = {0: True, 1: False}.get(done.returncode)
        return newer[word.group(0)]

    total = collections.Counter()               # (age, class, facing) -> hits judged
    far = collections.defaultdict(list)         # the same -> [(where along, run)]
    bare = collections.Counter()
    unknown = collections.Counter()
    for folder in runs.find(a.root):
        try:
            with open(os.path.join(folder, "server.log"), encoding="utf-8",
                      errors="replace") as f:
                found = list(hits(f))
        except OSError:
            continue
        about = runs.read_json(os.path.join(folder, "run.json")) or {}
        if not found or about.get("server") != "ours":
            continue
        age = {True: "new hulls", False: "older builds",
               None: "build not known"}[has_new_hull(about.get("openbc_build"))]
        kinds = classes(folder)
        for name, facing, at in found:
            kind = kinds.get(name, "").lower().replace(" ", "").replace("'", "")
            if kind not in hulls:
                unknown[kinds.get(name, "class not known")] += 1
            elif not 0 <= facing < 6:
                bare[age, kind] += 1
            else:
                total[age, kind, facing] += 1
                where = along(at, facing, hulls[kind])
                if where < FAR:
                    far[age, kind, facing].append((where, folder.split("/build-win/")[-1], at))

    print(f"# Hull hits on the far side (our server's recordings)\n\nFar: beyond {-FAR} of "
          "the half box past the middle, away from the shield the shot came in by. Judged: "
          "hits that came through a shield facing.\n")
    for age in ("new hulls", "older builds", "build not known"):
        rows = sorted(((len(v), k) for k, v in far.items() if k[0] == age), reverse=True)
        judged = sum(n for k, n in total.items() if k[0] == age)
        print(f"## {age}: {sum(n for n, _ in rows)} far of {judged} judged "
              f"({sum(n for k, n in bare.items() if k[0] == age)} on bare hull not judged)\n")
        if rows:
            print("| class | came in by | far | of | deepest (-1 = opposite face) | one run | point |")
            print("|---|---|---|---|---|---|---|")
        for count, key in rows:
            where, run, at = min(far[key])
            print(f"| {key[1]} | {FACINGS[key[2]]} | {count} | {total[key]} | {where:.2f} | "
                  f"{run} | {at[0]:.3f} {at[1]:.3f} {at[2]:.3f} |")
        never = sorted({k for g, k, _ in total if g == age})
        print("\nJudged, by class (sides never hit): " + "; ".join(
            f"{k} {sum(total[age, k, f] for f in range(6))} "
            f"({', '.join(FACINGS[f] for f in range(6) if not total[age, k, f]) or 'all sides hit'})"
            for k in never) + "\n")
    if unknown:
        print("Not judged, no hull for the class: " + ", ".join(
            f"{k} {n}" for k, n in unknown.most_common()))


if __name__ == "__main__":
    main()
