#!/usr/bin/env python3
"""Do the players' score lists agree with our server's at the end of each round?

    python tools/scoreboard_check.py FOLDER [FOLDER ...]

FOLDER is a run with server.log and the players' logs (alpha.log, beta.log, ...). Before
the server empties its lists for the next round it logs what stood ([score] lines); each
player who was there is held against it, and so against each other. From a script:
check(folder) gives {"rounds": how many ends were checked, "problems": [...]}. Speed 1
only: an accelerated game's clock is not the server's.
"""
import glob
import json
import os
import re
import sys

LINE = re.compile(r"\[score *\] at=(\d+) (player|team)=(\d+) (?:kills=(-?\d+) )?"
                  r"(?:deaths=(-?\d+) )?points=(-?\d+)")
# The order of the game's own tables, as the pilot writes them.
TABLES = ("kills", "deaths", "points", "teams", "team kills", "team points")


def rounds(server_log):
    """[(wall time in seconds, {(table, number): value})], one for each round's end."""
    found = {}
    with open(server_log, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = LINE.search(line)
            if not m:
                continue
            at, kind, number, kills, deaths, points = m.groups()
            said = found.setdefault(int(at) / 1000.0, {})
            number = int(number)
            if kind == "player":
                said["kills", number], said["deaths", number] = int(kills), int(deaths)
                said["points", number] = int(points)
            else:
                said["team kills", number], said["team points", number] = int(kills), int(points)
    return sorted(found.items())


def table(text):
    return {int(n): int(v) for n, _, v in (x.partition(":") for x in text.split(",") if x)}


def lists(player_log):
    """(first time, last time, [(time, [table, ...])]) of one player's game."""
    first, last, out, parts = None, None, [], {}
    with open(player_log, encoding="utf-8", errors="replace") as f:
        for line in f:
            row = line.rstrip("\r\n").split("\t")
            try:
                at = float(row[1])
            except (IndexError, ValueError):
                continue
            first, last = at if first is None else first, at
            if len(row) > 4 and row[2] == "table":      # a long list comes in parts first
                parts.setdefault(int(row[3]), []).append(row[4])
            elif len(row) > 3 and row[2] == "scores":
                tables = (["".join(parts[i]) for i in sorted(parts)] if parts
                          else row[3].split(" "))
                out.append((at, [table(x) for x in tables]))
                parts = {}
    return first, last, out


def check(folder):
    ends = rounds(os.path.join(folder, "server.log"))
    problems, checked = [], 0
    players = {os.path.basename(p)[:-4]: lists(p)
               for p in sorted(glob.glob(os.path.join(folder, "*.log")))
               if os.path.basename(p) != "server.log"}
    for number, (at, server) in enumerate(ends, 1):
        here = {name: seen for name, (first, last, seen) in players.items()
                if first is not None and first < at < last}
        for name, seen in here.items():
            before = [tables for when, tables in seen if when < at]
            if not before:          # nothing told is not an empty list
                problems.append(f"round {number}: {name} told no score list before its end")
                continue
            theirs = before[-1]
            mine = {(TABLES[i], n): v for i, t in enumerate(theirs) if i < len(TABLES)
                    for n, v in t.items()}
            checked += 1
            for key in sorted(set(server) | {k for k in mine if k[0] != "teams"}):
                if server.get(key, 0) != mine.get(key, 0):
                    problems.append(f"round {number}: {key[0]} of {key[1]}: the server has "
                                    f"{server.get(key, 0)}, {name} {mine.get(key, 0)}")
        if not here:
            problems.append(f"round {number}: no player's log spans its end")
    if not ends:
        problems.append("the server logged no score list: no round was emptied")
    return {"rounds": len(ends), "lists": checked, "problems": problems}


def main(folders):
    bad = 0
    for folder in folders:
        found = check(folder)
        bad += bool(found["problems"])
        print(json.dumps({"folder": folder, **found}))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) if len(sys.argv) > 1 else __doc__)
