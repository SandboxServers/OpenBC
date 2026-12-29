#!/usr/bin/env python3
"""A player who is slow to say it is ready, on either server (JOIN-08).

    python tools/stock_ready.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --record DIR --out DIR [--port PORT]
    python tools/stock_ready.py --compare DIR_STOCK DIR_OURS

The clients are openbc-replay, which says what original clients said: the file check
answers and one new ship, taken from the recording in --record (a stock_leave run).
First is set up and holds back "ready". Second joins, says ready and gets a ship. Then
First says ready, and says it again. steps.json has what each was sent, stage by stage,
and what the server browser was told. Loopback only.
"""
import argparse
import contextlib
import json
import os
import re
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402
import stock_lab                                            # noqa: E402
from stock_roster import browser                            # noqa: E402
from stock_world import Table                               # noqa: E402

# When each thing is said, in seconds from the first client's arrival.
SECOND_JOINS, SECOND_READY, SECOND_SHIP = 10, 16, 18
FIRST_READY, FIRST_AGAIN, OVER = 30, 45, 60
STAGES = (("set up", 0), ("another comes", SECOND_JOINS), ("ready", FIRST_READY),
          ("ready again", FIRST_AGAIN))
READY = "2a20"
# Not compared: state updates, which go by the frame.
NOISE = (0x1C,)
# What must be there on both sides before two runs can be called the same: each was sent
# something when it should have been, and the server list answered all three times.
NEEDED = (("First", "set up"), ("First", "ready"), ("Second", "another comes"))
ASKED = 3


def updates(record, seconds):
    """The state updates Second's ship sent in its first seconds: (seconds after the ship,
    message)."""
    made, out = None, []
    for when, way, host, _, data in wire_view.messages(os.path.join(record, "wire.tsv")):
        if way != "C>S" or host != "127.0.0.2" or not data:
            continue
        if data[0] == 0x03 and made is None:
            made = when
        elif data[0] == 0x1C and made is not None and 0 < when - made <= seconds:
            out.append((when - made, data.hex()))
    if not out:
        raise ValueError(f"{record} has no state updates of the second's ship")
    return out


def said(record):
    """The messages of the recording: First's file check answers, Second's, and the
    ship Second made."""
    answers, ship = {"127.0.0.1": [], "127.0.0.2": []}, None
    for _, way, host, reliable, data in wire_view.messages(os.path.join(record, "wire.tsv")):
        if way != "C>S" or host not in answers or not reliable or not data:
            continue
        if data[0] == 0x21:
            answers[host].append(data.hex())
        elif data[0] == 0x03 and host == "127.0.0.2" and ship is None:
            ship = data.hex()
    if not all(answers.values()) or ship is None:
        raise ValueError(f"{record} has not all that is to be said")
    return answers["127.0.0.1"], answers["127.0.0.2"], ship


def script(first, second, ship, speaks=()):
    """openbc-replay's input. A client arrives when its first line is due."""
    lines = [(0.0, 0, m) for m in first]
    lines += [(SECOND_JOINS, 1, m) for m in second]
    lines += [(SECOND_READY, 1, READY), (SECOND_SHIP, 1, ship),
              (FIRST_READY, 0, READY), (FIRST_AGAIN, 0, READY), (OVER, 0, "00")]
    lines = [(when, who, "r", m) for when, who, m in lines]
    lines += [(SECOND_SHIP + after, 1, "u", m) for after, m in speaks]
    lines.sort(key=lambda line: line[0])
    return "".join(f"{when:.3f}\tC>S\t{who}\t{how}\t{m}\n" for when, who, how, m in lines)


def evened(data):
    """The message without what differs between any two runs of one server."""
    data = bytearray(data)
    if data[0] == 0x00:                     # settings: the game's clock
        data[1:5] = bytes(len(data[1:5]))
    elif data[0] == 0x35 and len(data) == 9:    # the game's end, on that clock
        data[5:] = bytes(4)
    elif data[0] == 0x17 and len(data) == 18:   # the event's destination, a number of
        data[13:17] = bytes(4)                  # the sender's that the receiver writes over
    elif data[0] == 0x03 and len(data) >= 40:   # a ship: the original's turn has a tail
        for at in (28, 32, 36):                 # of up to a ten-thousandth where it is nought
            if abs(struct.unpack_from("<f", data, at)[0]) < 1e-3:
                data[at:at + 4] = bytes(4)
    return data.hex()


def heard(out):
    """What each client was sent, by stage: each message in order, whether it came
    reliably ("r") or not ("-"), and its bytes."""
    clients = {"First": {}, "Second": {}, "delivery recorded": False}
    with open(out, encoding="ascii") as f:
        for line in f:
            when, way, who, kind, data = line.rstrip("\n").split("\t")
            data = bytes.fromhex(data)
            if way != "S>C" or not data or data[0] in NOISE:
                continue
            stage = [name for name, at in STAGES if float(when) >= at - 0.5][-1]
            client = clients["First" if who == "0" else "Second"]
            client.setdefault(stage, []).append(f"{kind} {evened(data)}")
            clients["delivery recorded"] |= kind == "r"
    return clients


