"""Writes the scenes run05-*: python docs/validation/run05-scenes.py"""
import json
import os

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scenes")
MODES = {"ffa": ("Mission1", 0), "team": ("Mission2", 1), "sides": ("Mission3", 1), "starbase": ("Mission5", 1)}


def step(do, answer, watch=1, look=""):
    return {"do": do, "watch": watch, "answer": answer, "look": look, "events": []}


def scene(mode, end, first):
    mission, team = MODES[mode]
    apart = 40 if mode == "starbase" else 15
    setup = {"mission": mission, "map": 3,
             "Alpha": {"apart": 10, "ship": 7, "at": "0 0 0", "team": 0},
             "Beta": {"apart": 10, "ship": 5, "at": f"0 {apart} 0", "team": team},
             "limits": {"time": 2} if end == "time" else {"frags": 2, "points": 0}}
    if first == "beta":
        setup["beta_first"] = 1
    if mode == "starbase" and end == "goal":
        setup["starbase_hull"] = 100
        del setup["limits"]["frags"]
        setup["limits"] = {"time": 5}
        start = [step("do hold", "ordered"), step("host hull Starbase 100", "done"),
                 step("beside Starbase 0 -230 0", "done", 3), step("do attack Starbase", "ordered"),
                 step("until the round is over", "over", 3, "scores round messages")]
    else:
        start = [step("target Beta", "done"),
                 step("fight until the round is over", "over", 3, "scores round messages")]
    return [{"version": 1, "about": f"RUN-05: {mode}, ending by {end}, {first} joins first.",
             "setup": setup, "players": ["Alpha", "Beta"], "tolerance": {"points": 35},
             "tolerance_from": "docs/validation/run05-rule.md",
             "steps": start + [step("do hold", "ordered"),
                               step("chat after the round", "sent", 2, "messages"),
                               step("restart", "sent", 15, "scores lost messages round"),
                               step("target Beta", "done"),
                               step("do attack Beta Beta", "lost", 3, "scores lost"),
                               step("do hold", "ordered", 3, "scores")]}]


for mode in MODES:
    for end in ("time", "goal"):
        for first in ("alpha", "beta"):
            with open(os.path.join(HERE, f"run05{mode}{end}{first}.json"), "w", newline="\n") as f:
                json.dump(scene(mode, end, first), f, indent=1)
                f.write("\n")
