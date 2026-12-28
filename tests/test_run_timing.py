#!/usr/bin/env python3
"""What run_timing.py makes of charges that change: python tests/test_run_timing.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from run_timing import rates  # noqa: E402

# Seconds, bank, change since the line before.
EVEN = [(float(t), 0, -1.0) for t in range(1, 5)]
CASES = [       # name, changes, the rates they give
    ("a unit a second", EVEN, [1.0, 1.0, 1.0]),
    ("ten lines a second", [(t / 8, 0, -0.125) for t in range(25)], [1.0, 1.0, 1.0]),
    ("again after a gap", EVEN[:2] + [(10.0, 0, -7.0), (11.0, 0, -1.0)], [1.0, 1.0]),
    ("one change alone", EVEN[:1], []),
]


def main():
    wrong = 0
    for name, changes, want in CASES:
        got = rates(changes)
        wrong += got != want
        print("ok  " if got == want else "FAIL", name, "" if got == want else got)
    print(f"{len(CASES) - wrong}/{len(CASES)} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
