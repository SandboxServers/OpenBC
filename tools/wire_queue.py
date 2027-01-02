#!/usr/bin/env python3
"""How many reliable messages to a player waited for its acknowledgement at once, from the
packets of a run made with --tap, and how often one was sent again (NET-05).

    python tools/wire_queue.py RUN      both players, around the step "stall"

A message waits from its first sending to the first acknowledgement of its number and part.
Left out by name, as decided differences: 0x14 (DIFF-13) and the "mission started" event
(DIFF-17)."""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402

LEFT_OUT = (b"\x14",)
MISSION_STARTED = bytes.fromhex("15008000")


def entries(data):
    """("ack", number, part) and ("msg", number, part, body) of a decrypted packet."""
    pos = 2
    for _ in range(data[1]):
        kind = data[pos]
        if kind == 1:
            flags = data[pos + 3]
            if not flags & 2:
                yield "ack", data[pos + 1] | data[pos + 2] << 8, data[pos + 4] if flags & 1 else 0
            pos += 5 if flags & 1 else 4
        elif kind == 2:
            pos += 1
        elif kind != 0x32:
            pos += data[pos + 1]
        else:
            flags = int.from_bytes(data[pos + 1:pos + 3], "little")
            size, at = flags & 0x1FFF, pos + 3
            number, part = None, 0
            if flags & 0x8000:
                number, at = int.from_bytes(data[at:at + 2], "little"), at + 2
            if flags & 0x2000:
                part = data[at]
                at += 2 if part == 0 else 1
            if number is not None:
                yield "msg", number, part, data[at:pos + size]
            pos += size


def queue(run, address, start, end):
    """(peak waiting, messages sent again, never acknowledged, most object creations
    waiting at once) of what was first sent to the address between start and end."""
    waiting, done, again, peak, creates = {}, set(), 0, 0, 0
    with open(os.path.join(run, "wire.tsv"), encoding="ascii") as f:
        for line in f:
            when, way, player, data = line.rstrip("\n").split("\t")
            when, data = float(when), bytes.fromhex(data)
            if player.rsplit(":", 1)[0] != address or len(data) < 2 or data[0] == 0x5C:
                continue
            for entry in entries(wire_view.decrypt(data)):
                if entry[0] == "ack" and way == "C>S":
                    if waiting.pop(entry[1:3], None) is not None:
                        done.add(entry[1:3])
                elif entry[0] == "msg" and way == "S>C":
                    key, body = entry[1:3], entry[3]
                    if not start <= when <= end:
                        continue
                    if key in waiting or key in done:
                        again += 1
                    elif not (entry[2] == 0 and (body[:1] in LEFT_OUT or (
                            body[:1] == b"\x06" and body[5:9] == MISSION_STARTED))):
                        waiting[key] = body[:1] if entry[2] == 0 else b""
                        peak = max(peak, len(waiting))
                        creates = max(creates, sum(1 for k in waiting.values() if k == b"\x03"))
    return peak, again, len(waiting), creates


def main():
    run = sys.argv[1]
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        stall = next(s for s in json.load(f) if s["what"].startswith("stall"))
    woke = stall["woke"]
    for name, address in (("Alpha", "127.0.0.1"), ("Beta", "127.0.0.2")):
        print(name, "peak %d again %d unacknowledged %d creations %d"
              % queue(run, address, woke - 20, woke + 10))


if __name__ == "__main__":
    main()
