#!/usr/bin/env python3
"""Tests of the reading of who is told what about players: python tests/test_stock_roster.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from sense_table import blind, other_steps                        # noqa: E402
from stock_roster import about_players, rows                      # noqa: E402
from wire_view import decrypt                               # noqa: E402


def line(when, way, who, *messages):
    plain = bytes([1, len(messages)]) + b"".join(messages)
    return f"{when}\t{way}\t{who}\t{decrypt(plain, sealing=True).hex()}\n"


def message(kind, number, rest):
    body = bytes([0x80]) + number.to_bytes(2, "little") + rest
    return bytes([kind, len(body) + 2]) + body


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    who = "127.0.0.1:5000"
    name = message(0, 1, bytes([3]) + bytes([10, 1, 2, 3]) + "Ann\0".encode("utf-16-le"))
    gone = message(5, 2, bytes([3]) + bytes([10, 1, 2, 3]))
    found = about_players([line(1.0, "S>C", who, name), line(2.0, "S>C", who, name),
                           line(3.0, "C>S", who, gone), line(4.0, "S>C", who, gone)])
    check("each once, only what the server sends, with number and name", found,
          [(1.0, "127.0.0.1", 0, 3, "Ann"), (4.0, "127.0.0.1", 5, 3, "")])
    twice = [line(1.0, "S>C", who, name), line(2.0, "S>C", who, name)]
    check("with repeats, as often as it was sent",
          [found[0] for found in about_players(twice, repeats=True)], [1.0, 2.0])
    boot = message(4, 3, bytes([1, 3]))
    check("a boot: its reason and who", about_players([line(5.0, "S>C", who, boot)]),
          [(5.0, "127.0.0.1", 4, 3, "reason 1")])
    check("the address is not in it", "10.1.2.3" in repr(found), False)
    said = [[1, 2.0, "players", "2:Rook,3:rook1"], [2, 2.0, "scores", "2:0 2:0"],
            [3, 9.0, "scores", "2:0,3:0 3:1"]]
    check("the score table is the last one told", rows(said),
          {"players": ["2:Rook,3:rook1"], "scores": ["2:0,3:0 3:1"]})
    check("and says when none was told", rows(said[:1]),
          {"players": ["2:Rook,3:rook1"], "scores": None})
    check("a run without sensor readings is no evidence",
          [blind([("wait", (None, "", False), None)] * 2),
           blind([("wait", (2000, "", False), None)]),
           blind([("wait", (None, "", False), None), ("near", (2000, "1100", True), 40)])],
          [True, True, False])
    def steps(*names):
        return [(name, (2000, "1100", True), 40) for name in names]

    check("only runs with the same steps in the same order are compared",
          [other_steps([steps("a", "b"), steps("a", "b")]),
           other_steps([steps("a", "b"), steps("a", "b", "c")]),
           other_steps([steps("a", "b"), steps("a")]),
           other_steps([steps("a", "b"), steps("b", "a")]),
           other_steps([steps("a", "b"), steps("a", "c")])],
          [False, True, True, True, True])
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
