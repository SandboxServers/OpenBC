#!/usr/bin/env python3
"""The time from one shot of a weapon to its next, from a tapped run (--tap).

    shot_times.py RUN...

A torpedo or cannon pulse is told to the server by the game that fires it, naming the
tube or cannon by its own number (docs/wire-formats/torpedo-fire-wire-format.md). For each
weapon that fired more than once: the shots, and the times between them in seconds of
game time.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402

FIRE = 0x19


def shots(messages):
    """{weapon: [seconds of each shot]} of (seconds, direction, player, reliable, payload),
    as the shooter sent them, so that no shot counts twice."""
    found = {}
    for when, way, _, _, data in messages:
        if way == "C>S" and len(data) >= 5 and data[0] == FIRE:
            found.setdefault(int.from_bytes(data[1:5], "little"), []).append(when)
    return found


def seen(lines):
    """When the original's host first saw each torpedo and cannon pulse, from the lines it
    writes with the order survey=3, in seconds of game time."""
    first = {}
    for line in lines:
        f = line.rstrip("\n").split("\t")
        if len(f) > 4 and f[2] == "torpedo":
            first.setdefault(f[4], float(f[3]))
    return sorted(first.values())


def between(times):
    return [round(b - a, 2) for a, b in zip(times, times[1:])]


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    for run in argv:
        found = shots(wire_view.messages(os.path.join(run, "wire.tsv")))
        print(run)
        for weapon, times in sorted(found.items()):
            gaps = between(times)
            if gaps:
                print(f"  {weapon:#x}: {len(times)} shots, least {min(gaps)}, middle "
                      f"{sorted(gaps)[len(gaps) // 2]}, most {max(gaps)}")
        if not found:
            print("  no shot")
        with open(os.path.join(run, "server.log"), encoding="latin-1") as f:
            times = seen(f)
        if times:
            print(f"  the host saw {len(times)}, at seconds from the first: "
                  + " ".join(f"{t - times[0]:.1f}" for t in times))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
