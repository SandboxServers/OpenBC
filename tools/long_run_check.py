#!/usr/bin/env python3
"""Did the captains of a long run see the world the server had?

    python tools/long_run_check.py RUN TO [--jobs N]

Puts RUN (a folder of long_run.py) into TO as world_check.py reads a run: the server's
track, and one track per stay of a captain, and the watcher's log if there is one. RUN is only read, and may still be running. Then world_check.py looks at TO.
"""
import argparse
import glob
import os
import re
import subprocess
import sys
import zipfile


def alias(seat, stay):
    """A name of its own for one stay of one captain, in letters only: world_check.py
    takes a digit for another run's number."""
    letters = "abcdefghijklmnopqrstuvwxyz"
    return "Cap" + letters[seat - 1] + letters[stay // 26] + letters[stay % 26]


def first_time(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        next(f, None)
        line = f.readline()
    return int(line.split("\t")[0]) if line.endswith("\n") else None


def stay_name(name, at, begun):
    """The name of the stay a captain or the second client was in at a time (ms), or the
    name as it is."""
    found = re.fullmatch(r"Cap([1-8])|Second[0-9]*", name)    # Second1: its name was taken
    if not found or (not found[1] and not begun.get("second")):
        return name
    seat = int(found[1]) if found[1] else "second"
    stay = max(sum(t <= at for t in begun.get(seat, ())) - 1, 0)
    if found[1]:
        return alias(seat, stay)
    letters = "abcdefghijklmnopqrstuvwxyz"
    return "Second" + letters[stay // 26] + letters[stay % 26]


def copy(path, to, begun):
    """A track, whole lines only, each captain's name that of the stay it was then in: a
    captain who comes back uses the same ship numbers again."""
    with open(path, encoding="utf-8", errors="replace") as f, \
            open(to, "w", encoding="utf-8", newline="\n") as out:
        out.write(f.readline())
        for line in f:
            if not line.endswith("\n"):
                continue
            field = line.split("\t")
            if len(field) > 4:
                field[4] = stay_name(field[4], int(field[0]), begun)
            out.write("\t".join(field))


def copy_log(path, to, begun):
    """The watcher's log with the same names in its lines about ships."""
    with open(path, encoding="latin-1") as f, \
            open(to, "w", encoding="latin-1", newline="\n") as out:
        for line in f:
            field = line.split("\t")
            if len(field) > 15 and field[2] == "ship" and line.endswith("\n"):
                field[3] = stay_name(field[3], float(field[1]) * 1000, begun)
                line = "\t".join(field)
            out.write(line)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run")
    ap.add_argument("to")
    ap.add_argument("--jobs", type=int, default=1)
    a = ap.parse_args()
    os.makedirs(a.to)
    packed = os.path.join(a.run, "records.zip")     # a campaign session's folder
    if os.path.exists(packed):
        with zipfile.ZipFile(packed) as z:
            a.run = os.path.abspath(a.to) + ".records"   # not where world_check looks
            z.extractall(a.run, [n for n in z.namelist() if os.path.basename(n) == n])
    stays, begun = [], {}
    for seat in range(1, 9):
        for path in sorted(glob.glob(os.path.join(a.run, f"seat{seat}-*.tsv"))):
            t = first_time(path)
            if t is not None:
                stays.append((seat, len(begun.setdefault(seat, [])), path))
                begun[seat].append(t)
    # The second client's games, one a stay: second.log, second2.log, ...
    games = {}
    for path in glob.glob(os.path.join(a.run, "second*.log")):
        with open(path, encoding="latin-1") as f:
            field = f.readline().split("\t")
        if len(field) > 2:
            games[path] = float(field[1]) * 1000
    begun["second"] = sorted(games.values())
    copy(os.path.join(a.run, "server.tsv"), os.path.join(a.to, "server.tsv"), begun)
    for seat, stay, path in stays:
        name = alias(seat, stay).lower()
        copy(path, os.path.join(a.to, name + ".tsv"), begun)
        open(os.path.join(a.to, name + ".log"), "w", encoding="utf-8").close()
    # The watcher's log, and the original server's; ours writes its log without tabs.
    found = glob.glob(os.path.join(a.run, "watcher*.log")) + \
        glob.glob(os.path.join(a.run, "second*.log"))
    for seen in found + glob.glob(os.path.join(a.run, "server.log")):
        name = os.path.basename(seen)
        with open(seen, "rb") as f:
            theirs = b"\t" in f.readline()
        if theirs:
            if seen in games:
                name = stay_name("Second", games[seen], begun).lower() + ".log"
            copy_log(seen, os.path.join(a.to, name), begun)
    return subprocess.run([sys.executable, "-B",
                           os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                        "world_check.py"),
                           a.to, "--json", os.path.join(a.to, "found.json"),
                           "--jobs", str(a.jobs)], check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
