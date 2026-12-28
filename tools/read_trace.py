#!/usr/bin/env python3
"""Read a packet_trace.log of a stock server into its messages.

Messages come out once each and in the order the receiver handled them: repeats are
dropped, numbered messages put in order and split ones joined.

  read_trace.py TRACE --out MESSAGES.tsv     time, C>S or S>C, peer, r(eliable)/u, hex
"""
import argparse
import collections
import re

HEAD = re.compile(r"^\[(\d+):(\d+):(\d+\.\d+)\] #\d+ (C->S|S->C) Peer#(\d+)\S* len=(\d+)")
DUMP = re.compile(r"^\s+[0-9A-F]{4}: ((?:[0-9A-F]{2} )+)")


def packets(path):
    """(seconds, direction, peer, bytes) for each packet."""
    head, data = None, bytearray()
    with open(path, encoding="latin1") as f:
        for line in f:
            m = HEAD.match(line)
            if m:
                if head:
                    yield (*head, bytes(data))
                h, mi, s, way, peer, _ = m.groups()
                head = (int(h) * 3600 + int(mi) * 60 + float(s), way.replace("-", ""), int(peer))
                data = bytearray()
                continue
            m = DUMP.match(line)
            if m and head:
                data += bytes.fromhex(m[1])
    if head:
        yield (*head, bytes(data))


def parts(data):
    """(type, number, part, parts in all, body) for each message in a packet."""
    pos = 2
    for _ in range(data[1]):
        kind = data[pos]
        if kind == 1:
            pos += 5 if data[pos + 3] & 1 else 4
            continue
        if kind == 2:                         # "nothing": this one byte, no length
            yield kind, None, None, 1, b""
            pos += 1
            continue
        if kind != 0x32:
            size = data[pos + 1]
            yield kind, None, None, 1, data[pos + 2:pos + size]
            pos += size
            continue
        flags = int.from_bytes(data[pos + 1:pos + 3], "little")
        size, at = flags & 0x1FFF, pos + 3
        number, part, total = None, None, 1
        if flags & 0x8000:
            number, at = int.from_bytes(data[at:at + 2], "little"), at + 2
        if flags & 0x2000:
            part = data[at]
            at += 1
            total = 0
            if part == 0:                     # only the first says how many
                total, at = data[at], at + 1
        yield kind, number, part, total, data[at:pos + size]
        pos += size


class Stream:
    """The numbered messages of one direction, in order."""
    def __init__(self):
        self.next, self.held, self.repeats = None, {}, 0

    def put(self, number, part, total, body):
        if self.next is None:
            self.next = number
        if (number - self.next) & 0x8000:
            self.repeats += 1
            return
        got = self.held.setdefault(number, {})
        if (part or 0) in got:
            self.repeats += 1
        got[part or 0] = (total, body)
        while self.next in self.held:
            got = self.held[self.next]
            if 0 not in got or len(got) < got[0][0]:
                return
            yield b"".join(got[i][1] for i in sorted(got))
            del self.held[self.next]
            self.next = (self.next + 1) & 0xFFFF


def messages(path, stats=None):
    """(seconds, direction, peer, reliable, payload) for each game message."""
    streams = collections.defaultdict(Stream)
    for when, way, peer, data in packets(path):
        if len(data) < 2 or data[0] == 0x5C:
            continue
        try:
            for kind, number, part, total, body in parts(data):
                if kind != 0x32:
                    continue
                if number is None:
                    yield when, way, peer, False, body
                    continue
                for whole in streams[way, peer].put(number, part, total, body):
                    yield when, way, peer, True, whole
        except IndexError:
            if stats is not None:
                stats["bad packets"] += 1
    if stats is not None:
        for (way, peer), s in streams.items():
            stats[f"{way} {peer} repeats"] = s.repeats
            stats[f"{way} {peer} left over"] = len(s.held)
            stats[f"{way} {peer} next"] = s.next


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("trace")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    stats, count = collections.Counter(), collections.Counter()
    with open(args.out, "w", encoding="ascii", newline="\n") as f:
        for when, way, peer, reliable, body in messages(args.trace, stats):
            count[way, body[0] if body else -1] += 1
            f.write(f"{when:.3f}\t{way}\t{peer}\t{'r' if reliable else 'u'}\t{body.hex()}\n")
    for (way, code), n in sorted(count.items()):
        print(f"{way} {code:02X} {n}")
    for k, v in stats.items():
        print(k, v)


if __name__ == "__main__":
    main()
