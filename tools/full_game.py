#!/usr/bin/env python3
"""What a run of the scene "sixteen" showed of a full game.

    python tools/full_game.py FOLDER [FOLDER ...]

FOLDER is a run of tools/stock_controls.py. For each original client it says how many
players and ships it had at once, what its game's scripts complained of and what the
server list showed; then whether the clients' last scores are the same, what happened to
the last seat, and our server's tick times. It grades nothing.
"""
import collections
import glob
import os
import re
import sys


def pilot_lines(path):
    """(number, time, kind, rest) of every whole line of a pilot's log."""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            fields = line.rstrip("\n").split("\t")
            if len(fields) > 2 and fields[0].isdigit():
                yield int(fields[0]), float(fields[1]), fields[2], fields[3:]


def client(path):
    found = {"players": 0, "ships": 0, "errors": [], "listed": [], "scores": None,
             "lines lost": 0}
    tables = collections.defaultdict(str)
    last, ships, started = None, set(), None
    for number, when, kind, rest in pilot_lines(path):
        if last is not None and number > last + 1:
            found["lines lost"] += number - last - 1
        last = number
        if kind == "players" and rest:
            found["players"] = max(found["players"], len(rest[0].split(",")))
        elif kind == "ship" and len(rest) > 1:
            if started is None or when - started > 0.5:     # one report of all ships
                ships, started = set(), when
            ships.add(rest[1])
            found["ships"] = max(found["ships"], len(ships))
        elif kind == "error":
            found["errors"].append(" ".join(rest))
        elif kind == "listed":
            found["listed"].append(" | ".join(rest))
        elif kind == "table" and len(rest) > 1:
            tables[rest[0]] += rest[1]
        elif kind == "scores" and rest:
            found["scores"] = rest[0]
    return found


def server(path):
    ticks, seats, refused = [], {}, []
    fired = collections.Counter()
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if "Last minute:" in line or "Long tick:" in line:
                ticks.append(line.split("] ", 3)[-1].strip())
            got = re.search(r"slot=(\d+) player name: (.+?)\s*$", line)
            if got:
                seats[got[2]] = int(got[1])
            if "refused:" in line or "Server full" in line:
                refused.append(line.split("] ", 3)[-1].strip())
            got = re.search(r"\[combat\] (.+?) destroyed (?:by|in) .*", line)
            if got:
                fired["destroyed " + got[1]] += 1
            got = re.search(r"(\S+) spawned object", line)
            if got:
                fired["spawned " + got[1]] += 1
    return seats, ticks, refused, fired


def classes_and_starts(path, people=("Alpha", "Beta")):
    """(times two captains had one class at once, collisions within five seconds of a
    spawn) from our server's log."""
    names, flying, spawned = {}, {}, {}
    doubled, inside = [], []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            stamp = re.match(r"\[(\d+):(\d+):([\d.]+)\]", line)
            if not stamp:
                continue
            at = int(stamp[1]) * 3600 + int(stamp[2]) * 60 + float(stamp[3])
            got = re.search(r"slot=(\d+) player name: (.+?)\s*$", line)
            if got:
                names[got[1]] = got[2]
                continue
            got = re.search(r"slot=(\d+) ship initialized: (.+?) \(species=", line)
            if got:
                name = names.get(got[1], "slot " + got[1])
                if name not in people and got[2] in [v for k, v in flying.items() if k != name]:
                    doubled.append(f"{stamp[0]} {name}: a second {got[2]}")
                if name not in people:
                    flying[name] = got[2]
                spawned[name] = at
                continue
            got = re.search(r"\[combat\] (.+?) destroyed (?:by|in) ", line)
            if got:
                flying.pop(got[1], None)
            got = re.search(r"Collision: (.+?) took ([\d.]+)", line)
            if got and at - spawned.get(got[1], -99) < 5:
                inside.append(f"{stamp[0]} {got[1]} took {got[2]}")
    return doubled, inside


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for folder in sys.argv[1:]:
        print("==", folder)
        scores = {}
        for path in sorted(glob.glob(os.path.join(folder, "alpha*.log")) +
                           glob.glob(os.path.join(folder, "beta*.log"))):
            name = os.path.basename(path)[:-4]
            found = client(path)
            scores[name] = found["scores"]
            print(f"  {name}: at most {found['players']} players and {found['ships']} ships at once; "
                  f"{len(found['errors'])} script errors, {found['lines lost']} pilot lines lost; "
                  f"server list: {'; '.join(found['listed']) or 'not seen'}")
            for error in found["errors"][:5]:
                print("     error:", error[:200])
        for name, said in sorted(scores.items()):
            print(f"  last scores on {name}: {said}")
        log = os.path.join(folder, "server.log")
        if os.path.exists(log):
            seats, ticks, refused, fired = server(log)
            print(f"  our server: {len(seats)} names, highest seat {max(seats.values(), default=None)}, "
                  f"Beta in seat {seats.get('Beta')}: destroyed {fired['destroyed Beta']}, "
                  f"spawned {fired['spawned Beta']}")
            doubled, inside = classes_and_starts(log)
            print(f"  two captains in one class at once: {len(doubled)} {'; '.join(doubled[:3])}")
            print(f"  collisions within 5 s of a spawn: {len(inside)} {'; '.join(inside[:3])}")
            for line in refused[:5]:
                print("     ", line)
            for line in ticks[-5:]:
                print("     ", line)
        reports = glob.glob(os.path.join(folder, "*.rpt"))
        print(f"  crash reports: {', '.join(os.path.basename(p) for p in reports) or 'none'}")


if __name__ == "__main__":
    main()
