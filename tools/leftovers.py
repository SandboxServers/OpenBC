#!/usr/bin/env python3
"""What a run of tests left running: the programs started from under some folders.

    leftovers.py before FILE FOLDER...      note what runs now
    leftovers.py after FILE FOLDER...       say what runs that was not noted, and fail

A program counts if its file is under one of the folders or, on Linux, if it runs in one
(Windows and macOS do not tell that without reading the program's memory or further
tools: there only the file counts). On Linux a program whose folder has since been
deleted still counts. A program is the same as one noted when its number, file and time
of start are; where it runs may change.
"""
import json
import os
import subprocess
import sys


def running():
    """{process number: (program file, folder it runs in, time of start)}, "" where not
    known."""
    if os.path.isdir("/proc/self"):
        found = {}
        for n in filter(str.isdigit, os.listdir("/proc")):
            parts = []
            for link in ("exe", "cwd"):
                try:
                    parts.append(os.readlink(f"/proc/{n}/{link}").removesuffix(" (deleted)"))
                except OSError:             # gone, or another user's
                    parts.append("")
            try:
                with open(f"/proc/{n}/stat", "rb") as f:    # field 22, after "(name)"
                    started = f.read().rsplit(b")", 1)[1].split()[19].decode()
            except (OSError, IndexError):
                started = ""
            found[int(n)] = (*parts, started)
        return found
    if os.name == "nt":
        out = subprocess.run(
            ["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_Process | "
             "ForEach-Object { \"$($_.ProcessId)`t$($_.CreationDate.Ticks)`t"
             "$($_.ExecutablePath)\" }"],
            capture_output=True, text=True, check=True).stdout
    else:
        out = subprocess.run(["ps", "-axo", "pid=,lstart=,comm="], capture_output=True,
                             text=True, check=True, env=dict(os.environ, LC_ALL="C")).stdout
    found = {}
    for line in out.splitlines():
        if os.name == "nt":
            parts = line.split("\t")
        else:                               # number, five words of the start, file
            words = line.split(None, 6)
            parts = [words[0], " ".join(words[1:6]), "".join(words[6:])] if words else []
        if len(parts) == 3 and parts[0].strip().isdigit():
            found[int(parts[0])] = (parts[2].strip(), "", parts[1])
    return found


def under(path, folders):
    def plain(p):
        return os.path.normcase(os.path.abspath(p))
    return bool(path) and any(
        plain(path) == plain(f) or plain(path).startswith(plain(f).rstrip(os.sep) + os.sep)
        for f in folders)


def new_ones(before, now, folders):
    """Those of ours that run now and did not before, as (number, program)."""
    def noted(n, exe, started):
        return n in before and (before[n][0], before[n][2]) == (exe, started)
    return [(n, exe) for n, (exe, cwd, started) in sorted(now.items())
            if not noted(n, exe, started)
            and n != os.getpid() and (under(exe, folders) or under(cwd, folders))]


def main(argv):
    if len(argv) < 3 or argv[0] not in ("before", "after"):
        print(__doc__)
        return 2
    mode, file, folders = argv[0], argv[1], argv[2:]
    if mode == "before":
        with open(file, "w", encoding="utf-8") as f:
            json.dump(running(), f)
        return 0
    with open(file, encoding="utf-8") as f:
        before = {int(n): v for n, v in json.load(f).items()}
    left = new_ones(before, running(), folders)
    for n, exe in left:
        print(f"left running: {n} {exe}")
    print(f"{len(left)} programs left running")
    return 1 if left else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
