#!/usr/bin/env python3
"""Do games that draw nothing play as drawn ones do? Grades each run without drawing
against the drawn runs of the same scene on the same server, with the rules that compare
two servers (stock_controls.py --compare), and each drawn run against the other drawn
ones, for how much runs differ by themselves. Also the rates from the .frames files.

    python tools/compare_drawn.py FOLDER

FOLDER holds runs named ...-SCENE-SERVER-drawn-client and ...-SCENE-SERVER-nodraw-client.
"""
import collections
import contextlib
import glob
import io
import os
import re
import sys

import stock_controls

NAME = re.compile(r"(?P<scene>[a-z]+)-(?P<server>stock|ours)-(?P<draw>drawn|nodraw)-client$")


def grade(reference, run):
    """The verdict on one run held against others, and the report it came with."""
    names = [*reference, run]
    load = stock_controls.load

    def told(folder):       # for the grader the run under test stands where ours does
        steps, about = load(folder)
        return steps, dict(about, server="ours" if folder == run else "stock")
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
            rows = [[int(x) for x in line.split("\t")] for line in f if line.count("\t") == 3]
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
        drawn, plain = runs[scene, server, "drawn"], runs[scene, server, "nodraw"]
        print(f"== {scene} on {server}: {len(drawn)} drawn, {len(plain)} not")
        jobs = [("drawn", run, [x for x in drawn if x != run]) for run in drawn]
        jobs += [("nodraw", run, drawn) for run in plain]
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
        for kind, group in (("drawn", drawn), ("nodraw", plain)):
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
