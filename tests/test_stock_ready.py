#!/usr/bin/env python3
"""stock_ready.py: what is said and when, and what a comparison wants to be there."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_ready import FIRST_AGAIN, FIRST_READY, differences, heard, script  # noqa: E402

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


lines = [line.split("\t") for line in script(["21aa"], ["21bb"], "03cc").splitlines()]
readies = [(float(line[0]), line[2]) for line in lines if line[4] == "2a20"]
check("the first says ready late, and again",
      readies[-2:] == [(FIRST_READY, "0"), (FIRST_AGAIN, "0")] and readies[0][1] == "1")
check("in the order said", [float(x[0]) for x in lines] == sorted(float(x[0]) for x in lines))

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "heard.tsv")
    with open(path, "w", encoding="ascii") as f:
        for when, who, data in ((1.0, 0, "0001"), (12.0, 0, "17aabb"), (31.0, 0, "35"),
                                (31.0, 0, "1c00"), (46.0, 0, "36"), (20.0, 1, "03")):
            f.write(f"{when:.3f}\tS>C\t{who}\t-\t{data}\n")
    got = heard(path)
check("by client and stage, without the state updates",
      got["First"] == {"set up": ["0x00/2"], "another comes": ["0x17/3"],
                       "ready": ["0x35/1"], "ready again": ["0x36/1"]}
      and got["Second"] == {"another comes": ["0x03/1"]})

run = {"First": got["First"], "Second": got["Second"], "browser": [{"numplayers": "1"}],
       "replay": 0}
check("a run is like itself", not differences(run, run))
for key in run:
    short = {k: v for k, v in run.items() if k != key}
    check(f"missing on both is not the same: {key}", differences(short, short))
less = {**run, "First": {**got["First"], "ready again": []}}
check("a message less is seen", differences(run, less))

print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
