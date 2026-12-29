#!/usr/bin/env python3
"""stock_ready.py: what is said and when, and what a comparison wants to be there."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_lab import set_options                           # noqa: E402
from stock_ready import (FIRST_AGAIN, FIRST_READY, differences, evened, heard,  # noqa: E402
                         script)

done = []


def check(what, ok):
    done.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what)


lines = [line.split("\t") for line in script(["21aa"], ["21bb"], "03cc").splitlines()]
readies = [(float(line[0]), line[2]) for line in lines if line[4] == "2a20"]
check("the first says ready late, and again",
      readies[-2:] == [(FIRST_READY, "0"), (FIRST_AGAIN, "0")] and readies[0][1] == "1")
check("in the order said", [float(x[0]) for x in lines] == sorted(float(x[0]) for x in lines))

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "heard.tsv")
    with open(path, "w", encoding="ascii") as f:
        for when, who, data in ((1.0, 0, "0001"), (12.0, 0, "17aabb"), (31.0, 0, "35"),
                                (31.0, 0, "1c00"), (46.0, 0, "36"), (20.0, 1, "03")):
            f.write(f"{when:.3f}\tS>C\t{who}\t{'-' if data[:2] == '1c' else 'r'}\t{data}\n")
    got = heard(path)
check("by client and stage, without the state updates",
      got["First"] == {"set up": ["r 0000"], "another comes": ["r 17aabb"],
                       "ready": ["r 35"], "ready again": ["r 36"]}
      and got["Second"] == {"another comes": ["r 03"]})

run = {"First": got["First"], "Second": got["Second"], "browser": [{"numplayers": "1"}] * 3,
       "replay": 0, "delivery recorded": True}
check("a run is like itself", not differences(run, run))
for key in ("First", "Second", "browser", "replay"):
    short = {k: v for k, v in run.items() if k != key}
    check(f"missing on both is not the same: {key}", differences(short, short))
less = {**run, "First": {**got["First"], "ready again": []}}
check("a message less is seen", differences(run, less))

for who, stage in (("First", "ready"), ("First", "set up"), ("Second", "another comes")):
    cut = {**run, who: {k: v for k, v in run[who].items() if k != stage}}
    check(f"nothing heard on both is not the same: {who}, {stage}", differences(cut, cut))
for answers in ([{"numplayers": None}] * 3, [{"numplayers": "1"}] * 2):
    mute = {**run, "browser": answers}
    check(f"a server list that did not answer is not the same: {len(answers)}",
          differences(mute, mute))


def said(message, kind="r"):
    return {**run, "First": {**got["First"], "ready": [f"{kind} {message}"]}}


score = "37" + "02" + "00" * 15
check("another player's score is not the same",
      differences(said(score), said("37" + "03" + "00" * 15)))
check("unreliably is not the same", differences(said(score), said(score, "-")))
check("nor is a run that did not record how",
      differences({**run, "delivery recorded": False}, run))


def alike(a, b):
    return evened(bytes.fromhex(a)) == evened(bytes.fromhex(b))


ship = "030103" + "00" * 21 + "0000803f{}" + "00" * 8
check("the clock is evened out, the settings after it are not",
      alike("00001e12ab6100", "0000a474416100") and
      not alike("00001e12ab6100", "00001e12ab4100"))
check("a turn's tail is evened out, a turn is not",
      alike(ship.format("b3a15030" + "00" * 8), ship.format("00" * 12)) and
      not alike(ship.format("0000003f" + "00" * 8), ship.format("00" * 12)))
check("who is deleted is not evened out, the destination is",
      alike("17" + "00" * 12 + "59030000" + "02", "17" + "00" * 12 + "ffffff3f" + "02") and
      not alike("17" + "00" * 16 + "02", "17" + "00" * 16 + "03"))

had = b"[General Options]\r\nStock Collisions|1\r\nCollisions|1\r\nCollision Alert|1\r\n"
with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "options.cfg")
    with open(path, "wb") as f:
        f.write(had)
    set_options(path, {b"Collisions|": b"0"})
    with open(path, "rb") as f:
        check("the host's collisions are switched, nothing else",
              f.read() == had.replace(b"\nCollisions|1", b"\nCollisions|0"))
with tempfile.TemporaryDirectory() as lab:
    path = os.path.join(lab, "options.cfg")

    def written(data=None):
        with open(path, "rb" if data is None else "wb") as f:
            return f.read() if data is None else f.write(data)

    for had in (b"0", b"1"):
        written(b"A|1\r\nCollisions|" + had + b"\r\n")
        were = set_options(path, {b"Collisions|": b"0"})
        check("the line is set", written() == b"A|1\r\nCollisions|0\r\n")
        written(b"A|2\r\nCollisions|0\r\n")             # the game writes its file too
        set_options(path, were)
        check(f"only that line goes back ({had.decode()})",
              written() == b"A|2\r\nCollisions|" + had + b"\r\n")
    written(b"nothing of it\r\n")
    try:
        set_options(path, {b"Collisions|": b"0"})
        refused = False
    except ValueError:
        refused = True
    check("a file without the line is refused", refused)
    check("and left whole", written() == b"nothing of it\r\n")

print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
