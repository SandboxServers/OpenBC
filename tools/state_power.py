#!/usr/bin/env python3
"""The power settings in the state updates of two recordings, the original's against ours.

    python tools/state_power.py RUN              what each viewer was told, step by step
    python tools/state_power.py STOCK OURS       the two beside each other

RUN is the folder of a run made with --tap (wire.tsv, steps.json). For every step it
gives, for each viewer and each ship and powered system, the values that were told (in
order, repeats folded; a negative one with its sign), how many updates told them and how
many a second; and for each ship's owner, the settings its game sent ([0x80] pairs). The
health window goes round the systems, so "how often" is per system, not per update.
"""
import argparse
import collections
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "vanilla-1.1",
                    "ships")


def ship_lists(data=DATA):
    """species -> the ship's systems in wire order: (name, kind, children)."""
    lists = {}
    for folder in os.listdir(data):
        with open(os.path.join(data, folder, "ship.json"), encoding="utf-8") as f:
            species = json.load(f)["species_id"]
        with open(os.path.join(data, folder, "serialization.json"), encoding="utf-8") as f:
            lists[species] = [
                (e["name"],
                 "shield" if e["name"] == "Shield Generator" else e["format"],
                 len(e.get("children", ()))) for e in json.load(f)]
    return lists


class Reader:
    """The game's stream: whole bytes, and bits that share a byte of up to five."""

    def __init__(self, data):
        self.data, self.at, self.left, self.bits, self.total = data, 0, 0, 0, 0

    def take(self, n):
        if self.at + n > len(self.data):
            raise IndexError("past the end")
        self.at += n
        return self.data[self.at - n:self.at]

    def byte(self):
        return self.take(1)[0]

    def bit(self):
        if not self.left:
            self.bits = self.byte()
            self.total = self.left = self.bits >> 5
        value = self.bits >> (self.total - self.left) & 1
        self.left -= 1
        return value


def health(body, systems):
    """(flags, [(entry, power or None)]) of a state update, told by the server."""
    r = Reader(body)
    r.take(9)                                   # opcode, ship, game time
    flags = r.byte()
    if flags & 0x01:
        r.take(12)
        if r.bit():
            r.take(2)
    for flag, size in ((0x02, 5), (0x04, 3), (0x08, 3), (0x10, 2)):
        if flags & flag:
            r.take(size)
    if flags & 0x40:
        r.bit()
    told = []
    if flags & 0x20:
        entry = r.byte()
        while r.at < len(body):
            name, kind, children = systems[entry % len(systems)]
            r.take(1 + children)
            if kind in ("powered", "shield"):
                power = struct.unpack("b", r.take(1))[0] if r.bit() else None
                told.append((entry % len(systems), power))
                if kind == "shield":
                    r.take(6)
            elif kind == "power":
                r.take(2)
            entry += 1
    return flags, told


def asked(body, systems):
    """The settings a player's own game sends: [(entry, setting)]."""
    r = Reader(body)
    r.take(9)
    flags = r.byte()
    if not flags & 0x80:
        return []
    if flags & 0x01:
        r.take(12)
        if r.bit():
            r.take(2)
    for flag, size in ((0x02, 5), (0x04, 3), (0x08, 3), (0x10, 2)):
        if flags & flag:
            r.take(size)
    if flags & 0x40:
        r.bit()
    pairs = []
    while r.at + 2 <= len(body):
        entry, setting = r.take(2)
        pairs.append((entry, setting))
    return pairs


def creation(body):
    """(ship, species, player's name) of a message that makes a ship, or None."""
    at = 2 if body[0] == 0x02 else 3
    if len(body) < at + 9 + 35 + 1 or struct.unpack_from("<i", body, at)[0] != 0x8008:
        return None
    ship, species = struct.unpack_from("<iB", body, at + 4)
    name_at = at + 9 + 35
    name = body[name_at + 1:name_at + 1 + body[name_at]].decode("latin-1")
    return ship, species, name


Told = collections.namedtuple("Told", "values count seconds")


def fold(values):
    out = []
    for v in values:
        if not out or out[-1] != v:
            out.append(v)
    return tuple(out)


def read(run, lists):
    """[(step, {(what, viewer, ship, system): Told})] of one run."""
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    messages = list(wire_view.messages(os.path.join(run, "wire.tsv")))
    ships, rows, lost = {}, [], 0
    for when, way, player, _, body in messages:
        if body and body[0] in (0x02, 0x03):
            made = creation(body)
            if made and made[1] in lists:
                ships[made[0]] = made[1], made[2]
        if len(body) < 10 or body[0] != 0x1C:
            continue
        ship = struct.unpack_from("<i", body, 1)[0]
        if ship not in ships:
            continue
        species, owner = ships[ship]
        systems = lists[species]
        try:
            if way == "S>C":
                for entry, power in health(body, systems)[1]:
                    if power is not None:
                        rows.append((when, "told", player.rsplit(".", 1)[1], owner,
                                     systems[entry][0], power))
            else:
                for entry, setting in asked(body, systems):
                    rows.append((when, "asked", player.rsplit(".", 1)[1], owner,
                                 systems[entry % len(systems)][0], setting))
        except IndexError:
            lost += 1
    if lost:
        print(f"{run}: {lost} updates did not read", file=sys.stderr)
    out = []
    for step in steps:
        seen = collections.defaultdict(list)
        for when, what, viewer, owner, system, value in rows:
            if step["began"] <= when < step["ended"]:
                seen[what, viewer, owner, system].append(value)
        seconds = max(step["ended"] - step["began"], 0.001)
        out.append((step["what"], {k: Told(fold(v), len(v), seconds)
                                   for k, v in seen.items()}))
    return out


def said(told):
    if not told:
        return "-"
    values = " ".join(str(v) for v in told.values[:8]) + (" ..." if len(told.values) > 8 else "")
    return f"{values} ({told.count}x, {told.count / told.seconds:.2f}/s)"


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", nargs="+")
    ap.add_argument("--data", default=DATA)
    a = ap.parse_args()
    if len(a.run) > 2:
        ap.error("one run, or the original's and ours")
    lists = ship_lists(a.data)
    runs = [read(run, lists) for run in a.run]
    if len(runs) == 2 and [s for s, _ in runs[0]] != [s for s, _ in runs[1]]:
        print("The two runs have not the same steps: compared by their number.",
              file=sys.stderr)
    for number, steps in enumerate(zip(*runs)):
        print(f"\n== {number + 1}. {steps[0][0]}")
        for key in sorted(set().union(*(s for _, s in steps))):
            what, viewer, owner, system = key
            cells = [s.get(key) for _, s in steps]
            differ = len(cells) == 2 and (not all(cells) or cells[0].values != cells[1].values)
            print(f"{'!' if differ else ' '} {what:5} viewer {viewer}  {owner}'s {system}: "
                  + "  |  ".join(said(c) for c in cells))


if __name__ == "__main__":
    main()
