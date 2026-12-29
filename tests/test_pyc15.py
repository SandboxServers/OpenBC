#!/usr/bin/env python3
"""tools/pyc15.py on compiled code made here by hand: no game file is needed."""
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import pyc15                                                    # noqa: E402


def obj(value):
    """A value as Python 1.5 marshals it."""
    if value is None:
        return b"N"
    if isinstance(value, int):
        return b"i" + struct.pack("<i", value)
    if isinstance(value, float):
        text = repr(value).encode()
        return b"f" + bytes([len(text)]) + text
    if isinstance(value, (str, bytes)):
        raw = value.encode() if isinstance(value, str) else value
        return b"s" + struct.pack("<i", len(raw)) + raw
    return b"(" + struct.pack("<i", len(value)) + b"".join(map(obj, value))


def op(code, arg=None):
    return bytes([code]) if arg is None else bytes([code]) + struct.pack("<H", arg)


def pyc(ops, consts, names):
    head = b"c" + struct.pack("<4h", 0, 0, 4, 0)
    body = (obj(b"".join(ops)) + obj(consts) + obj(names) + obj(()) + obj("made.py")
            + obj("?") + struct.pack("<h", 1) + obj(b""))
    return pyc15.MAGIC + b"\0\0\0\0" + head + body


def read(data):
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "made.pyc")
        with open(path, "wb") as f:
            f.write(data)
        return pyc15.source(path)


def test_a_part_as_a_ship_file_makes_it():
    # Gun = App.PhaserProperty_Create("Gun"); Gun.SetCharge(1.0e+20, -2)
    ops = [op(127, 1), op(101, 0), op(105, 1), op(100, 0), op(131, 1), op(90, 2),
           op(127, 2), op(101, 2), op(105, 3), op(100, 1), op(100, 2), op(11),
           op(131, 2), op(1), op(100, 3), op(83)]
    text = read(pyc(ops, ("Gun", 1e20, 2, None),
                    ("App", "PhaserProperty_Create", "Gun", "SetCharge")))
    # The number is written out: the ship files' reader takes no exponent.
    assert text == ('Gun = App.PhaserProperty_Create("Gun")\n'
                    "Gun.SetCharge(100000000000000000000.0, -2)\n"), text


def test_branches_and_loops_come_back():
    # for x in many: / if x and y: Go() / else: break
    ops = [op(120, 45), op(101, 0), op(100, 0), op(127, 1), op(114, 32), op(90, 1),
           op(101, 1), op(111, 4), op(1), op(101, 2),
           op(111, 11), op(1), op(101, 3), op(131, 0), op(1), op(110, 2),
           op(1), op(80), op(113, 9), op(87), op(100, 1), op(83)]
    text = read(pyc(ops, (0, None), ("many", "x", "y", "Go")))
    assert text == ("for x in many:\n\tif (x and y):\n\t\tGo()\n"
                    "\telse:\n\t\tbreak\n"), text


def code(ops, consts, names=(), local=(), args=0, flags=0):
    return (b"c" + struct.pack("<4h", args, len(local), 4, flags) + obj(b"".join(ops))
            + obj(consts) + obj(names) + obj(local) + obj("made.py") + obj("f")
            + struct.pack("<h", 1) + obj(b""))


def test_functions_keep_their_signature_and_a_body():
    # def f(a, *more, **named): pass
    made = code([op(100, 0), op(83)], (None,), (), ("a", "more", "named"), 1, 4 | 8)
    ops = [op(100, 0), op(132, 0), op(90, 0), op(100, 1), op(83)]
    marker = "@@FUNCTION@@"
    data = pyc(ops, (marker, None), ("f",)).replace(obj(marker), made)
    text = read(data)
    assert text == "def f(a, *more, **named):\n\tpass\n", text


def test_a_dictionary_keeps_its_items():
    # d = {"a": 1}; d["b"] = 2
    ops = [op(104, 0), op(4), op(100, 0), op(2), op(100, 1), op(60), op(90, 0),
           op(100, 2), op(101, 0), op(100, 3), op(60), op(100, 4), op(83)]
    text = read(pyc(ops, (1, "a", 2, "b", None), ("d",)))
    assert text == 'd = {"a": 1}\nd["b"] = 2\n', text


def test_what_cannot_be_said_is_marked_and_the_rest_kept():
    ops = [op(86), op(101, 0), op(131, 0), op(1), op(100, 0), op(83)]
    text = read(pyc(ops, (None,), ("Go",)))
    assert text == "# not read: 86\nGo()\n", text


def test_another_pythons_file_is_refused():
    try:
        read(b"\x42\x0d\r\n" + pyc([op(100, 0), op(83)], (None,), ())[4:])
    except ValueError:
        return
    raise AssertionError("read a file Python 1.5 did not compile")


def main():
    tests = [v for k, v in sorted(globals().items()) if k.startswith("test_")]
    for test in tests:
        test()
    print(f"{len(tests)}/{len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
