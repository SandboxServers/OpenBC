#!/usr/bin/env python3
"""stock_host.py: a comparison wants everything there."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_host import HELD, differences, fields           # noqa: E402

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


check("the answer's words, without the question's number",
      fields("\\hostname\\My Game\\numplayers\\1\\final\\\\queryid\\N.1") ==
      {"hostname": "My Game", "numplayers": "1"})
for scene, held in HELD.items():
    run = {"scene": scene, **{what: {"got in": True, "seconds": 3} if "newcomer" in what
                              else True for what in held}}
    check(f"{scene}: alike", differences(run, dict(run)) == [])
    less = {k: v for k, v in run.items() if k != held[-1]}
    check(f"{scene}: gone from both is not passed", differences(less, dict(less)))
    check(f"{scene}: one differs", differences(run, {**run, held[0]: False}))
plain = {"scene": "altered", **{what: True for what in HELD["altered"]}, "Beta changed": ""}
check("a flight in which nothing was changed is not passed",
      differences(plain, dict(plain)))
late = {"scene": "states", **{what: {"got in": True, "seconds": 3} if "newcomer" in what
                              else True for what in HELD["states"]}}
check("when a newcomer got in is not held against",
      differences(late, {**late, "full: a newcomer": {"got in": True, "seconds": 9}}) == [])
check("two scenes are not compared", differences({"scene": "ports"}, {"scene": "states"}))
print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
