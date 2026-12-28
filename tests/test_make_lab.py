#!/usr/bin/env python3
"""Tests of the copying of a lab: what is shared and what is a copy."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from make_lab import make                                    # noqa: E402

FILES = {       # name: what becomes of it
    "stbc.exe": "shared", "data/a.nif": "shared", "data/deep/b.tga": "shared",
    "sfx/c.mp3": "shared", "options.cfg": "copied", "scripts/App.pyc": "copied",
    "scripts/data/d.pyc": "copied", "pilot.cfg": "left", "Screen Shots/e.bmp": "left",
}


def became(old, new):
    if not os.path.exists(new):
        return "left"
    return "shared" if os.path.samefile(old, new) else "copied"


def main():
    wrong = 0
    with tempfile.TemporaryDirectory() as folder:
        old, new = os.path.join(folder, "old"), os.path.join(folder, "new")
        for name in FILES:
            path = os.path.join(old, "client", name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="ascii") as f:
                f.write(name)
        counts = make(old, new)
        for name, want in FILES.items():
            got = became(os.path.join(old, "client", name), os.path.join(new, "client", name))
            wrong += got != want
            print("ok  " if got == want else "FAIL", name, "" if got == want else got)
        ok = counts == (4, 3)
        wrong += not ok
        print("ok  " if ok else "FAIL", "counted", "" if ok else counts)
        try:
            make(old, new)
            ok = False
        except FileExistsError:
            ok = True
        wrong += not ok
        print("ok  " if ok else "FAIL", "nothing is made over")
        try:
            make(old, os.path.join(old, "client", "data", "copy"))
            ok = False
        except ValueError:
            ok = not os.path.exists(os.path.join(old, "client", "data", "copy"))
        wrong += not ok
        print("ok  " if ok else "FAIL", "no lab is made inside the one it is made from")
    print(f"{len(FILES) + 3 - wrong}/{len(FILES) + 3} passed")
    return 0 if not wrong else 1


if __name__ == "__main__":
    sys.exit(main())
