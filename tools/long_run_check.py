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
            found = len(field) > 4 and re.fullmatch(r"Cap([1-8])", field[4])
            if found:
                seat = int(found[1])
                stay = sum(t <= int(field[0]) for t in begun.get(seat, ()))
                field[4] = alias(seat, max(stay - 1, 0))
            out.write("\t".join(field))


def copy_log(path, to, begun):
    """The watcher's log with the same names in its lines about ships."""
    with open(path, encoding="latin-1") as f, \
            open(to, "w", encoding="latin-1", newline="\n") as out:
        for line in f:
            field = line.split("\t")
            found = len(field) > 15 and field[2] == "ship" \
                and re.fullmatch(r"Cap([1-8])", field[3])
            if found and line.endswith("\n"):
                seat = int(found[1])
                stay = sum(t <= float(field[1]) * 1000 for t in begun.get(seat, ()))
                field[3] = alias(seat, max(stay - 1, 0))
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
            copy_log(seen, os.path.join(a.to, name), begun)
    return subprocess.run([sys.executable, "-B",
                           os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                        "world_check.py"),
                           a.to, "--json", os.path.join(a.to, "found.json"),
                           "--jobs", str(a.jobs)], check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
