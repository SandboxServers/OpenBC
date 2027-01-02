#!/usr/bin/env python3
"""Every order in the newest version of every scene expects an answer it can get. A run
whose answer is another one is refused on both servers, so a wrong word here leaves a
scene that nothing can ever judge."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scenes                                                       # noqa: E402

# What stock_controls.py answers itself, by the order's first word.
HARNESS = {"join": {"joined", "not let in"}, "leave": {"left"}, "drop": {"gone"}, "close": {"gone"},
           "crowd": {"started"}, "captains": {"started"},
           "query": {"answered"}, "order": {"ordered"},
           "ship": {"ordered"}, "team": {"ordered"}, "knock": {"knocked"}, "stream": {"ordered"}, "wait": {"waited"}, "stall": {"stalled"}, "kill": {"killed"}, "return": {"got in", "not let in"},
           "later": {"scheduled"}, "when": {"scheduled"},
           "server": {"restarted"}, "picture": {"taken"},
           "snap": {"taken"}}
SENT = {"rejoin", "chat", "teamchat", "restart", "quit"}   # the pilot's "sent", else "done"


def possible(do):
    words = do.split()
    if "until the round is over" in do:
        return {"over"}
    if do == "until the round is on":
        return {"on"}
    if words == ["end", "captains"]:
        return {"ended"}
    if words[0] == "do":                    # "do WHAT TARGET SHIP": until SHIP is lost
        return {"lost"} if len(words) > 3 else {"ordered"}
    if words == ["server", "stop"]:
        return {"stopping"}
    if words[0] in HARNESS:
        return HARNESS[words[0]]
    if words[:2] == ["host", "boot"]:       # the harness answers once the player is gone
        return {"booted"}
    if words[0] == "host":                  # a lab order on ours answers as the rule says
        words = words[1:]
    elif words[0] in ("beta", "gamma"):
        words = words[1:]
    if words[0] in ("warpbutton", "dockbutton"):            # greyed out, where that is what the scene shows
        return {"done", "disabled"}
    return {"sent"} if words[0] in SENT else {"done"}


def test_answers():
    wrong = [f"{name} {versions[-1]['version']}: '{r['do']}' expects '{r['answer']}'"
             for name, versions in scenes.SCENES.items() for r in versions[-1]["steps"]
             if r["answer"] not in possible(r["do"])]
    assert not wrong, "\n".join(wrong)


if __name__ == "__main__":
    test_answers()
    print("1/1 passed")
