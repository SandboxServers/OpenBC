#!/usr/bin/env python3
"""Tests of the reading of shot times: python tests/test_shot_times.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from shot_times import between, seen, shots                       # noqa: E402


def message(when, weapon, way="C>S", opcode=0x19):
    return when, way, "127.0.0.1", True, bytes([opcode]) + weapon.to_bytes(4, "little") + b"x"


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    found = shots([message(1.0, 7), message(1.5, 8), message(2.0, 7, way="S>C"),
                   message(2.5, 7, opcode=0x1A), message(41.0, 7),
                   (42.0, "C>S", "127.0.0.1", False, b"\x19\x01")])
    check("each weapon on its own, only what the shooter sent", found,
          {7: [1.0, 41.0], 8: [1.5]})
    check("a torpedo counts from when it was first seen",
          seen(["1\t9\ttorpedo\t2.5\t11\t0 0 0\n", "2\t9\tship\t1.0\tAlpha\n",
                "3\t9\ttorpedo\t1.5\t12\t0 0 0\n", "4\t9\ttorpedo\t2.6\t11\t0 1 0\n"]),
          [1.5, 2.5])
    check("the times between", between([1.0, 2.5, 6.0]), [1.5, 3.5])
    check("one shot has none", between([1.0]), [])
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
