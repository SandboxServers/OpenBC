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


def test_a_function_without_a_name():
    # f = map(lambda a, *more: a, f), and one that says nothing back
    for ops, text in (([op(124, 0), op(83)], "(lambda a, *more: a)"),
                      ([op(100, 0), op(83)], "(# not read: a function)")):
        made = code(ops, (None,), (), ("a", "more"), 1, 4)
        data = pyc([op(101, 1), op(100, 0), op(132, 0), op(101, 0), op(131, 2), op(90, 0),
                    op(100, 1), op(83)], ("@@FUNCTION@@", None), ("f", "map"))
        got = read(data.replace(obj("@@FUNCTION@@"), made))
        assert got == f"f = map({text}, f)\n", got


def test_a_dictionary_keeps_its_items():
    # d = {"a": 1}; d["b"] = 2
    ops = [op(104, 0), op(4), op(100, 0), op(2), op(100, 1), op(60), op(90, 0),
           op(100, 2), op(101, 0), op(100, 3), op(60), op(100, 4), op(83)]
    text = read(pyc(ops, (1, "a", 2, "b", None), ("d",)))
    assert text == 'd = {"a": 1}\nd["b"] = 2\n', text


NAMES = ("a", "b", "c", "x", "Go")
A, B, C, X = (op(101, i) for i in range(4))                     # what they hold
TO_B, TO_C, TO_X = (op(90, i) for i in range(1, 4))
NOTHING, TWO, ZERO = (op(100, i) for i in range(3))
POP, SWAP, KEEP = op(1), op(2), op(4) + op(3)                   # KEEP: DUP_TOP, ROT_THREE
LESS, SAME, CAUGHT = op(106, 0), op(106, 2), op(106, 10)
GO = op(101, 4) + op(131, 0) + POP                              # Go()
LEAVE, END_TRY, BREAK = op(87), op(88), op(80)
SKIP, IF_NOT, BACK, NEXT, LOOP, TRY, TRY_FINALLY = 110, 111, 113, 114, 120, 121, 122


def call(name):
    return name + op(131, 0) + POP


def said(parts, text):
    """Lay out parts, a jump as (its code, "place"), a place as "place", and read them."""
    places, size = {}, 0
    for part in parts:
        if isinstance(part, str):
            places[part] = size
        else:
            size += 3 if isinstance(part, tuple) else len(part)
    out = b""
    for part in parts:
        if isinstance(part, tuple):
            out += op(part[0], places[part[1]] - (0 if part[0] == BACK else len(out) + 3))
        elif not isinstance(part, str):
            out += part
    got = read(pyc([out, NOTHING, op(83)], (None, 2, 0), NAMES))
    assert got == text, got


def test_a_chain_of_comparisons_comes_back():
    said([A, B, KEEP, LESS, (IF_NOT, "no"), POP, C, LESS, (SKIP, "done"),
          "no", SWAP, POP, "done", TO_X], "x = a < b < c\n")
    said([A, B, KEEP, LESS, (IF_NOT, "no"), POP, C, KEEP, LESS, (IF_NOT, "no"), POP, TWO, LESS,
          (SKIP, "done"), "no", SWAP, POP, "done", TO_X], "x = a < b < c < 2\n")
    said([A, B, KEEP, LESS, (IF_NOT, "no"), POP, C, LESS, (SKIP, "done"),
          "no", SWAP, POP, "done", (IF_NOT, "else"), POP, GO, (SKIP, "end"), "else", POP, "end"],
         "if a < b < c:\n\tGo()\n")


def test_brackets_stay_where_they_mean_something():
    said([A, op(11), TWO, op(19), TO_X], "x = ((-a) ** 2)\n")
    said([A, TWO, op(19), op(11), TO_X], "x = -(a ** 2)\n")
    said([A, B, LESS, C, SAME, TO_X], "x = (a < b) == c\n")
    said([A, B, C, SAME, LESS, TO_X], "x = a < (b == c)\n")
    said([A, B, LESS, op(12), TO_X], "x = not a < b\n")
    said([A, op(12), B, SAME, TO_X], "x = (not a) == b\n")
    said([A, op(11), B, op(20), TO_X], "x = (-a * b)\n")
    said([A, op(11), op(105, 1), TO_X], "x = (-a).b\n")


def test_a_try_in_a_finally_ends_where_it_ends():
    said([(TRY_FINALLY, "last"), GO, LEAVE, NOTHING, "last",
          (TRY_FINALLY, "inner"), call(A), LEAVE, NOTHING, "inner", call(B), END_TRY,
          call(C), END_TRY, GO],
         "try:\n\tGo()\nfinally:\n\ttry:\n\t\ta()\n\tfinally:\n\t\tb()\n\tc()\nGo()\n")
    said([(TRY, "all"), GO, LEAVE, (SKIP, "end"), "all", POP, POP, POP,
          (TRY_FINALLY, "inner"), call(A), LEAVE, NOTHING, "inner", call(B), END_TRY,
          call(C), (SKIP, "end"), END_TRY, "end", GO],
         "try:\n\tGo()\nexcept:\n\ttry:\n\t\ta()\n\tfinally:\n\t\tb()\n\tc()\nGo()\n")


