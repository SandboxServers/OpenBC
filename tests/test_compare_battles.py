#!/usr/bin/env python3
"""Tests of the search for the first difference between two servers."""
import collections
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from compare_battles import differences                      # noqa: E402

World = collections.namedtuple("World", "ships")
SHIP = 0x4003FFFF


def server(hull, deaths=(), late=0.0):
    """What a server said: the hull as a function of the time, for a minute."""
    rows = [(t / 2 + late, [hull(t / 2), 100.0], [100.0] * 6) for t in range(120)]
    return World({SHIP: {"name": "Beta"}}), None, list(deaths), [], {SHIP: rows}


def falls(at, to=50.0):
    return lambda t: 100.0 if t < at else to


CASES = [       # name, original, ours, when the first difference starts (None: there is none)
    ("the same", server(falls(20)), server(falls(20)), None),
    ("told a second later", server(falls(20)), server(falls(20), late=1.0), None),
    ("a few points", server(falls(20)), server(falls(20, 53.0)), None),
    ("a hit missed", server(falls(20)), server(falls(99)), 20.0),
    ("a hit too many", server(falls(99)), server(falls(20)), 21.5),
    ("a short one", server(falls(99)), server(lambda t: 50.0 if 20 < t < 21 else 100.0),
     None),
    ("the same death", server(falls(99), [(30, SHIP, 2)]), server(falls(99),
     [(31, SHIP, 2)]), None),
    ("a later death", server(falls(99), [(30, SHIP, 2)]), server(falls(99),
     [(50, SHIP, 2)]), 30),
    ("another killer", server(falls(99), [(30, SHIP, 2)]), server(falls(99),
     [(30, SHIP, 3)]), 30),
    ("a death too many", server(falls(99)), server(falls(99), [(40, SHIP, 2)]), 40),
    ("the earlier of two", server(falls(20), [(10, SHIP, 2)]), server(falls(99)), 10),
]


def main():
    wrong = 0
    for name, one, two, want in CASES:
        found = differences(one, two)
        got = found[0][0] if found else None
        wrong += got != want
        print("ok  " if got == want else "FAIL", name, "" if got == want else f"{got}")
    print(f"{len(CASES) - wrong}/{len(CASES)} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
