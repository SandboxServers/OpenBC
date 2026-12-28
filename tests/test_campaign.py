#!/usr/bin/env python3
"""What campaign.py counts from a run's logs: python tests/test_campaign.py"""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from campaign import originals, rows, stats, summary  # noqa: E402


def line(t, *fields):
    return "\t".join(["1", str(t), *fields]) + "\n"


def added_up():
    head = "start\tpair\tscene\tspeed\tcode\t" + "\t".join(
        f"{s}_{k}" for s in ("stock", "ours")
        for k in ("rc", "within", "player_s", "joins", "world_s", "folder"))

    def pair(speed, ours_within):
        return "\t".join(["1", "p", "ram", speed, "c", "0", "", "1800", "2", "3.0", "here",
                          "0", ours_within, "3600", "2", "", "there"])
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "campaign.tsv")
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join([head, pair("1", ""), "# a day", pair("4", "False")]) + "\n")
        table = rows(path)
        os.mkdir(os.path.join(folder, "here"))
        found = originals(table, "ram", 1, "c", folder)
    said = summary(table)
    return (len(table) == 2 and found == [os.path.join(folder, "here")]
            and "c\t1\tstock\t1\t0\t0.50\t2\t0\t0\t0\t3\t6" in said
            and "c\t4\tours\t0\t1\t0.00\t0\t0\t0\t0\t0\t-" in said)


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
    table = added_up()
    print("ok  " if table else "FAIL", "the table is added up, and its runs of the original found")
    print(f"{(got == want) + table}/2 passed")
    return 0 if got == want and table else 1


if __name__ == "__main__":
    sys.exit(main())
