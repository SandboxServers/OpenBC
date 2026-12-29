#!/usr/bin/env python3
"""The tool that makes a modded lab does not write into the seat it copies."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import modded_install                                               # noqa: E402


def refused(clean, out, why):
    try:
        modded_install.make(clean, "no archive", out)
    except why:
        return True
    except OSError:         # it went on to the archive, which is not there
        return False
    return False


def main():
    with tempfile.TemporaryDirectory() as top:
        clean = os.path.join(top, "seat")
        os.makedirs(os.path.join(clean, "scripts"))
        ways = [
            ("inside the seat", refused(clean, os.path.join(clean, "modlab"), ValueError)),
            ("deep inside it", refused(clean, os.path.join(clean, "scripts", "x"), ValueError)),
            ("by a way round", refused(clean, os.path.join(top, "no", "..", "seat", "x"),
                                       ValueError)),
            ("there already", refused(clean, clean, FileExistsError)),
            ("beside it, of a like name", not refused(clean, clean + "2", ValueError)),
        ]
        ways.append(("nothing is made", sorted(os.listdir(top)) == ["seat"]
                     and os.listdir(clean) == ["scripts"]))
    for name, ok in ways:
        print("ok  " if ok else "FAIL", name)
    good = sum(ok for _, ok in ways)
    print(f"{good}/{len(ways)} passed")
    return 0 if good == len(ways) else 1


if __name__ == "__main__":
    sys.exit(main())
