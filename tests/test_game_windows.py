#!/usr/bin/env python3
"""Tests of where the lab puts the game's windows."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from game_windows import Window, place                       # noqa: E402

WIDE, SMALL, SIZE = (0, 0, 5120, 1392), (0, 0, 1700, 900), (806, 629)
CASES = [       # name, slot, free area, where
    ("the first", 0, WIDE, (0, 0)),
    ("beside it", 1, WIDE, (806, 0)),
    ("the next row", 6, WIDE, (0, 629)),
    ("a full screen", 2, SMALL, (40, 40)),
    ("a taskbar on the left", 0, (60, 0, 1700, 900), (60, 0)),
    ("most of a second row", 2, (0, 0, 1920, 1040), (0, 411)),
    ("and then a little lower", 4, (0, 0, 1920, 1040), (40, 40)),
    ("a screen smaller than the game", 1, (0, 0, 640, 480), (40, 40)),
]


def main():
    wrong = 0
    for name, slot, area, want in CASES:
        got = place(slot, SIZE, area)
        wrong += got != want
        print("ok  " if got == want else f"FAIL {got}", name)
    Window("no/such/program.exe", 0, "nothing").update()    # no window, no trouble
    print(f"{len(CASES) - wrong}/{len(CASES)} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
