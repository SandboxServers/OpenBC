#!/usr/bin/env python3
"""Do games that draw nothing play as drawn ones do? Grades each run without drawing
against the drawn runs of the same scene on the same server, with the rules that compare
two servers (stock_controls.py --compare), and each drawn run against the other drawn
ones, for how much runs differ by themselves. Then all runs of a kind as one group
(group_judge.py), which is what judges the clock or the machine. Also the rates from the .frames files.

    python tools/compare_drawn.py FOLDER

FOLDER holds runs named ...-SCENE-SERVER-drawn-client and ...-SCENE-SERVER-nodraw-client.
Or, to judge a faster clock (OPENBC_GAME_SPEED): ...-SCENE-SERVER-x1-client, against
which those named -x2-, -x4- and so on are graded.
"""
import collections
import contextlib
import glob
import io
import os
import re
import sys

import group_judge
import stock_controls

NAME = re.compile(r"(?P<scene>[a-z0-9]+)-(?P<server>stock|ours)-(?P<draw>drawn|nodraw|x\d+)-client$")


def grade(reference, run):
    """The verdict on one run held against others, and the report it came with."""
    names = [*reference, run]
    load = stock_controls.load

    for folder in names:    # asked here: the grader is not told the speeds
        try:
            why = stock_controls.outside_limit(load(folder)[1])
        except ValueError as error:
            why = f"a record cannot be read: {error}"
        if why:
            return stock_controls.NO_COMPARISON, f"NO COMPARISON: {folder}: {why}\n"

    def told(folder):       # for the grader the run under test stands where ours does
        steps, about = load(folder)
        # The speeds differ on purpose here; a run that could not keep up still says so.
        return steps, dict(about, server="ours" if folder == run else "stock", speed=None,
                           **{"stands for ours": folder == run})
    stock_controls.load = told
    try:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            verdict = stock_controls.compare(names[0], names[-1], names[1:-1])
    finally:
        stock_controls.load = load
    return verdict, out.getvalue()


def rates(folder):
    """{game: (pictures a second, turns a second)} over the last 30 lines, after loading."""
    out = {}
    for path in glob.glob(os.path.join(folder, "*.frames")):
        with open(path, encoding="ascii") as f:
            rows = [[int(x) for x in line.split("\t")] for line in f if line.count("\t") >= 3]
        rows = rows[-30:]
        ms = sum(r[0] for r in rows)
        if ms:
            out[os.path.basename(path)[:-7]] = (1000 * sum(r[1] for r in rows) / ms,
                                                1000 * sum(r[3] for r in rows) / ms)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    runs = collections.defaultdict(list)
    for folder in sorted(glob.glob(os.path.join(sys.argv[1], "*"))):
        found = NAME.search(os.path.basename(folder))
        if found and os.path.exists(os.path.join(folder, "steps.json")):
            runs[found["scene"], found["server"], found["draw"]].append(folder)
    for scene, server in sorted({key[:2] for key in runs}):
        kinds = sorted((k[2] for k in runs if k[:2] == (scene, server)),
                       key=lambda k: (k != "drawn" and k != "x1", len(k), k))
        base, others = kinds[0], kinds[1:]
        reference_runs = runs[scene, server, base]
        print(f"== {scene} on {server}: " + ", ".join(
            f"{len(runs[scene, server, k])} {k}" for k in kinds))
        jobs = [(base, run, [x for x in reference_runs if x != run])
                for run in reference_runs]
        jobs += [(k, run, reference_runs) for k in others for run in runs[scene, server, k]]
        for kind, run, reference in jobs:
            if not reference:
                continue
            verdict, report = grade(reference, run)
            differs = [line for line in report.split("\n")
                       if line.startswith(("DIFFERS", "          ", "NO COMPARISON"))
                       and "(unclear)" not in line]
            print(f"  {kind:6} {os.path.basename(run)}: {verdict}")
            for line in differs:
                print("      " + line.strip())
        for kind in others:     # the runs of a kind as one group
            verdict, report = group_judge.judge(reference_runs, runs[scene, server, kind])
            print(f"  {kind:6} all runs: {verdict}")
            for line in report:
                print("      " + line.strip())
        for kind in kinds:
            group = runs[scene, server, kind]
            seen = collections.defaultdict(list)
            for folder in group:
                for game, rate in rates(folder).items():
                    seen[game].append(rate)
            for game, values in sorted(seen.items()):
                pictures, turns = zip(*values)
                print(f"  {kind:6} {game:7} pictures/s {min(pictures):.1f} to "
                      f"{max(pictures):.1f}, turns/s {min(turns):.1f} to {max(turns):.1f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
