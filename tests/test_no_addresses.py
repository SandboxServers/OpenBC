"""The project names no address of the original program: python tests/test_no_addresses.py

Every tracked text file is read for two things. One is a label of a decompiler, FUN, DAT,
LAB or PTR before an underscore and hex digits, or s, a name and an address. The other is
a number in the program's code or data, written as an address is: with 0x, after an @, or
as eight digits with two zeros in front. Numbers without any of these pass, so hex dumps
and decimal test data do, and so do the 0x0080.... codes of messages and events.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
# The program's code and data; between them, the codes. In pages of 4096, see above.
RANGES = [(low << 12, (end << 12) - 1) for low, end in ((0x401, 0x800), (0x880, 0xA00))]

END = r"(?![0-9A-Za-z_])"
HEX = r"((?:[0-9A-Fa-f]{2})?[0-9A-Fa-f]{6})" + END              # six digits or eight
LABEL = re.compile(r"(?<![A-Za-z0-9])(?:(?:FUN|DAT|LAB|PTR)_(?:\w+_)?|s_\w+_(?=00))"
                   r"[0-9A-Fa-f]{6,8}(?![0-9A-Za-z])")
NUMBERS = [re.compile(r"0[xX]" + HEX.replace(END, r"(?=[uUlL]{0,3}" + END + ")")),
           re.compile(r"@[ \t]*`?" + HEX),
           re.compile(r"(?<![0-9A-Za-z_])(00[0-9A-Fa-f]{6})" + END)]


def addresses(line):
    """What in a line names an address of the program."""
    found = [m[0] for m in LABEL.finditer(line)]
    for pattern in NUMBERS:
        found += [m[0] for m in pattern.finditer(line)
                  if any(low <= int(m[1], 16) <= high for low, high in RANGES)]
    return found


def files():
    """The tracked files. A copy without git's records is walked instead."""
    done = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, check=False)
    if done.returncode == 0:
        return [n for n in done.stdout.decode("utf-8").split("\0") if n]
    out = []
    for path, folders, names in os.walk(ROOT):
        folders[:] = [f for f in folders
                      if not f.startswith((".", "build")) and f != "__pycache__"]
        out += [os.path.relpath(os.path.join(path, n), ROOT) for n in names]
    return out


# zstd's source, unchanged: its numbers are its own.
VENDORED = "src/shared/telemetry/zstd/zstdenc.c"


def test_the_tree():
    wrong, read = [], 0
    for name in files():
        path = os.path.join(ROOT, name)
        if name.replace(os.sep, "/") == VENDORED:
            continue
        if not os.path.isfile(path):
            continue
        with open(path, "rb") as f:
            data = f.read()
        if b"\0" in data:                                       # not text
            continue
        read += 1
        for at, line in enumerate(data.decode("utf-8", "replace").splitlines(), 1):
            wrong += [f"{name}:{at}: {found}" for found in addresses(line)]
    assert read, "no file was read"
    assert not wrong, "addresses of the original program:\n" + "\n".join(wrong)


# The addresses here are put together, so that this file holds none.
def test_an_address_is_found():
    at = "005B" "17F0"
    for line in (f"at 0x{at}", f"0x{at[2:]}u;", f"at 0X{at.lower()}", f"Update @ {at}",
                 f"@ `{at[2:]}`", f"table {at} |", "FUN" f"_{at}", "_DAT" "_00888860",
                 "&DAT" "_00800074", "LAB" f"_{at.lower()}", "PTR" f"_FUN_{at}",
                 "s" "_Forward_008D94A0", "0x0040" "1000", "0x009F" "FFFF"):
        assert addresses(line), line


def test_codes_and_data_pass():
    for line in ("event 0x0080004E", "0x00800074u", "0x8000F1", "0x8000" "FF",
                 "0x3F800000", "0x00400000", "0x00A00000", "0xFFFFFF", "0x0000010C",
                 "peer+0x9C vtable[0x34]", "00 5B 17 F0", "005b17f000a1", "line 634686",
                 "FUN_NAME", "DAT_SIZE 4", "s_count_100000", "BC_FACTORY_0x1"):
        assert not addresses(line), line


if __name__ == "__main__":
    tests = [v for n, v in sorted(globals().items()) if n.startswith("test_")]
    passed = 0
    for test in tests:
        try:
            test()
            passed += 1
        except AssertionError as error:
            print(f"FAIL {test.__name__}: {error}")
    print(f"{passed}/{len(tests)} passed")
    sys.exit(passed != len(tests))
