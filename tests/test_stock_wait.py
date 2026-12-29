#!/usr/bin/env python3
"""stock_wait.py: what a comparison wants to be there, and how close the times."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_wait import SLACK, differences                   # noqa: E402

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


run = {"scene": "stays", "said": [[1.0, "told", "Connecting..."], [46.0, "state", "no game"]],
       "browser": {"player_0": "Alpha"}}
check("a run is like itself", not differences(run, run))
for key in run:
    short = {k: v for k, v in run.items() if k != key}
    check(f"missing on both is not the same: {key}", differences(short, short))
near = {**run, "said": [[1.5, "told", "Connecting..."], [46.0 + SLACK, "state", "no game"]]}
check("times a little apart are the same", not differences(run, near))
far = {**run, "said": [[1.0, "told", "Connecting..."], [60.0, "state", "no game"]]}
check("far apart are not", differences(run, far))
check("another scene is seen", differences(run, {**run, "scene": "restart"}))
check("another word is seen",
      differences(run, {**run, "said": [[1.0, "told", "Full"], [46.0, "state", "no game"]]}))

new = {**run, "scene": "restart", "after the restart": [[9.0, "state", "flying"]]}
check("a restart wants who came after it",
      differences({**new, "after the restart": []}, {**new, "after the restart": []}))
check("and is like itself with it", not differences(new, new))

print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
