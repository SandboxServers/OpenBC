#!/usr/bin/env python3
"""What campaign.py counts from a run's logs: python tests/test_campaign.py"""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from campaign import stats  # noqa: E402


def line(t, *fields):
    return "\t".join(["1", str(t), *fields]) + "\n"


def main():
    with tempfile.TemporaryDirectory() as folder:
        def write(name, text):
            with open(os.path.join(folder, name), "w", encoding="latin-1") as f:
                f.write(text)
        write("alpha.log", line(10, "state", "flying") + line(10, "ship", "Alpha", "7") +
              line(11, "players", "2:Alpha,3:Beta") + line(12, "players", "2:Alpha") +
              line(13, "players", "2:Alpha,4:Beta") + line(14, "players", "2:Alpha") +
              line(70, "ship", "Beta", "9"))
        write("beta.log", line(20, "state", "flying") + line(20, "ship", "Beta", "9") +
              line(50, "ship", "Beta", "9"))
        write("beta2.log", line(30, "state", "started"))    # never got in
        write("server.log", line(0, "ship", "Gamma", "1"))  # not a player
        write("steps.json", json.dumps([{"what": "leave Beta"}, {"what": "hold"}]))
        got = stats(folder)
        write("steps.json", json.dumps([{"what": "leave Beta"}, {"what": "crowd 1 120 x"}]))
        crowded = stats(folder)["dropped"]
    want = {"player_s": 90, "joins": 3, "failed": 1, "ships": 2, "dropped": 1}
    assert crowded == 0, crowded    # the second was a bot that was to leave
    print("ok  " if got == want else f"FAIL {got}", "players, joins, ships and drops")
    print(f"{int(got == want)}/1 passed")
    return 0 if got == want else 1


if __name__ == "__main__":
    sys.exit(main())
