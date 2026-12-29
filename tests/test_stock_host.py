#!/usr/bin/env python3
"""stock_host.py: a comparison wants everything there."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_host import HELD, differences, fields           # noqa: E402
from stock_queries import QUESTIONS                         # noqa: E402

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


check("the answer's words, without the question's number",
      fields("\\hostname\\My Game\\numplayers\\1\\final\\\\queryid\\N.1") ==
      {"hostname": "My Game", "numplayers": "1"})


def told(state, game, seats):
    answer = f"\\gamemode\\{game}\\mapname\\{state}\\maxplayers\\{seats}"
    return {"restarted: questions": {name: [answer] for name in QUESTIONS}}


def heard(what, other=True):
    """A value for a held thing: the questions are answers, everything else anything."""
    return told("DM", "openplaying", 2)["restarted: questions"] if "questions" in what else other


for scene, held in HELD.items():
    run = {"scene": scene, **{what: {"got in": True, "seconds": 3} if "newcomer" in what
                              else heard(what) for what in held}}
    check(f"{scene}: alike", differences(run, dict(run)) == [])
    less = {k: v for k, v in run.items() if k != held[-1]}
    check(f"{scene}: gone from both is not passed", differences(less, dict(less)))
    check(f"{scene}: one differs", differences(run, {**run, held[0]: False}))
plain = {"scene": "altered", **{what: heard(what) for what in HELD["altered"]}, "Beta changed": ""}
check("a flight in which nothing was changed is not passed",
      differences(plain, dict(plain)))
asked = told("DM", "openplaying", 2)
theirs = told("DM", "debriefing", 8)
other = told("XX", "debriefing", 8)
full = {"scene": "states", **{what: {"got in": True, "seconds": 3} if "newcomer" in what
                              else heard(what) for what in HELD["states"]}}
check("after a restart the state of the game is not held against",
      differences({**full, **theirs}, {**full, **asked}) == [])
check("another answer is", differences({**full, **other}, {**full, **asked}))
check("and an answer missing is",
      differences({**full, "restarted: questions": {}}, {**full, **asked}))
check("even when both lack it",
      differences({**full, "restarted: questions": {}}, {**full, "restarted: questions": {}}))
late = {"scene": "states", **{what: {"got in": True, "seconds": 3} if "newcomer" in what
                              else heard(what) for what in HELD["states"]}}
check("when a newcomer got in is not held against",
      differences(late, {**late, "full: a newcomer": {"got in": True, "seconds": 9}}) == [])
silent = {"scene": "defaults", "answered": False, "at the start": {}, "at the end": {}}
check("two servers that never answered are not alike", differences(silent, dict(silent)))
check("two scenes are not compared", differences({"scene": "ports"}, {"scene": "states"}))
print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
