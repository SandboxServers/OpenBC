"""tools/message_audit.py: a message that did not reach somebody, or that no recording
has, must not pass for agreement."""
import io
import json
import os
import sys
import tempfile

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
    audit.audit(sides["original"], "a", original)
    audit.audit(sides["ours"], "b", ours)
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


def test_a_stock_client_is_counted_wherever_it_is():
    c = "127.0.0.3"                             # Gamma, a third stock client
    messages = game() + [(2.0, "C>S", c, True, b"\x2a\x20"), (6.0, "C>S", c, True, FIRE),
                         (6.1, "S>C", A, True, FIRE), (6.1, "S>C", B, True, FIRE),
                         (20.0, "C>S", c, True, b"\x0d")]
    messages.sort(key=lambda m: m[0])
    side = audit.Side()
    audit.audit(side, "a", messages)
    assert side.sent[(0x07, "")]["reliable"] == 2, side.sent
    assert not side.own[(0x07, "")], side.own


def test_a_bot_is_not_counted_and_its_copies_are_not_the_servers():
    side = audit.Side()
    audit.audit(side, "a", game(), {A})
    assert not side.sent[(0x07, "")], side.sent
    assert not side.own[(0x07, "")], side.own


def test_who_was_a_bot_is_what_the_run_says():
    with tempfile.TemporaryDirectory() as where:
        assert audit.bots_of(where, {"other": "client"}) == set()
        assert audit.bots_of(where, {"other": "bot"}) == {B}
        with open(os.path.join(where, "steps.json"), "w", encoding="utf-8") as f:
            json.dump([{"what": "join Gamma"}, {"what": "crowd 1 60"},
                       {"what": "crowd 2 60 galaxy 0,0,0 1 Delta 127.0.0.5"}], f)
        assert audit.bots_of(where, {"other": "client"}) == {
            "127.0.0.3", "127.0.0.5", "127.0.0.6"}


def test_state_updates_are_left_out_not_absent():
    text = report(game(), game())
    part = text.split("\n## 1C\n")[1].split("\n## ")[0]
    assert "left out on purpose" in part and "in none of" not in part, part


def test_whole_messages_behind_a_gap_are_read_with_their_own_times():
    stream = audit.GapStream()
    got = list(stream.put(1.0, 0, 0, 1, b"a"))
    for n in (2, 3):                            # 1 never comes
        got += stream.put(float(n), n, 0, 1, b"%d" % n)
    got += stream.flush()
    assert got == [(1.0, b"a"), (2.0, b"2"), (3.0, b"3")], got


def test_the_same_bytes_from_two_players_are_no_echo():
    messages = [(1.0, "C>S", A, True, b"\x2a\x20"), (1.0, "C>S", B, True, b"\x2a\x20"),
                (5.0, "C>S", A, True, FIRE), (5.1, "S>C", B, True, FIRE),
                (5.2, "C>S", B, True, FIRE), (5.3, "S>C", A, True, FIRE),
                (20.0, "C>S", A, True, b"\x0d"), (20.0, "C>S", B, True, b"\x0d")]
    side = audit.Side()
    audit.audit(side, "a", messages)
    assert dict(side.passed[0x07, ""]) == {"all others reliable": 2}, side.passed
    assert not side.own[0x07, ""], side.own


def test_a_bots_relays_are_no_part_of_the_order():
    side = audit.Side()
    audit.audit(side, "a", game(), {A})
    assert not side.order["passed"] or side.order["passed"] == 0, side.order


def test_copies_read_late_are_still_one_sending_each():
    # A's two were written out before either of B's.
    late = [(when, "S>C", p, True, b"\x06same") for p in (A, B) for when in (5.0, 10.0)]
    both = game()[:2] + late + game()[2:]
    text = report(both, both)
    assert "own, to: everybody, reliable 2; bytes 5" in text, text


def test_who_did_not_get_it_is_said_even_if_nobody_did():
    text = report(game(delivered=False), game())
    assert "not to one in" in text.split("\n## 07\n")[1].split("\n## ")[0], text


def test_a_copy_written_down_before_the_send_is_not_its_delivery():
    messages = [(1.0, "C>S", A, True, b"\x2a\x20"), (1.0, "C>S", B, True, b"\x2a\x20"),
                (4.98, "S>C", B, True, FIRE), (5.0, "C>S", A, True, FIRE),
                (20.0, "C>S", A, True, b"\x0d"), (20.0, "C>S", B, True, b"\x0d")]
    side = audit.Side()
    audit.audit(side, "a", messages)
    assert dict(side.passed[0x07, ""]) == {"no other": 1}, side.passed
    assert side.own[0x07, ""], side.own


def test_order_is_the_order_read_not_the_times_written_down():
    one, two = FIRE[:-1] + b"\x01", FIRE[:-1] + b"\x02"
    joined = [(1.0, "C>S", A, True, b"\x2a\x20"), (1.0, "C>S", B, True, b"\x2a\x20")]
    left = [(20.0, "C>S", A, True, b"\x0d"), (20.0, "C>S", B, True, b"\x0d")]
    # The second was written down first and held for the first, then both went in order.
    held = [(6.0, "C>S", A, True, one), (5.0, "C>S", A, True, two),
            (6.1, "S>C", B, True, one), (6.2, "S>C", B, True, two)]
    side = audit.Side()
    audit.audit(side, "a", joined + held + left)
    assert side.order["passed"] == 2, side.order
    assert not side.order["before an earlier one of the same sender"], side.order
    swapped = [(5.0, "C>S", A, True, one), (5.1, "C>S", A, True, two),
               (5.2, "S>C", B, True, two), (5.3, "S>C", B, True, one)]
    side = audit.Side()
    audit.audit(side, "a", joined + swapped + left)
    assert side.order["before an earlier one of the same sender"] == 1, side.order


def test_a_changed_recording_of_the_same_size_is_read_anew():
    kept, read = audit.recorded, []
    audit.recorded = lambda path: read.append(open(path).read()) or [
        (1.0, "C>S", A, True, read[-1].encode())]
    try:
        with tempfile.TemporaryDirectory() as where:
            path = os.path.join(where, "wire.tsv")
            names = []
            for text, when in (("one", 1000), ("two", 2000)):
                with open(path, "w") as f:
                    f.write(text)
                os.utime(path, (when, when))
                names.append(audit.decoded((path, where)))
            assert read == ["one", "two"] and names[0] != names[1], (read, names)
            audit.decoded((path, where))
            assert len(read) == 2, read
            assert not [n for n in os.listdir(where) if n.endswith(".part")]
    finally:
        audit.recorded = kept


if __name__ == "__main__":
    tests = [test for name, test in list(globals().items()) if name.startswith("test_")]
    for test in tests:
        test()
    print(f"{len(tests)}/{len(tests)} passed")
