#!/usr/bin/env python3
"""Turn a stock client's decrypted packet trace into a ship track.

  trace_to_track.py packet_trace.log OUT.tsv

The track holds what that client was shown and what it reported, in the format
of openbc-server --track, so compare_tracks.py can read it whichever server the
client was playing on.
"""

import argparse
import datetime
import os
import re
import struct
import sys

COLUMNS = ("wall_ms source kind ship_id name class x y z speed hull shields "
           "subsystems detail").split()

# "<format><children>" per top-level system: Base, Powered, Reactor, Shield.
# From docs/wire-formats/per-ship-subsystem-wire-format, as in
# src/bot/world_view.h. A shield generator is written like a powered system and
# followed by six bytes, one per facing.
SHIPS = {
    1: ("Akira", "B0S0P0R0P2P8P2P6P0P2B0"),
    2: ("Ambassador", "B0S0P0R0P2P8P2P4P0B0P2"),
    3: ("Galaxy", "B0R0S0P0P6P8P3P2P4B0P0"),
    4: ("Nebula", "B0S0P0R0P2P8P2P6P0P2B0"),
    5: ("Sovereign", "B0S0P0R0P2P6P0P8P4P2B0"),
    6: ("Bird of Prey", "B0S0R0P2P1P1P2P0P0P0"),
    7: ("Vor'cha", "B0S0R0P1P2P3P2P2P0P0P0P2"),
    8: ("Warbird", "B0S0R0P1P4P2P2P2P0P0P0B0P2"),
    9: ("Marauder", "B0S0R0P1P2P2P2P0P0P2"),
    10: ("Galor", "B0S0R0P4P1P2P1P0P0"),
    11: ("Keldon", "B0S0R0P4P2P4P1P0P0P2"),
    12: ("Cardassian Hybrid", "B0R0P3P0S0P0P2P3P7P1P2"),
    13: ("Kessok Heavy", "B0R0P2P2P8P2P0S0P0P0"),
    14: ("Kessok Light", "B0R0P1P0S0P0P2P2P8P0"),
    15: ("Shuttle", "B0P2R0P0S0P1P0P2P1"),
    16: ("Cardassian Freighter", "B0P2P1P0P1P0S0R0"),
}

COLLISION_EVENT = 0x00800050
EXPLODING_EVENT = 0x0080004E


class Desync(Exception):
    pass


class Reader:
    def __init__(self, data):
        self.data, self.pos = data, 0
        self.bits = self.bit_next = self.bit_total = 0

    def left(self):
        return len(self.data) - self.pos

    def take(self, fmt):
        size = struct.calcsize(fmt)
        if self.left() < size:
            raise Desync("message ends early")
        value = struct.unpack_from("<" + fmt, self.data, self.pos)[0]
        self.pos += size
        return value

    def bit(self):
        if self.bit_next == self.bit_total:
            self.bits = self.take("B")
            self.bit_total, self.bit_next = self.bits >> 5, 0
            if not 1 <= self.bit_total <= 5:
                raise Desync("bad packed bits")
        self.bit_next += 1
        return (self.bits >> (self.bit_next - 1)) & 1

    def cf16(self):
        raw = self.take("H")
        low, high = 0.0, 0.001
        for _ in range((raw >> 12) & 7):
            low, high = high, high * 10
        value = low + (high - low) * (raw & 0xFFF) / 4095
        return -value if raw & 0x8000 else value

    def direction(self):
        return [self.take("b") / 127 for _ in range(3)]


def packets(path):
    """Yield (time of day, bytes) for every decrypted game packet."""
    header = re.compile(r"\[(\d\d):(\d\d):(\d\d)\.(\d{3})\] #\d+ ")
    dump = re.compile(r"\s+[0-9A-F]{4}: ((?:[0-9A-F]{2} ){1,16})")
    when, data, reading = None, bytearray(), False
    with open(path, encoding="latin-1") as f:
        for line in f:
            m = header.match(line)
            if m:
                if data:
                    yield when, bytes(data)
                h, mi, s, ms = map(int, m.groups())
                when = ((h * 60 + mi) * 60 + s) * 1000 + ms
                data, reading = bytearray(), False
            elif line.strip() == "Decrypted:":
                reading = True
            elif reading:
                m = dump.match(line)
                if m:
                    data += bytes.fromhex(m.group(1))
                else:
                    reading = False
    if data:
        yield when, bytes(data)


def messages(packet):
    """Yield (sequence or None, payload) for each whole game message."""
    pos = 2
    for _ in range(packet[1]):
        if pos >= len(packet):
            return
        kind = packet[pos]
        if pos + (4 if kind == 0x01 else 3 if kind == 0x32 else 2) > len(packet):
            raise Desync("packet ends early")
        if kind == 0x01:
            pos += 5 if packet[pos + 3] & 1 else 4
            continue
        if kind != 0x32:
            pos += max(packet[pos + 1], 2)
            continue
        word = struct.unpack_from("<H", packet, pos + 1)[0]
        size, reliable, fragment = word & 0x1FFF, word & 0x8000, word & 0x2000
        if size < 3:
            return
        body = packet[pos + (5 if reliable else 3):pos + size]
        if not fragment and body:
            yield (packet[pos + 3:pos + 5] if reliable else None), body
        pos += size


