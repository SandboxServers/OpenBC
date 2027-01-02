#!/usr/bin/env python3
"""The aft torpedo tube behind a shield that is shot down (SHIELD-09), original against ours.

    python tools/aft_tube.py FLIGHTS TAG [--scene shieldburst] [--pairs 60]

Reads the flights TAG1-SCENE-stock-client, TAG1-SCENE-ours-client and so on in the folder
FLIGHTS. The reading is the tube's lowest health on the player's own screen in the 20 seconds
after the first damage to the ship of Alpha. One two-sided Mann-Whitney test, corrected for
ties. A run that crashed, stopped or answered a step with anything else is named and left
out; with fewer than --pairs runs a side nothing is judged. Rule and results:
docs/validation/shield-fine-rule.md.
"""
import argparse
import csv
import glob
import json
import math
import os
import re
import statistics

SECONDS = 20
TUBE = (5, 3)               # the aft tube of the scene's ship: group and place in the log's list
REAR = 1                    # the facing in front of it


def counts(run):
    with open(os.path.join(run, "run.json"), encoding="utf-8") as f:
        about = json.load(f)
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    steps = steps if isinstance(steps, list) else steps["steps"]
    return not (about.get("rc") or about.get("games crashed")
                or os.path.exists(os.path.join(run, "hang.txt"))
                or any(step["answer"] not in ("done", "joined") for step in steps))


def reading(run):
    """The tube's lowest health and what the rear shield has left at the end, in percent."""
    first = lowest = left = None
    with open(os.path.join(run, "alpha.tsv"), encoding="utf-8") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            if row["kind"] != "ship" or row["name"] != "Alpha":
                continue
            shields = [float(v) for v in row["shields"].split(",")]
            tube = float(row["subsystems"].split("|")[TUBE[0]].split(",")[TUBE[1]])
            now = int(row["wall_ms"])
            if first is None and (min(shields) < 99.9 or float(row["hull"]) < 99.9 or tube < 100):
                first = now
            if first is not None and now <= first + 1000 * SECONDS:
                lowest = tube if lowest is None else min(lowest, tube)
                left = shields[REAR]
    return lowest, left


def mann_whitney(a, b):
    """Two-sided p of the normal approximation, with the corrections for ties and continuity."""
    n, m = len(a), len(b)
    u = sum((x > y) + 0.5 * (x == y) for x in a for y in b)
    both = sorted(a + b)
    ties = sum(k ** 3 - k for k in (both.count(x) for x in set(both)))
    spread = n * m / 12 * (n + m + 1 - ties / ((n + m) * (n + m - 1)))
    if spread <= 0:
        return 1.0
    return min(1.0, math.erfc(max(0.0, abs(u - n * m / 2) - 0.5) / math.sqrt(2 * spread)))


def flights(folder, tag, scene, server):
    found = glob.glob(os.path.join(glob.escape(folder), f"{tag}*-{scene}-{server}-client"))
    numbered = ((re.match(re.escape(tag) + r"(\d+)-", os.path.basename(run)), run) for run in found)
    return [run for _, run in sorted((int(m[1]), run) for m, run in numbered if m)]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("flights")
    parser.add_argument("tag")
    parser.add_argument("--scene", default="shieldburst")
    parser.add_argument("--pairs", type=int, default=1)
    a = parser.parse_args(argv)
    found = {}
    for server in ("stock", "ours"):
        runs = flights(a.flights, a.tag, a.scene, server)
        for run in runs:
            if not counts(run):
                print("does not count:", os.path.basename(run))
        read = (reading(run) for run in runs if counts(run))
        found[server] = [x for x in read if x[0] is not None]
    if min(len(x) for x in found.values()) < a.pairs:
        print("not complete, nothing judged:", {s: len(x) for s, x in found.items()})
        return 1
    for server, runs in found.items():
        tube = [x[0] for x in runs]
        print(f"{server:5} {len(tube):3} runs, tube lowest: mean {statistics.mean(tube):.2f}, "
              f"from {min(tube):.2f} to {max(tube):.2f}; rear shield left, median "
              f"{statistics.median(x[1] for x in runs):.2f}")
    p = mann_whitney(*([x[0] for x in runs] for runs in found.values()))
    print(f"p = {p:.4f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
