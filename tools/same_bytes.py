"""Whether two versions of the server send the same bytes to players without a mod.

    python3 tools/same_bytes.py OLD NEW

OLD and NEW are two folders with the project's source, such as main and a branch. Both are
built by their own Makefile, in a copy, with NEW's games of tests/test_stock_wire.c: a fight,
a round at a starbase, and a journey with warp, cloak and tractor beam. What the players are
sent in each is then held against each other, byte for byte. Ends with 0 only if all are the
same.

For a change that must not be noticed without a mod. One that is meant to change what is sent
differs here, and that is no fault. It is no test of the suite, as it takes two versions; the
suite has the half that needs one: the same game played twice gives the same bytes.
Needs make and a C compiler. Listens on 127.0.0.1 only.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

GAMES = "fight", "starbase", "travel"
PARTS = "src", "include", "tests", "tools", "manifests", "data", "Makefile"
TEST = "test_stock_wire"
# what the games are made of; an older version may have none of it, or less
OF_THE_TEST = f"{TEST}.c", "wire_guests.h", "memory_net.h", "event_message.h"


def first_difference(a, b):
    """Where two recordings part, None if they are the same."""
    if a == b:
        return None
    return next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))


def copied(source, to):
    for part in PARTS:
        path = os.path.join(source, part)
        if os.path.isdir(path):
            shutil.copytree(path, os.path.join(to, part))
        elif os.path.exists(path):
            shutil.copy2(path, to)
        elif part in ("src", "Makefile"):
            raise SystemExit(f"{source} has no {part}: not the project's source")


def played(folder, jobs):
    """What the players were sent in each game, by its name."""
    exe = ".exe" if os.name == "nt" else ""
    test = f"build/tests/{TEST}{exe}"
    made = subprocess.run(["make", f"-j{jobs}", test], cwd=folder, capture_output=True,
                          text=True, check=False)
    if made.returncode:
        raise SystemExit(f"{folder} did not build:\n{(made.stdout + made.stderr)[-1500:]}")
    out = {}
    for game in GAMES:
        name = f"{game}.bin"
        ran = subprocess.run([os.path.join(folder, test), game, name], cwd=folder,
                             capture_output=True, text=True, check=False, timeout=300)
        if ran.returncode:
            raise SystemExit(f"the game {game} went wrong ({ran.returncode}):\n"
                             f"{(ran.stdout + ran.stderr)[-800:]}")
        with open(os.path.join(folder, name), "rb") as f:
            out[game] = f.read()
    return out


def report(old, new):
    """The lines to print, and whether all are the same."""
    lines, same = [], True
    for game in GAMES:
        at = first_difference(old[game], new[game])
        if at is None and old[game]:
            lines.append(f"{game}: the same {len(old[game])} bytes")
            continue
        same = False
        lines.append(f"{game}: nothing was sent" if at is None else
                     f"{game}: DIFFERENT from byte {at} on ({len(old[game])} bytes before, "
                     f"{len(new[game])} now)")
    return lines, same


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old")
    ap.add_argument("new")
    ap.add_argument("--jobs", type=int, default=8)
    a = ap.parse_args(argv)
    with tempfile.TemporaryDirectory(prefix="same-bytes-") as room:
        sent = []
        for name, source in (("old", a.old), ("new", a.new)):
            folder = os.path.join(room, name)
            os.mkdir(folder)
            copied(source, folder)
            for part in OF_THE_TEST:
                shutil.copy2(os.path.join(a.new, "tests", part), os.path.join(folder, "tests"))
            sent.append(played(folder, a.jobs))
    lines, same = report(*sent)
    print("\n".join(lines))
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
