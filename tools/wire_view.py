#!/usr/bin/env python3
"""What a server told each player, from the packets of a run made with --tap.

    python tools/wire_view.py RUN            a table for each step of the run
    python tools/wire_view.py RUN --messages OUT.tsv
                                             every message: seconds, S>C or C>S,
                                             player (a number), r(eliable)/u, hex

A player is shown by the last number of the address, 1 for Alpha, 2 for Beta and 3 on
for bots. For every step it gives, over the seconds the step was watched, how many state
updates a second each player got about each ship, and how many of every other kind of
message, by its first byte in hex. Updates are counted over the watching; other messages
over the whole step, with the doing of it, or what comes with a join would be missed.
"""
import argparse
import collections
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_trace                                           # noqa: E402

KEY = b"AlbyRules!"
FIRST_SHIP, SHIPS_APART = 0x3FFFFFFF, 0x40000


def decrypt(data, sealing=False):
    """The packet with the game's stream cipher taken off, or put on when sealing; the
    first byte has none."""
    def signed(x):
        return x - 0x100000000 if x & 0x80000000 else x
    out, key = bytearray(data[:1]), list(KEY)
    words, total, state_a, accumulator, turn = [0] * 5, 0, 0, 0, 0
    for byte in data[1:]:
        for i in range(5):
            words[i] = (key[2 * i] * 256 + key[2 * i + 1]) ^ (words[i - 1] if i else 0)
            cross1 = (total + i) * 0x4E35
            cross2 = words[i] * 0x15A
            total = signed((state_a + cross1 + cross2) & 0xFFFFFFFF)
            state_a = signed(cross2 & 0xFFFFFFFF)
            words[i] = signed((words[i] * 0x4E35 + 1) & 0xFFFFFFFF)
            mixed = (total ^ words[i]) & 0xFFFFFFFF
            accumulator = mixed if i == 0 else accumulator ^ mixed
        plain = (byte ^ accumulator ^ (accumulator >> 8)) & 0xFF
        out.append(plain)
        key = [k ^ (byte if sealing else plain) for k in key]
    return bytes(out)


def decoded(lines):
    """(seconds, direction, player, reliable, payload), once each and in order."""
    streams = collections.defaultdict(read_trace.Stream)
    for line in lines:
        when, way, player, data = line.rstrip("\n").split("\t")
        data = bytes.fromhex(data)
        if len(data) < 2 or data[0] == 0x5C:        # a question from the server list
            continue
        data = decrypt(data)
        player_host = player.rsplit(":", 1)[0]
        try:
            for kind, number, part, total, body in read_trace.parts(data):
                if kind == 3 and way == "C>S":      # somebody new at this address
                    for w in ("S>C", "C>S"):
                        streams.pop((w, player), None)
                if kind != 0x32:
                    continue
                if number is None:
                    yield float(when), way, player_host, False, body
                    continue
                for whole in streams[way, player].put(number, part, total, body):
                    yield float(when), way, player_host, True, whole
        except IndexError:
            print("bad packet at", when, file=sys.stderr)


def messages(path):
    """decoded() of a tap's file."""
    with open(path, encoding="ascii") as f:
        yield from decoded(f)


def write_messages(wire, out):
    """Every message, in the form openbc-replay and compare_battles.py read: each player
    is a number there, 0 for the lowest address (Alpha), 1 for the next and so on."""
    every = list(messages(wire))
    addresses = sorted({player for _, _, player, _, _ in every},
                       key=lambda a: tuple(int(part) for part in a.split(".")))
    number = {address: n for n, address in enumerate(addresses)}
    with open(out, "w", encoding="ascii", newline="\n") as f:
        for when, way, player, reliable, body in every:
            f.write(f"{when:.3f}\t{way}\t{number[player]}\t{'r' if reliable else 'u'}\t"
                    f"{body.hex()}\n")
    for address, n in number.items():
        print(f"player {n}: {address}", file=sys.stderr)


def ship_of(body):
    """The number of the ship a state update is about."""
    return struct.unpack_from("<i", body, 1)[0]


def views(run):
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    all_messages = list(messages(os.path.join(run, "wire.tsv")))
    for step in steps:
        # A number is used again when its player has gone, so only this step's screens
        # say whose it is. Bots have no screen: they stay "ship N".
        names = {int(ship["id"]): name for side in ("alpha", "beta")
                 for name, ship in (step.get(side) or {}).get("ships", {}).items()
                 if ship["id"] and step.get(name.lower())}
        began, ended = step["watched"], step["ended"]
        seconds = ended - began
        updates, other = collections.Counter(), collections.Counter()
        for when, way, player, _, body in all_messages:
            if not step["began"] <= when < ended or not body:
                continue
            viewer = player.rsplit(".", 1)[1]
            if body[0] == 0x1C and len(body) >= 5:
                if way == "S>C" and when >= began:
                    ship = ship_of(body)
                    updates[viewer, names.get(ship, "ship %d" % (
                        (ship - FIRST_SHIP) // SHIPS_APART))] += 1
            else:
                other[viewer, way, "%02X" % body[0]] += 1
        yield step["what"], seconds, updates, other


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run")
    ap.add_argument("--messages", metavar="OUT")
    a = ap.parse_args()
    if a.messages:
        write_messages(os.path.join(a.run, "wire.tsv"), a.messages)
        return 0
    for what, seconds, updates, other in views(a.run):
        print(f"== {what} ({seconds:.1f} s)")
        for viewer in sorted({v for v, _ in updates} | {v for v, _, _ in other}):
            told = "  ".join(f"{ship} {n / seconds:.1f}/s" for (v, ship), n in
                             sorted(updates.items()) if v == viewer)
            rest = " ".join(f"{way[0]}>{code}x{n}" for (v, way, code), n in
                            sorted(other.items()) if v == viewer)
            print(f"   {viewer}: {told or '-'}   | {rest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
