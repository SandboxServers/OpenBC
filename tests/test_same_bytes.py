"""tools/same_bytes.py: what it says of two recordings. The games themselves are played by
tests/test_stock_wire.c."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import same_bytes  # noqa: E402

ran = good = 0


def check(what, ok):
    global ran, good
    ran += 1
    good += bool(ok)
    print("ok  " if ok else "FAIL", what)


A = {"fight": b"abcdef", "starbase": b"123", "travel": b"xyz"}
lines, same = same_bytes.report(A, dict(A))
check("the same recordings are the same", same and len(lines) == 3 and "6 bytes" in lines[0])
lines, same = same_bytes.report(A, dict(A, fight=b"abXdef"))
check("one other byte is told, and where", not same and "from byte 2 on" in lines[0])
lines, same = same_bytes.report(A, dict(A, travel=b"xyzz"))
check("one byte more at the end is too", not same and "from byte 3 on" in lines[2])
lines, same = same_bytes.report(dict(A, starbase=b""), dict(A, starbase=b""))
check("two empty recordings are not called the same", not same and "nothing" in lines[1])
here = os.path.dirname(os.path.abspath(__file__))
check("what it takes for the games is there",
      all(os.path.exists(os.path.join(here, part)) for part in same_bytes.OF_THE_TEST))
with open(os.path.join(here, same_bytes.TEST + ".c"), encoding="utf-8") as f:
    source = f.read()
check("the games have the names the C test knows", all(f'"{g}"' in source for g in same_bytes.GAMES))

print(f"{good}/{ran} passed")
sys.exit(good != ran)
