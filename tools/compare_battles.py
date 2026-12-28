#!/usr/bin/env python3
"""Compare what two servers told the clients of one recorded game.

  read_trace.py packet_trace.log --out messages.tsv
  openbc-replay --join HOST:PORT --in messages.tsv --out ours.tsv
  compare_battles.py messages.tsv ours.tsv [--until SECONDS] [--ship 0x4003FFFF]

Both servers got the same messages from the same clients at the same times, so what
they say of each ship's health, deaths and scores should be the same.
"""
import argparse
import collections
import io
import struct
import sys

from trace_to_track import EXPLODING_EVENT, Desync, Reader, World

NAMES = {0x00: "settings", 0x01: "start", 0x02: "object", 0x03: "ship", 0x06: "event",
         0x07: "start firing", 0x08: "stop firing", 0x0A: "system on/off",
         0x0B: "repair order", 0x0E: "cloak", 0x0F: "decloak", 0x11: "repair first",
         0x12: "phaser level", 0x13: "self-destruct", 0x14: "remove object",
         0x17: "player added/removed", 0x19: "torpedo", 0x1A: "beam",
         0x1B: "torpedo type", 0x1C: "movement/health", 0x1D: "ship is here",
         0x20: "file check", 0x28: "file check done", 0x29: "explosion",
         0x2C: "chat", 0x2D: "team chat", 0x35: "mission", 0x36: "score change",
         0x37: "score"}


def load(path):
    with open(path, encoding="ascii") as f:
        for line in f:
            if not line.endswith("\n"):
                return                        # still being written
            when, way, who, _, text = line.rstrip("\n").split("\t")
            yield float(when), way, int(who), bytes.fromhex(text)


def view(server, clients, until):
    """Follow what one server said. clients: the messages the clients sent."""
    world = World(io.StringIO(), 0)
    count, deaths, scores = collections.Counter(), [], []
    health = collections.defaultdict(list)
    rows = sorted(server + clients, key=lambda r: (r[0], r[1] == "S>C"))
    first = clients[0][0]
    for when, way, who, body in rows:
        t = when - first
        if t > until:
            break
        r = Reader(body[1:])
        try:
            if way == "C>S":
                if body[0] == 0x03:
                    world.spawn(0, r, True)
                continue
            events = struct.unpack_from("<II", body, 1) if body[0] == 6 else None
            count[who, body[0], events[1] if events else 0] += 1
            if body[0] == 0x06 and events[1] == EXPLODING_EVENT and who == 0:
                ship, killer = struct.unpack_from("<II", body, 13)
                deaths.append((t, ship, killer))
            elif body[0] == 0x36 and who == 0:
                scores.append((t, body[1:].hex()))
            elif body[0] == 0x1C and body[9] & 0x20:
                world.update(0, r)
                ship = struct.unpack_from("<I", body, 1)[0]
                s = world.ships.get(ship)
                if s:
                    health[ship].append((t, [v for e in s["parts"] for v in e],
                                         s["shields"]))
        except (Desync, struct.error, IndexError):
            world.unread += 1
    return world, count, deaths, scores, health


def at(series, t):
    found = None
    for row in series:
        if row[0] > t:
            break
        found = row
    return found


# A value differs when no report within WINDOW seconds comes within SLACK points of it,
# and it counts once that has lasted LASTING seconds: reports arrive at other moments.
WINDOW, SLACK, LASTING = 1.5, 5.0, 3.0


def differences(one, two):
    """The start of every lasting difference, in order of time:
    (seconds, ship, what, original, ours, when it was sure to be one)."""
    found = []
    for ship, series in one[4].items():
        mine = two[4].get(ship)
        name = one[0].ships[ship]["name"]
        if not mine:
            found.append((series[0][0], ship, f"{name}: health", "reported", "never",
                          series[0][0]))
            continue
        flat = lambda row: list(row[1]) + list(row[2] or [None] * 6)
        ours = [(row[0], flat(row)) for row in mine]
        since, reported, low = {}, set(), 0
        for row in series:
            t, values = row[0], flat(row)
            while low < len(ours) and ours[low][0] < t - WINDOW:
                low += 1
            near = []
            for n in range(low, len(ours)):
                if ours[n][0] > t + WINDOW:
                    break
                near.append(ours[n][1])
            for i, value in enumerate(values):
                known = [v[i] for v in near if v[i] is not None]
                if value is None or not known:
                    continue
                if min(known) - SLACK <= value <= max(known) + SLACK:
                    since.pop(i, None)
                    reported.discard(i)
                    continue
                start = since.setdefault(i, (t, value, known[-1]))
                if t - start[0] >= LASTING and i not in reported:
                    reported.add(i)
                    parts = len(row[1])
                    what = ("hull" if i == 0 else f"system {i}" if i < parts
                            else f"shield {i - parts}")
                    found.append((start[0], ship, f"{name}: {what}",
                                  f"{start[1]:.0f}%", f"{start[2]:.0f}%", t))
    left = list(two[2])
    for t, ship, killer in one[2]:
        same = [d for d in left if d[1] == ship]
        if same:
            left.remove(same[0])
        if not same or abs(same[0][0] - t) > LASTING or same[0][2] != killer:
            found.append((min(t, same[0][0]) if same else t, ship, "death",
                          f"{t:.1f} s by {killer}",
                          f"{same[0][0]:.1f} s by {same[0][2]}" if same else "alive",
                          max(t, same[0][0]) if same else t))
    found += [(t, ship, "death", "alive", f"{t:.1f} s by {k}", t) for t, ship, k in left]
    return sorted(found)


