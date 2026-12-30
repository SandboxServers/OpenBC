#!/usr/bin/env python3
"""The players' score lists held against what the server had at a round's end."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scoreboard_check                                             # noqa: E402

SERVER = ("[00:01:00.000] [INFO ] [score] at=60000 player=2 kills=1 deaths=0 points=400\n"
          "[00:01:00.000] [INFO ] [score] at=60000 player=3 kills=0 deaths=1 points=0\n")


def run(beta):
    with tempfile.TemporaryDirectory() as folder:
        def write(name, text):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                f.write(text)
        write("server.log", SERVER)
        write("alpha.log", "0\t1.0\tstate\tflying\n"
              "1\t50.0\tscores\t2:1 3:1 2:400\n2\t61.0\tscores\t2:0 3:0 2:0\n")
        write("beta.log", beta)
        return scoreboard_check.check(folder)


def test_agree():
    found = run("0\t1.0\tstate\tflying\n1\t50.0\ttable\t0\t2:1,\n2\t50.0\ttable\t1\t3:1,\n"
                "3\t50.0\ttable\t2\t2:400,\n4\t50.0\tscores\t2:1 cut\n5\t70.0\tstate\tflying\n")
    assert found == {"rounds": 1, "lists": 2, "problems": []}, found


def test_differ():
    found = run("0\t1.0\tstate\tflying\n1\t50.0\tscores\t2:1 3:1 2:399\n5\t70.0\tstate\tx\n")
    assert found["problems"] == ["round 1: points of 2: the server has 400, beta 399"], found


def test_no_list_told():
    found = run("0\t1.0\tstate\tflying\n5\t70.0\tstate\tflying\n")
    assert found["lists"] == 1 and found["problems"] == [
        "round 1: beta told no score list before its end"], found


if __name__ == "__main__":
    test_agree()
    test_differ()
    test_no_list_told()
    print("3/3 passed")
