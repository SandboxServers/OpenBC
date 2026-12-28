#!/usr/bin/env python3
"""Tests of what is read from a leaving scene: python tests/test_stock_leave.py"""
import copy
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_leave import (NEEDED, STAYING, differences, left_when,    # noqa: E402
                         told_after)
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

    with tempfile.TemporaryDirectory() as folder:
        wire = os.path.join(folder, "wire.tsv")
        plain = bytes([4, 1, 0x05, 10, 0xC0, 2, 0, 4, 10, 0, 0, 0])
        with open(wire, "w", encoding="ascii") as f:
            f.write(f"9.93\tC>S\t127.0.0.3:5000\t{decrypt(plain, sealing=True).hex()}\n")
        check("a goodbye just before the mark is where it starts",
              left_when(wire, 10.0) == 9.93)
        behind = bytes([4, 3, 0x01, 7, 0, 0x02, 0x02, 0x05, 10, 0xC0, 2, 0, 4, 10, 0, 0, 0])
        with open(wire, "w", encoding="ascii") as f:
            f.write(f"9.5\tC>S\t127.0.0.3:5000\t{decrypt(behind, sealing=True).hex()}\n")
        check("also behind other messages of its packet", left_when(wire, 10.0) == 9.5)
        with open(wire, "w", encoding="ascii") as f:
            f.write(f"9.93\tC>S\t127.0.0.3:5000\t{decrypt(plain, sealing=True).hex()}\n")
        check("also when the mark is later", left_when(wire, 20.0) == 9.93)
        with open(wire, "w", encoding="ascii") as f:
            f.write(line(9.0, "S>C", STAYING[0], 0, 0x18))
        check("without one the mark counts", left_when(wire, 20.0) == 20.0)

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
    mute = copy.deepcopy(run)
    mute["told"][STAYING[0]]["players"] = []
    check("nor is the leaving told to neither", bool(differences(mute, mute)))
    less = copy.deepcopy(run)
    del less["told"][STAYING[1]]
    check("nor is one of the two missing from both", bool(differences(less, less)))
    scored = {**run, "stage": "alive",
              "scores": {who: "2:1,4:0 4:1 2:3000" for who in ("Alpha", "Beta", "Again")}}
    check("a scored stage with its tables", not differences(scored, scored))
    near = {**scored, "scores": {**scored["scores"], "Beta": "2:1,4:0 4:1 2:3200"}}
    check("points a little apart are the same", not differences(scored, near))
    for what, sent in (("points far apart", "2:1,4:0 4:1 2:5000"),
                       ("another death", "2:1,4:0 4:2 2:3000"),
                       ("a row gone", "2:1 4:1 2:3000")):
        other = {**scored, "scores": {**scored["scores"], "Again": sent}}
        check(f"{what} is a difference", bool(differences(scored, other)))
    waits = {**scored, "stage": "results",
             "scores": {"Alpha": "2:1", "Beta": "2:1", "Again": ""}}
    check("who comes to the results has no table", not differences(waits, waits))
    bare = {k: v for k, v in scored.items() if k != "scores"}
    check("no score table in either run is not the same", bool(differences(bare, bare)))
    less = {**scored, "scores": {"Alpha": "2:1", "Beta": "2:1"}}
    check("nor is one screen's missing from both", bool(differences(less, less)))
    for empty in ("  ", " "):
        none = {**scored, "scores": dict.fromkeys(scored["scores"], empty)}
        check("nor are tables without a number", bool(differences(none, none)))
    silent = {**waits, "comes again": None}
    check("nor is one who came back and never reported", bool(differences(silent, silent)))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
