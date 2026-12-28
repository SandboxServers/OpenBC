#!/usr/bin/env python3
"""Tests of what is read from a leaving scene: python tests/test_stock_leave.py"""
import copy
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_leave import NEEDED, STAYING, differences, told_after     # noqa: E402
from wire_view import decrypt                                        # noqa: E402


def line(at, way, host, number, *payload, reliable=True):
    """A recorded datagram with one message of the given bytes."""
    extra = [number, 0] if reliable else []     # its sequence number
    length = 3 + len(extra) + len(payload)
    plain = bytes([1, 1, 0x32, length, 0x80 if reliable else 0, *extra, *payload])
    return f"{at}\t{way}\t{host}:5000\t{decrypt(plain, sealing=True).hex()}\n"


def main():
    results = []

    def check(name, ok):
        results.append(ok)
        print("ok  " if ok else "FAIL", name)

    with tempfile.TemporaryDirectory() as folder:
        wire = os.path.join(folder, "wire.tsv")
        with open(wire, "w", encoding="ascii") as f:
            f.write(line(1.0, "S>C", STAYING[0], 0, 0x18))
            f.write(line(3.0, "S>C", STAYING[0], 1, 0x06))
            f.write(line(3.0, "C>S", STAYING[0], 0, 0x07))
            f.write(line(3.0, "S>C", "127.0.0.3", 0, 0x08))
        told = told_after(wire, 2.0)
    check("what one who stays is sent after the leaving",
          dict(told[STAYING[0]]["game"]) == {"0x06": 1})
    check("and nothing for the other", not told[STAYING[1]]["game"])

    run = {"left at": 1.0, "browser 5 s after": "3 of 8", "browser 75 s after": "2 of 8",
           "comes again": True, "its number": 5,
           "told": {host: {"players": ["4 about 4"], "game": {"0x18": 1}}
                    for host in STAYING}}
    later = {**run, "left at": 9.0}
    check("the same but for the time", not differences(run, later))
    other = copy.deepcopy(run)
    other["told"][STAYING[1]]["game"]["0x06"] = 2
    check("another message is a difference", bool(differences(run, other)))
    for key in NEEDED:
        less = {k: v for k, v in run.items() if k != key}
        check(f"no {key} in either run is not the same", bool(differences(less, less)))
    less = copy.deepcopy(run)
    del less["told"][STAYING[1]]
    check("nor is one of the two missing from both", bool(differences(less, less)))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
