#!/usr/bin/env python3
"""Make another lab for stock_lab.py from one there is, without copying what never changes.

    python tools/make_lab.py FROM TO

The game only reads its data and sounds, about nine tenths of a copy: the new lab shares
those files with the old one (hard links, so both must be on one drive). What the game or
the tools write - settings, the pilot's files, scripts - is copied. Changing a shared file
in either lab changes it in both.
"""
import os
import shutil
import sys

GAMES = ("dedi", "client", "client2")
SHARED = ("data", "sfx")                    # folders never written to
SHARED_FILES = ("stbc.exe", "Mss32.dll", "binkw32.dll")
NOT_COPIED = ("pilot.cfg", "orders.cfg", "lab.lock", "stbc.rpt", "screen shots")


def make(old, new):
    """Returns (files shared, files copied)."""
    if os.path.exists(new):
        raise FileExistsError(f"{new} is there already")
    inside = [os.path.join(os.path.realpath(old), game, "") for game in GAMES]
    if any(os.path.normcase(os.path.join(os.path.realpath(new), "")).startswith(
            os.path.normcase(game)) for game in inside):
        raise ValueError(f"{new} is inside what is to be copied")
    count = [0, 0]
    for game in GAMES:
        source = os.path.join(old, game)
        if not os.path.isdir(source):
            continue
        for path, folders, files in os.walk(source):
            inside = os.path.relpath(path, source)
            top = "" if inside == "." else inside.split(os.sep)[0].lower()
            folders[:] = [f for f in folders if f.lower() not in NOT_COPIED]
            target = os.path.normpath(os.path.join(new, game, inside))
            os.makedirs(target, exist_ok=True)
            for name in files:
                if name.lower() in NOT_COPIED:
                    continue
                share = top in SHARED or (not top and name in SHARED_FILES)
                (os.link if share else shutil.copy2)(os.path.join(path, name),
                                                     os.path.join(target, name))
                count[not share] += 1
    return tuple(count)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    shared, copied = make(*sys.argv[1:])
    print(f"{sys.argv[2]}: {shared} files shared, {copied} copied")
    return 0 if shared else 1


if __name__ == "__main__":
    sys.exit(main())
