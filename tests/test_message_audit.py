"""tools/message_audit.py: a message that did not reach somebody, or that no recording
has, must not pass for agreement."""
import io
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import message_audit as audit                               # noqa: E402

A, B = "127.0.0.1", "127.0.0.2"
FIRE = bytes.fromhex("07288100 00d80080 00000000 00050000 40000000 00000000 00")


def game(delivered=True, fired=True):
    messages = [(1.0, "C>S", A, True, b"\x2a\x20"), (1.0, "C>S", B, True, b"\x2a\x20")]
    if fired:
        messages.append((5.0, "C>S", A, True, FIRE))
        if delivered:
            messages.append((5.1, "S>C", B, True, FIRE))
    messages += [(20.0, "C>S", A, True, b"\x0d"), (20.0, "C>S", B, True, b"\x0d")]
    return messages


def report(original, ours):
    sides = {"original": audit.Side(), "ours": audit.Side()}
    audit.audit(sides["original"], "a", original, False)
    audit.audit(sides["ours"], "b", ours, False)
    out = io.StringIO()
    audit.report(sides, out)
    return out.getvalue()


def section(text, code):
    return text.split(f"\n## {code}\n")[1].split("\n## ")[0]


def test_passed_on():
    text = section(report(game(), game()), "07")
    assert text.count("passed on: all others reliable 1") == 2, text


def test_not_delivered():
    text = section(report(game(), game(delivered=False)), "07")
    assert "passed on: no other 1" in text, text


def test_missing_on_one_side():
    text = section(report(game(), game(fired=False)), "07")
    assert "ours: in none of 1 recordings" in text, text


def test_missing_on_both_sides():
    text = section(report(game(fired=False), game(fired=False)), "07")
    assert "original: in none" in text and "ours: in none" in text, text


def test_the_same_message_twice_in_a_burst():
    sends = [(9.0, "S>C", p, True, b"\x06same") for p in (A, A, B, B)]
    both = game() + sends
    both.sort(key=lambda m: m[0])
    text = report(both, both)
    assert "own, to: everybody, reliable 2; bytes 5" in text, text


if __name__ == "__main__":
    tests = [test for name, test in list(globals().items()) if name.startswith("test_")]
    for test in tests:
        test()
    print(f"{len(tests)}/{len(tests)} passed")