def show_first(one, two, clients, count):
    found = differences(one, two)
    print(f"\nlasting differences: {len(found)}; the first {min(count, len(found))}, "
          "original | ours")
    for t, ship, what, a, b, _ in found[:count]:
        print(f"  {t:7.1f} s  0x{ship:08X} {what}: {a} | {b}")
    if found:
        print("  what the players did in the 5 s before the first:")
        begin, line, times = clients[0][0], None, 0
        for when, _, who, body in clients + [(1e12, "", 0, b"\x1c")]:
            t = when - begin
            if t < found[0][0] - 5 or body[0] == 0x1C and when < 1e12:
                continue
            new = (who, NAMES.get(body[0], f"{body[0]:02X}"))
            if t > found[0][0] or new != (line and line[1]):
                if line:
                    print(f"    {line[0]:7.1f} s  player {line[1][0]}: {line[1][1]}"
                          + (f" x{times}" if times > 1 else ""))
                line, times = (t, new), 0
            if t > found[0][0]:
                break
            times += 1
    return found


# A cut replay goes on this long past the difference, so that the same comparison still
# sees it: it has to have lasted, and the health reports may lie far apart.
PAST = LASTING + WINDOW


def cut(source, out, start, until):
    """Write the recording up to a time (seconds after start), to replay just that.
    Into a new file only: a recording is never written over."""
    kept = 0
    with open(source, encoding="ascii") as f, open(out, "x", encoding="ascii",
                                                   newline="\n") as g:
        for line in f:
            if not line.endswith("\n") or float(line.partition("\t")[0]) - start > until:
                break
            g.write(line)
            kept += 1
    return kept


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("stock")
    ap.add_argument("ours")
    ap.add_argument("--until", type=float, default=1e9)
    ap.add_argument("--first", type=int, default=8,
                    help="how many lasting differences to list, from the first on")
    ap.add_argument("--ship", type=lambda v: int(v, 0), help="show this ship over time")
    ap.add_argument("--cut", metavar="OUT.tsv", help="write the recording up to the first "
                    "lasting difference, to replay only that")
    a = ap.parse_args()
    theirs = list(load(a.stock))
    clients = [r for r in theirs if r[1] == "C>S"]
    ours = [r for r in load(a.ours) if r[1] == "S>C"]
    end = min(a.until, ours[-1][0] - clients[0][0])
    one = view([r for r in theirs if r[1] == "S>C"], clients, end)
    two = view(ours, clients, end)

    # A server that made no ships, on another map for one, says little and proves nothing.
    silent = [name for name, v in (("the original", one), ("ours", two)) if not v[4]]
    if silent:
        print(f"NO COMPARISON: {' and '.join(silent)} reported no ship's health")

    print(f"first {end:.0f} s; not understood: {one[0].unread} | {two[0].unread}")
    if not silent:
        found = show_first(one, two, clients, a.first)
        if a.cut and found:
            until = found[0][5] + PAST
            n = cut(a.stock, a.cut, clients[0][0], until)
            print(f"wrote {n} messages up to {until:.1f} s to {a.cut}: replay that, "
                  "from a freshly started server, to see the first difference again")

    print("\nmessages to each client, original | ours")
    kinds = sorted({k[1:] for k in one[1]} | {k[1:] for k in two[1]})
    for code, event in kinds:
        x = [one[1][w, code, event] for w in range(3)]
        y = [two[1][w, code, event] for w in range(3)]
        name = NAMES.get(code, "?") + (f" {event:08X}" if event else "")
        print(f"  {'  ' if x == y else '* '}{code:02X} {name:24} {x} | {y}")
    print("\ndeaths, original | ours")
    for n in range(max(len(one[2]), len(two[2]))):
        print("  ", *("%7.1f 0x%08X by %d" % v[2][n] if n < len(v[2]) else "-".ljust(27)
                      for v in (one, two)), sep="  ")
    print("\nscores, original | ours")
    for n in range(max(len(one[3]), len(two[3]))):
        for v in (one, two):
            print("   ", "%7.1f %s" % v[3][n] if n < len(v[3]) else "-")
    print("\nhealth of each ship: last seen, and the largest difference in % points")
    for ship, series in one[4].items():
        s = one[0].ships[ship]
        mine = two[4].get(ship)
        if not mine:
            print(f"  0x{ship:08X} {s['name']}: we said nothing")
            continue
        worst = [(0, 0)] * len(series[0][1])
        shield = (0, 0)
        for t, parts, facing in series:
            m = at(mine, t)
            if not m:
                continue
            for i, (p, q) in enumerate(zip(parts, m[1])):
                if p is not None and q is not None:
                    worst[i] = max(worst[i], (abs(p - q), t))
            if facing and m[2]:
                shield = max(shield, max((abs(p - q), t) for p, q in zip(facing, m[2])))
        x, y = series[-1], at(mine, series[-1][0]) or mine[0]
        text = lambda p: " ".join("-" if v is None else f"{v:.0f}" for v in p)
        print(f"  0x{ship:08X} {s['name']} {s['class']}: hull {text(x[1][:1])} | "
              f"{text(y[1][:1])}; hull off by {worst[0][0]:.0f} at {worst[0][1]:.0f} s, "
              f"systems by {max(worst)[0]:.0f} at {max(worst)[1]:.0f} s, "
              f"shields by {shield[0]:.0f} at {shield[1]:.0f} s")
        print(f"      original {text(x[1])}\n      ours     {text(y[1])}")
        if ship == a.ship:
            step = 0
            for t, parts, facing in series:
                if t < step:
                    continue
                step = t + 2
                m = at(mine, t)
                if m:
                    print(f"      {t:7.1f} {text(parts[:1])} [{text(facing or [])}] | "
                          f"{text(m[1][:1])} [{text(m[2] or [])}]")
    return 1 if silent else 0


if __name__ == "__main__":
    sys.exit(main())
