#!/usr/bin/env python3
"""Tests of the search for the first difference between two servers."""
import collections
import io
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from compare_battles import cut, differences                 # noqa: E402
from trace_to_track import Reader, World as Followed          # noqa: E402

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


def cloak_and_health():
    """A ship that can cloak: the cloak bit comes before the health, whose own bit shares
    its byte (03-dirty-flags.md), and the health runs to the end of the message."""
    world = Followed(io.StringIO(), 0)
    ship = {"name": "Beta", "class": "x", "layout": "P0", "pos": [0.0] * 3, "base": [0.0] * 3,
            "speed": 0.0, "shields": None, "parts": [[None]]}
    world.ships[SHIP] = ship
    # flags 0x60; one byte with two bits: not cloaked, a power byte follows
    body = struct.pack("<IfB", SHIP, 1.0, 0x60) + bytes((0x42, 0x00, 0xFF, 0x64))
    try:
        world.update(0, Reader(body))
    except Exception:                                        # noqa: BLE001
        return False
    return ship["parts"] == [[100.0]]


def main():
    wrong = 0 if cloak_and_health() else 1
    print("FAIL" if wrong else "ok  ", "the cloak bit before the health")
    for name, one, two, want in CASES:
        found = differences(one, two)
        got = found[0][0] if found else None
        wrong += got != want
        print("ok  " if got == want else "FAIL", name, "" if got == want else f"{got}")
    # Reports ten seconds apart: the difference is sure with the second of them only.
    seldom = [(t, [100.0 if t < 10 else 50.0], None) for t in (0, 10, 20)]
    whole = [(t, [100.0], None) for t in (0, 10, 20)]
    world = World({SHIP: {"name": "Beta"}})
    found = differences((world, None, [], [], {SHIP: seldom}),
                        (world, None, [], [], {SHIP: whole}))
    sure = [(d[0], d[5]) for d in found] == [(10, 20)]
    with tempfile.TemporaryDirectory() as folder:
        source, out = os.path.join(folder, "in.tsv"), os.path.join(folder, "out.tsv")
        with open(source, "w", encoding="ascii", newline="\n") as f:
            f.write("".join(f"{100 + t}\tC>S\t0\tr\t00\n" for t in range(10)) + "111\tC>")
        kept = cut(source, out, 100.0, 4.0)
        with open(out, encoding="ascii") as f:
            lines = f.readlines()
        try:
            cut(source, source, 100.0, 4.0)
            refused = False
        except FileExistsError:
            refused = os.path.getsize(source) > 0
    for name, ok in (("a replay cut where it differs",
                      kept == 5 and lines[-1].startswith("104\t")),
                     ("a recording is not written over", refused),
                     ("a difference is sure when it has lasted", sure)):
        wrong += not ok
        print("ok  " if ok else "FAIL", name)
    print(f"{len(CASES) + 4 - wrong}/{len(CASES) + 4} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