def collisions_set(options, on):
    """The original host's options file with player collisions on or off."""
    changed, n = re.subn(rb"(?m)^Collisions\|\d+", b"Collisions|%d" % on, options)
    if not n:
        raise ValueError("the options file does not say whether there are collisions")
    return changed


@contextlib.contextmanager
def collisions_off(lab):
    """The original host of this lab copy with collisions off, and as before after."""
    path = os.path.join(lab, "dedi", "options.cfg")
    with open(path, "rb") as f:
        was = f.read()
    stock_lab.write_whole(path, collisions_set(was, False))
    before = int(re.search(rb"(?m)^Collisions\|(\d+)", was).group(1))
    try:
        yield
    finally:
        with open(path, "rb") as f:     # the game writes this file too
            now = f.read()
        stock_lab.write_whole(path, collisions_set(now, before))


def scene(table, a):
    found = table.found
    with open(table.path("said.tsv"), "w", encoding="ascii", newline="\n") as f:
        speaks = (updates(a.record, OVER - SECOND_SHIP)
                  if a.owner_speaks == "yes" else ())
        found["owner speaks"] = len(speaks)
        f.write(script(*said(a.record), speaks=speaks))
    replay = subprocess.Popen(
        [os.path.abspath(os.path.join(a.bin, "openbc-replay.exe")),
         "--join", f"127.0.0.1:{a.port}", "--in", table.path("said.tsv"),
         "--out", table.path("heard.tsv"), "--from", "127.0.0.2", "--ready", "file",
         "--seconds", str(OVER + 5)],
        env=dict(os.environ, __COMPAT_LAYER="RunAsInvoker"),
        stdout=open(table.path("replay.out"), "w"), stderr=subprocess.STDOUT)
    try:
        began = time.time()
        found["browser"] = []
        for at in (SECOND_JOINS - 2, FIRST_READY - 2, OVER - 2):
            table.watch(max(0, began + at - time.time()))
            answer = browser(a.port) or {}
            found["browser"].append(
                {"numplayers": answer.get("numplayers"),
                 "players": sorted(v for k, v in answer.items() if k.startswith("player_"))})
        replay.wait(timeout=60)
    finally:
        if replay.poll() is None:
            replay.kill()
            replay.wait()
    found["replay"] = replay.returncode
    found.update(heard(table.path("heard.tsv")))


def differences(stock, ours):
    lines = [f"{side}: {who} was sent nothing at \"{stage}\""
             for side, run in (("original", stock), ("ours", ours))
             for who, stage in NEEDED if not run.get(who, {}).get(stage)]
    for side, run in (("original", stock), ("ours", ours)):
        answers = run.get("browser") or []
        if len(answers) != ASKED or any(x.get("numplayers") is None for x in answers):
            lines.append(f"{side}: the server list did not answer {ASKED} times")
    lines += [f"{who}: the replay failed" for who, run in (("original", stock), ("ours", ours))
              if run.get("replay") != 0]
    # A replay from before it wrote this down says "-" for every message.
    lines += [f"{who}: how the messages came was not recorded"
              for who, run in (("original", stock), ("ours", ours))
              if not run.get("delivery recorded")]
    for who in ("First", "Second"):
        for stage, _ in STAGES:
            a, b = stock.get(who, {}).get(stage, []), ours.get(who, {}).get(stage, [])
            if a != b:
                lines.append(f"{who}, {stage}\n  original {a}\n  ours     {b}")
    if stock.get("browser") != ours.get("browser"):
        lines.append(f"browser\n  original {stock.get('browser')}\n  ours     {ours.get('browser')}")
    return lines


def read_run(folder):
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        run = json.load(f)
    # What was heard is read again, so a run made by an older tool compares alike.
    out = os.path.join(folder, "heard.tsv")
    return {**run, **heard(out)} if os.path.exists(out) else run


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--record")
    ap.add_argument("--collisions", choices=("on", "off"), default="on")
    ap.add_argument("--owner-speaks", choices=("yes", "no"), default="no",
                    help="the second's ship also sends its recorded state updates")
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("DIR_STOCK", "DIR_OURS"))
    a = ap.parse_args()
    if a.compare:
        lines = differences(*map(read_run, a.compare))
        print("\n".join(lines) if lines else "the same")
        return 1 if lines else 0
    if not all((a.lab, a.launcher, a.server, a.record, a.out)):
        ap.error("a run needs LAB, --launcher, --server, --record and --out")
    off = a.collisions == "off"
    host = collisions_off(a.lab) if off and a.server == "stock" else contextlib.nullcontext()
    table = Table(a, 3)
    table.words = ["--no-collision"] if off else []
    with host, table:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        table.found["collisions"] = a.collisions
        scene(table, a)


if __name__ == "__main__":
    sys.exit(main())