def test_what_was_caught_has_its_name():
    for store, name in ((POP, ""), (TO_B, ", b"), (op(92, 2) + TO_B + TO_C, ", (b, c)"),
                        (op(92, 1) + TO_B, ", (b,)")):
        said([(TRY, "caught"), GO, LEAVE, (SKIP, "end"), "caught", op(4), A, CAUGHT,
              (IF_NOT, "other"), POP, POP, store, POP, GO, (SKIP, "end"), "other", POP, END_TRY,
              "end", GO], f"try:\n\tGo()\nexcept a{name}:\n\tGo()\nGo()\n")


def test_a_name_is_given_after_an_exec():
    run = A + B + C + op(85)
    said([run, TWO, TO_X, run, GO], "exec a in b, c\nx = 2\nexec a in b, c\nGo()\n")


def test_a_loop_keeps_its_else():
    said([(LOOP, "end"), A, ZERO, "again", (NEXT, "out"), TO_X, BREAK, (BACK, "again"), "out",
          LEAVE, GO, "end", GO], "for x in a:\n\tbreak\nelse:\n\tGo()\nGo()\n")
    said([(LOOP, "end"), "again", A, (IF_NOT, "out"), POP, BREAK, (BACK, "again"), "out", POP,
          LEAVE, GO, "end", GO], "while a:\n\tbreak\nelse:\n\tGo()\nGo()\n")
    said([(LOOP, "end"), "again", A, (IF_NOT, "out"), POP, BREAK, (BACK, "again"), "out", POP,
          LEAVE, "end", GO], "while a:\n\tbreak\nGo()\n")
    # The else belongs to the outer loop, not to the one inside
    said([(LOOP, "end"), A, ZERO, "again", (NEXT, "out"), TO_X,
          (LOOP, "in end"), "in again", B, (IF_NOT, "in out"), POP, GO, (BACK, "in again"),
          "in out", POP, LEAVE, "in end", (BACK, "again"), "out", LEAVE, GO, "end"],
         "for x in a:\n\twhile b:\n\t\tGo()\nelse:\n\tGo()\n")


def test_a_value_with_several_names_is_made_once():
    make = op(101, 4) + op(131, 0)                              # Go()
    a, b, c, dup = op(90, 0), op(90, 1), op(90, 2), op(4)
    said([make, dup, a, b, GO], "a = b = Go()\nGo()\n")
    said([make, dup, a, dup, op(101, 1), op(95, 2), c], "a = b.c = c = Go()\n")
    said([make, dup, op(101, 0), op(100, 1), op(60), b], "a[2] = b = Go()\n")
    said([op(104, 0), dup, a, b], "a = b = {}\n")
    said([make, op(92, 2), a, b, GO], "a, b = Go()\nGo()\n")
    said([make, op(92, 1), a], "a, = Go()\n")
    said([make, op(93, 2), a, b], "[a, b] = Go()\n")
    said([make, op(92, 2), a, op(92, 2), b, c], "a, (b, c) = Go()\n")
    said([make, op(92, 2), op(92, 2), a, op(92, 2), b, c, a], "(a, (b, c)), a = Go()\n")
    said([make, dup, op(92, 2), a, b, c], "a, b = c = Go()\n")


def test_a_small_file_does_not_become_endless_text():
    """Each is a few hundred bytes, and doubles what it has again and again."""
    import time
    twice = [op(4), op(102, 2)]
    dicts = [op(104, 0)] * 30
    for i in range(29):         # {0: d, 1: d} of the next, the innermost first empty
        dicts += [op(4), op(3), op(4), op(3)]
    for ops in ([op(101, 0)] + twice * 60 + [op(90, 1)],
                [op(101, 0)] + [op(4), op(23)] * 60 + [op(1)],
                [op(101, 0)] + [op(4), op(104, 0), op(4), op(3), op(3), op(100, 0), op(60)] * 60
                + [op(90, 1)],
                [op(101, 0)] + [op(4), op(131, 1)] * 60 + [op(1)],
                [op(101, 0)] + [op(92, 65535), op(103, 65535)] * 9 + [op(90, 1)],
                [op(101, 0)] + [op(143, 30000), op(102, 65535)] + [op(90, 1)]):
        began = time.monotonic()
        try:
            text = read(pyc(ops, ("k", None), ("x" * 50, "a")))
        except (ValueError, RecursionError):
            text = ""
        assert len(text) <= pyc15.MOST_WRITTEN, len(text)
        assert time.monotonic() - began < 20


def test_names_out_of_a_module():
    said([op(107, 0), op(108, 1), op(108, 2), POP, GO], "from a import b, c\nGo()\n")
    said([op(107, 0), op(90, 0), GO], "import a\nGo()\n")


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
