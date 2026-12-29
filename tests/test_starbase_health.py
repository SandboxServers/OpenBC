#!/usr/bin/env python3
"""tools/starbase_health.py on a made-up run."""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import starbase_health                                            # noqa: E402


def row(t, hull, shields="90,80"):
    return "\t".join(["1", str(t), "ship", "Starbase", "1", "0", "0", "0", "0", "0", "0", "0",
                      hull, shields, "0"]) + "\n"


def make(folder, hull, last=19.9):
    with open(os.path.join(folder, "steps.json"), "w", encoding="utf-8") as f:
        json.dump([{"what": "do hold", "ended": 20.0}, {"what": "wait", "ended": 90.0}], f)
    with open(os.path.join(folder, "alpha.log"), "w", encoding="utf-8") as f:
        f.write(row(10.0, "*") + row(last, hull) + row(25.0, "1.00"))


def test_read_and_table():
    with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
        make(a, "2.75")
        make(b, "*")
        theirs, ours = starbase_health.read(a), starbase_health.read(b)
        assert theirs[0] == ("do hold", {"alpha": (2.75, [90.0, 80.0])}), theirs
        assert theirs[1] == ("wait", {"alpha": None}), theirs     # long gone by 90 s
        lines = starbase_health.table([theirs], [ours])
        assert lines[0] == ("step 1 'do hold', alpha, hull: original 2.75 (1 of 1)"
                            " | ours 100 (1 of 1)  apart"), lines
        assert len(lines) == 3 and not lines[1].endswith("apart"), lines


def test_a_player_who_comes_again():
    """Beta leaves and joins: what it saw afterwards is in beta2.log."""
    with tempfile.TemporaryDirectory() as a:
        make(a, "2.75")
        for name, text in (("beta.log", row(19.9, "50.00")), ("beta2.log", row(89.9, "7.00"))):
            with open(os.path.join(a, name), "w", encoding="utf-8") as f:
                f.write(text)
        got = starbase_health.read(a)
        assert got[0][1]["beta"][0] == 50.0 and got[1][1]["beta"][0] == 7.0, got


if __name__ == "__main__":
    test_read_and_table()
    test_a_player_who_comes_again()
    print("2/2 passed")
