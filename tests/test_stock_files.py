#!/usr/bin/env python3
"""stock_files.py: a change is taken back, and a comparison wants everything there."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_files import (ANSWERED, CHANGES, EXTRA_FROM, changed, differences,  # noqa: E402
                         sent, settled)

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


def read(path):
    if not os.path.exists(path):
        return None
    with open(path, "rb") as f:
        return f.read()


def changes():
    with tempfile.TemporaryDirectory() as scripts:
        for name in {name for how, name in CHANGES.values() if how != "added"} | {EXTRA_FROM}:
            path = os.path.join(scripts, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(name.encode())
        for kind, (how, name) in CHANGES.items():
            path = os.path.join(scripts, name)
            shared = path + ".link"
            before = read(path)
            if before is not None:
                os.link(path, shared)
            try:
                with changed(scripts, kind):
                    there = read(path)
                    other = read(shared)
                    raise KeyError(kind)
            except KeyError:
                pass
            check(f"{kind}: the change is made",
                  there != before and (there is None) == (how == "gone"))
            check(f"{kind}: and taken back after an error", read(path) == before)
            if before is not None:
                check(f"{kind}: a file shared with another lab is left alone",
                      other == before and read(shared) == before)
                os.remove(shared)


def comparing():
    run = {"change": "ship", "changed": "x", "changed said": [[1.0, "told", "Refused"]],
           "changed sent": {"kinds": {"0x20": 1, "0x22": 1}, "refused": ["22"]},
           "browser": {"player_0": "Alpha"}, "again said": [[2.0, "state", "flying"]],
           "again sent": {"kinds": {"0x20": 5}, "refused": []},
           "browser again": {"player_0": "Alpha", "player_1": "Gamma"}}
    later = {**run, "changed said": [[9.0, "told", "Refused"]]}
    check("times do not count", not differences(run, later))
    for key in run:
        short = {k: v for k, v in run.items() if k != key}
        check(f"missing on both is not the same: {key}", differences(short, short))
    for key in ("changed sent", "again sent"):
        unasked = {**run, key: {"kinds": {}, "refused": []}}
        check(f"no file check on both is not the same: {key}", differences(unasked, unasked))
    check("another text is seen",
          differences(run, {**run, "changed said": [[1.0, "told", "Other"]]}))


def answering():
    run = {what: [] for what in ANSWERED}
    run.update({"change": "longer", "answer": "Cancel", "shown": True,
                "dialog": [["shown", "OK/Cancel"]], "file written": False,
                "shown again": True, "sent": {"kinds": {"0x25": 1}},
                "browser": {"numplayers": "1", "player_0": "Alpha"},
                "browser again": {"numplayers": "1", "player_0": "Alpha"}})
    check("two answered runs alike", differences(dict(run), dict(run)) == [])
    check("one wrote the file", differences(run, {**run, "file written": True}))
    for what in ("change", "dialog", "file written", "again said"):
        less = {k: v for k, v in run.items() if k != what}
        check(f"{what} gone from both is not passed", differences(less, dict(less)))
    none = {**run, "shown": False}
    check("no box on either side is not passed", differences(none, dict(none)))
    gone = {**run, "shown again": False, "again said": []}
    check("nothing on either side of coming again is not passed",
          differences(gone, dict(gone)))
    flew = {**gone, "again said": [[1.0, "state", "flying"]]}
    check("one who came again and flew is", differences(flew, dict(flew)) == [])


def sending():
    wire = [(5.0, "S>C", "127.0.0.3", True, b"\x22\x01\x00a"),
            (6.0, "S>C", "127.0.0.3", True, b"\x22\x01\x00a"),
            (1.0, "S>C", "127.0.0.3", True, b"\x20"),       # before the join
            (7.0, "S>C", "127.0.0.1", True, b"\x20"),       # somebody else
            (7.0, "C>S", "127.0.0.3", True, b"\x21"),
            (7.0, "S>C", "127.0.0.3", False, b"\x1c")]
    got = sent(wire, 4.0)
    check("only what the server reliably sent the third", got["kinds"] == {"0x22": 2})
    check("a refusal is kept whole, once", got["refused"] == ["22010061"])


def ending():
    check("flying ends a join", settled(["", "1", "state", "flying"]))
    check("so does being put out", settled(["", "1", "told", "Disconnected: Timed Out"]))
    for row in (["", "1", "state", "no game"], ["", "1", "told", "Connecting..."],
                ["", "1", "state", "joining"]):
        check(f"not {row[3]}", not settled(row))


changes()
ending()
comparing()
answering()
sending()
print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