class World:
    def __init__(self, out, midnight_ms):
        self.out, self.midnight, self.ships = out, midnight_ms, {}
        self.unread = self.updates = 0
        self.seen = {}

    def row(self, t, kind, ship_id, detail="-"):
        s = self.ships.get(ship_id)
        if s is None:
            return
        parts = "|".join(",".join("-" if v is None else f"{v:.1f}" for v in e)
                         for e in s["parts"])
        hull = s["parts"][0][0]
        cells = [str(self.midnight + t), "client", kind,
                 f"0x{ship_id & 0xFFFFFFFF:08X}", s["name"], s["class"],
                 *(f"{v:.2f}" for v in s["pos"]), f"{s['speed']:.2f}",
                 "-" if hull is None else f"{hull:.1f}",
                 "-" if s["shields"] is None
                 else ",".join(f"{v:.1f}" for v in s["shields"]), parts, detail]
        self.out.write("\t".join(cells) + "\n")

    def spawn(self, t, r, has_team):
        r.take("B")
        if has_team:
            r.take("B")
        if r.take("I") != 0x8008:
            return                      # a torpedo or a map object
        ship_id, species = r.take("I"), r.take("B")
        pos = [r.take("f") for _ in range(3)]
        for _ in range(4):              # facing
            r.take("f")
        r.pos += 3                      # the velocity's direction, then its length
        speed = r.take("f")
        size = r.take("B")
        name = r.data[r.pos:r.pos + size].decode("latin-1")
        if species not in SHIPS:
            return
        layout = SHIPS[species][1]
        self.ships[ship_id] = {
            "name": name, "class": SHIPS[species][0], "layout": layout,
            "pos": pos, "base": pos, "speed": speed, "shields": None,
            "parts": [[None] * (1 + int(layout[i + 1]))
                      for i in range(0, len(layout), 2)]}
        self.row(t, "spawn", ship_id)

    def update(self, t, r):
        ship_id = r.take("I")
        r.take("f")
        flags = r.take("B")
        s = self.ships.get(ship_id)
        if s is None:
            return
        self.updates += 1
        if flags & 0x01:
            s["pos"] = s["base"] = [r.take("f") for _ in range(3)]
            if r.bit():
                r.take("H")
        if flags & 0x02:
            way, far = r.direction(), r.cf16()
            s["pos"] = [b + d * far for b, d in zip(s["base"], way)]
        if flags & 0x04:
            r.direction()
        if flags & 0x08:
            r.direction()
        if flags & 0x10:
            s["speed"] = r.cf16()
        if flags & 0x40:    # cloaked or not: written before the health, which runs to the end
            r.bit()
        if flags & 0x20:
            self.health(s, r)
        self.row(t, "ship", ship_id)

    @staticmethod
    def health(s, r):
        layout, parts = s["layout"], [list(e) for e in s["parts"]]
        shields = s["shields"]
        entry = r.take("B")
        if entry >= len(parts):
            raise Desync("no such system")
        while r.left():
            for c in range(len(parts[entry])):
                parts[entry][c] = r.take("B") * 100 / 255
            if layout[2 * entry] == "R":
                r.take("H")
            elif layout[2 * entry] in "PS" and r.bit():
                r.take("B")
            if layout[2 * entry] == "S":
                shields = [r.take("B") * 100 / 255 for _ in range(6)]
            entry = (entry + 1) % len(parts)
        if r.bit_next != r.bit_total:
            raise Desync("unused bits")
        s["parts"], s["shields"] = parts, shields

    def event(self, t, r):
        r.take("I")
        if r.take("I") != EXPLODING_EVENT:
            return
        r.take("i")
        self.row(t, "death", r.take("I"), f"killer 0x{r.take('I'):08X}")

    def collision(self, t, r):
        r.take("I")
        if r.take("I") != COLLISION_EVENT:
            return
        other, ship_id, count = r.take("I"), r.take("I"), r.take("B")
        points = [",".join(str(r.take("b")) for _ in range(3)) + f"/{r.take('B')}"
                  for _ in range(count)]
        self.row(t, "hit", ship_id,
                 f"reported; force {r.take('f'):.2f}; other 0x{other:08X}; "
                 f"{count} contacts {' '.join(points)}")

    def message(self, t, sender, seq, body):
        if seq is not None:             # the same message sent again
            if t - self.seen.get((sender, seq, body), -10**9) < 10000:
                return
            self.seen[(sender, seq, body)] = t
        r = Reader(body[1:])
        try:
            if body[0] in (0x02, 0x03):
                self.spawn(t, r, body[0] == 0x03)
            elif body[0] == 0x06:
                self.event(t, r)
            elif body[0] == 0x15:
                self.collision(t, r)
            elif body[0] == 0x1C:
                self.update(t, r)
        except Desync:
            self.unread += 1


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("trace")
    parser.add_argument("out")
    args = parser.parse_args()
    if os.path.exists(args.out) and os.path.samefile(args.trace, args.out):
        sys.exit("the track would overwrite the trace")

    with open(args.trace, encoding="latin-1") as f:
        m = re.search(r"Session started: (\d+-\d+-\d+)", f.read(2000))
    if not m:
        sys.exit(f"{args.trace}: no 'Session started' line")
    day = datetime.datetime.strptime(m.group(1), "%Y-%m-%d")
    with open(args.out, "w", encoding="utf-8", newline="\n") as out:
        out.write("\t".join(COLUMNS) + "\n")
        world = World(out, int(day.timestamp() * 1000))
        last, offset = 0, 0
        for t, packet in packets(args.trace):
            if len(packet) < 3 or packet[0] == ord("\\"):
                continue
            if t < last - 43200000:     # past midnight
                offset += 86400000
            last = t
            try:
                for seq, body in messages(packet):
                    world.message(t + offset, packet[0], seq, body)
            except Desync:
                world.unread += 1
    print(f"{args.out}: {len(world.ships)} ships, {world.updates} updates, "
          f"{world.unread} messages not understood")


if __name__ == "__main__":
    main()
