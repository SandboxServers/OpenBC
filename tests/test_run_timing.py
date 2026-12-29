#!/usr/bin/env python3
"""What run_timing.py makes of charges that change: python tests/test_run_timing.py"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from run_timing import rates, timing  # noqa: E402
from staged_fights import banks_fired    # noqa: E402

# Seconds, bank, change since the line before.
EVEN = [(float(t), 0, -1.0) for t in range(1, 5)]
CASES = [       # name, changes, the rates they give
    ("a unit a second", EVEN, [1.0, 1.0, 1.0]),
    ("ten lines a second", [(t / 8, 0, -0.125) for t in range(25)], [1.0, 1.0, 1.0]),
    ("again after a gap", EVEN[:2] + [(10.0, 0, -7.0), (11.0, 0, -1.0)], [1.0, 1.0]),
    ("one change alone", EVEN[:1], []),
]


def lit_rows_are_passed_over():
    """The pilot's "lit" rows, which follow each "banks" row where there is a target,
    change nothing of what either reader of the banks makes of a log."""
    def said(lit):
        lines = []
        for i, (charge, firing) in enumerate(((5.0, 0), (4.5, 1), (3.5, 1), (3.0, 0))):
            for who in ("Alpha", "Bot"):
                lines.append(f"{i}\t{i / 2}\tbanks\t{who}\t0 0 0\t0 0 1\t{charge}/x/{firing}\ton 1")
                if lit:
                    lines.append(f"{i}\t{i / 2}\tlit\t{who}\tBeta\tPhaser 1=1")
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "alpha.log")
            with open(path, "w", encoding="latin-1") as f:
                f.write("\n".join(lines) + "\n")
            ship = {"systems": [{"type": "phaser", "discharge_rate": 1.0, "max_damage": 100.0}]}
            return timing(folder), banks_fired(path, ship)
    plain = said(False)
    return plain[0]["shots"] == 1 and plain[1] and said(True) == plain


def main():
    wrong = 0
    for name, changes, want in CASES:
        got = rates(changes)
        wrong += got != want
        print("ok  " if got == want else "FAIL", name, "" if got == want else got)
    ok = bool(lit_rows_are_passed_over())
    wrong += not ok
    print("ok  " if ok else "FAIL", "lit rows are passed over")
    print(f"{len(CASES) + 1 - wrong}/{len(CASES) + 1} passed")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
