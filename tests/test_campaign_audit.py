"""tools/campaign_audit.py: a difference is told once, and a side with nothing to read
must not pass for agreement."""
import json
import os
import struct
import sys
import tempfile
import zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import campaign_audit as campaign                           # noqa: E402

CREATE = bytes([0x03, 0, 2]) + bytes(20)
CHAT = bytes([0x2C]) + bytes(9)
GONE = bytes([0x14, 1, 2, 3, 4])


def line(when, way, number, body):
    """A capture line: one packet of one numbered message."""
    head = struct.pack("<BHH", 0x32, (len(body) + 5) | 0x8000, number << 8)
    return f"{int(when * 1000)} Cap1 {way} 0101{(head + body).hex().upper()}\n"


def session(root, name, server, received, extra=None):
    folder = os.path.join(root, name)
    os.makedirs(folder)
    with open(os.path.join(folder, "session.json"), "w", encoding="utf-8") as f:
        json.dump({"server": server}, f)
    text = line(1.0, "}", 0, b"\x2a\x20") + line(2.0, "}", 1, CREATE)
    for i, body in enumerate(received):
        text += line(10.0 + i, "{", i, body)
    text += line(100.0, "}", 2, CHAT)
    if extra:
        text += line(101.0, "}", 3, extra)
    with zipfile.ZipFile(os.path.join(folder, "records.zip"), "w") as z:
        z.writestr("seat1-0001.cap", text)


def run(root, state):
    status = campaign.main([root, "--state", state])
    with open(os.path.join(state, "findings.json"), encoding="utf-8") as f:
        return status, json.load(f)


def test_a_capture_is_read():
    got = list(campaign.packets([line(5.0, "{", 7, GONE), "cut off 01"], "seat1"))
    assert got == [(5.0, "S>C", "seat1", True, GONE)], got


def test_a_difference_is_told_once():
    with tempfile.TemporaryDirectory() as tmp:
        root, state = os.path.join(tmp, "c"), os.path.join(tmp, "s")
        session(root, "a", "original", [CHAT, GONE])
        session(root, "b", "ours", [CHAT])
        status, said = run(root, state)
        ids = [f["id"] for f in said["findings"]]
        assert status == 1 and "only on one side 14" in ids, ids
        assert not any(" 2C" in i for i in ids), ids
        status, said = run(root, state)
        assert status == 0 and said["findings"] and not said["findings"][0]["new"]


def test_nothing_to_compare_with_is_said_and_finds_nothing():
    with tempfile.TemporaryDirectory() as tmp:
        root, state = os.path.join(tmp, "c"), os.path.join(tmp, "s")
        session(root, "a", "original", [CHAT, GONE])
        os.makedirs(os.path.join(root, "b"))
        with zipfile.ZipFile(os.path.join(root, "b", "records.zip"), "w") as z:
            z.writestr("server.log", "")
        status, said = run(root, state)
        assert status == 0 and said["findings"] == []
        assert said["sessions"]["ours"] == [] and said["without captures"] == ["b"]


def test_sessions_of_one_name_and_size_are_told_apart():
    with tempfile.TemporaryDirectory() as tmp:
        one, two, state = (os.path.join(tmp, x) for x in ("one", "two", "s"))
        session(one, "a", "original", [CHAT])
        session(two, "a", "ours", [CHAT])
        sizes = [os.path.getsize(os.path.join(x, "a", "records.zip")) for x in (one, two)]
        assert sizes[0] == sizes[1], sizes
        campaign.main([one, two, "--state", state])
        with open(os.path.join(state, "findings.json"), encoding="utf-8") as f:
            assert json.load(f)["sessions"] == {"original": ["a"], "ours": ["a"]}


def test_what_only_a_client_sent_is_no_difference_between_the_servers():
    with tempfile.TemporaryDirectory() as tmp:
        root, state = os.path.join(tmp, "c"), os.path.join(tmp, "s")
        session(root, "a", "original", [CHAT, GONE])
        session(root, "b", "ours", [CHAT, GONE], extra=bytes([0x13, 0]))
        status, said = run(root, state)
        assert status == 0 and said["findings"] == [], said["findings"]
        assert said["sent by one side's clients only"] == {"original": [], "ours": ["13"]}, said


def test_the_same_on_both_sides_is_no_finding():
    with tempfile.TemporaryDirectory() as tmp:
        root, state = os.path.join(tmp, "c"), os.path.join(tmp, "s")
        session(root, "a", "original", [CHAT, GONE])
        session(root, "b", "ours", [CHAT, GONE])
        status, said = run(root, state)
        assert status == 0 and said["findings"] == [], said["findings"]


if __name__ == "__main__":
    failed = 0
    tests = [v for k, v in sorted(globals().items()) if k.startswith("test_")]
    for test in tests:
        try:
            test()
        except AssertionError as e:
            failed += 1
            print(test.__name__, "FAILED", e)
    print(f"{len(tests) - failed}/{len(tests)} passed")
    sys.exit(1 if failed else 0)
