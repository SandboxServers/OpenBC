#!/usr/bin/env python3
"""What players are sent about each other's movement: the original server against ours.

    python tools/view_packets.py --stock RUN RUN RUN --ours RUN RUN RUN

The runs are made with --tap (wire.tsv). For check VIEW-04. Everything is read from the
packets: a ship's owner is whoever reports it to the server, and every other player
told of it is a viewer.

THE RULE, written before the runs it is to judge (those seen while it was written,
u41 to u43 farflight and the view3fiveboth runs of 30 December, only show that the
script works). Each item is same or different; an item the runs give too little for is
inconclusive.

  layout    every update about another ship (one cut short too) decodes in the order flags, position,
            offset, forward, up, speed, cloak, systems, with no byte missing or (without
            systems) left over; no flag but those, and no hash, on either server
  whole     each viewer gets a whole position in the first
            update more than a second (by the updates' own game times) after the last
            whole one: none sooner, and no other update later than that. At most 1% of
            updates may break it, on either server (a ship met again starts afresh:
            after five seconds without an update, when the game's time starts over, when
            the viewer has a new ship, or the number is another player's)
  error     the position a viewer can work out, against the owner's own reports at that
            moment (the owner being whoever reports the number then: numbers are used
            again): ours' median and 95th percentile are not more than the original's
            plus 0.1 units
  baseline  where two viewers of a ship hold different whole positions, each viewer's
            offset read from that viewer's own agrees with the other viewer, moved on by
            what the owner reports for the time between the two, to 0.5 units at the 95th
            percentile, and read from the other's does not, on both servers.
            Needs runs of three players.

Not judged, but counted: whole positions without forward, up and speed. The original
sends some for a ship that can cloak (an update in which every part happened to change
restarts its full refresh, not its position's). Not judged either: how often a part that
changed is sent between whole positions. The original sends more (its copy's heading
flips between two packed values, and it compares speed as a number, not as the bytes
sent).

Exit status: 0 all same, 1 something differs, 2 something is inconclusive.
"""
import argparse
import bisect
import collections
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import update_rates                                         # noqa: E402
import wire_view                                            # noqa: E402

WHOLE, OFFSET, FORWARD, UP, SPEED, SYSTEMS, CLOAK = 1, 2, 4, 8, 16, 32, 64
KNOWN = WHOLE | OFFSET | FORWARD | UP | SPEED | SYSTEMS | CLOAK
WEAPONS = 128                   # only from a client, at the end
MOVING = FORWARD | UP | SPEED
# No update about a ship for this long, and its viewer meets it anew. A distant ship is
# sent every two seconds at the longest.
MET_AGAIN = 5.0
# Fewer of these say nothing.
ENOUGH_TIMED, ENOUGH_PLACES = 500, 100


def cf16(packed):
    mantissa, exponent = packed & 0xFFF, packed >> 12
    low, high = 0.0, 0.001
    for _ in range(exponent & 7):
        low, high = high, high * 10.0
    value = low + mantissa / 4095.0 * (high - low)
    return -value if exponent & 8 else value


def parse(body):
    """The movement in one state update; None if it does not decode."""
    try:
        flags = body[9]
        at, found = 10, {"flags": flags, "hash": False}
        if flags & WHOLE:
            found["whole"] = struct.unpack_from("<3f", body, at)
            found["hash"] = bool(body[at + 12] & 1)
            at += 13 + (2 if found["hash"] else 0)
        if flags & OFFSET:
            x, y, z, length = struct.unpack_from("<3bH", body, at)
            # Only scaled, as the game reads it (bc_buf_read_cv4), not stretched.
            found["offset"] = tuple(c / 127.0 * cf16(length) for c in (x, y, z))
            at += 5
        # After a whole position the cloak's bit shares the byte with the hash bit.
        for bit, size in ((FORWARD, 3), (UP, 3), (SPEED, 2), (CLOAK, 0 if flags & WHOLE else 1)):
            if flags & bit:
                at += size
    except (IndexError, struct.error):
        return None
    left = len(body) - at
    # Systems follow to the end; a client's weapons too, of which there may be none.
    if left < 0 or (left and not flags & (SYSTEMS | WEAPONS)) or (flags & SYSTEMS and not left):
        return None
    return found


def plus(a, b):
    return tuple(x + y for x, y in zip(a, b))


def read(messages):
    """One run's updates: (reports, told). reports: {ship: [(owner, times, positions)]},
    what each owner said, one for every player who had the number in turn; told: [(time,
    viewer, ship, game time it says, parsed or None, the viewer's own ship)]."""
    base, reports, told, own = {}, {}, [], {}
    for t, way, at, _, body in messages:
        if not body or body[0] != update_rates.UPDATE:
            continue
        cut = len(body) < 10        # no room for its header: it does not decode
        ship = wire_view.ship_of(body) if len(body) >= 5 else None
        found = None if cut else parse(body)
        if way == "C>S":
            if found is None:
                continue
            own[at] = ship
            if "whole" in found:
                base[at, ship] = found["whole"]
            if (at, ship) in base:
                position = plus(base[at, ship], found["offset"]) if "offset" in found \
                    else found.get("whole")
                if position:
                    lives = reports.setdefault(ship, [])
                    if not lives or lives[-1][0] != at:
                        lives.append((at, [], []))
                    lives[-1][1].append(t)
                    lives[-1][2].append(position)
        else:
            stamp = None if cut else struct.unpack_from("<f", body, 5)[0]
            told.append((t, at, ship, stamp, found, own.get(at)))
    # The owner is told of the systems only: that is no view of the ship.
    return reports, [x for x in told if owner_at(reports, x[2], x[0]) != x[1]]


def owner_at(reports, ship, t):
    """Who reported the number last before t; the first to, before anybody had."""
    lives = reports.get(ship)
    if not lives:
        return None
    for owner, times, _ in reversed(lives):
        if times[0] <= t:
            return owner
    return lives[0][0]


def reported(reports, ship, t):
    """Where the owner's reports put the ship at t; None outside them."""
    for _, times, places in reports.get(ship, ()):
        i = bisect.bisect_left(times, t)
        if i <= 0 or i >= len(times) or times[i] - times[i - 1] > 1.5:
            continue
        span = times[i] - times[i - 1]
        part = (t - times[i - 1]) / span if span else 0.0
        return tuple(a + (b - a) * part for a, b in zip(places[i - 1], places[i]))
    return None


class Server:
    """What one server's runs add up to."""

    def __init__(self):
        self.updates = self.bad = self.incomplete = self.timed = self.untimely = 0
        self.errors, self.own, self.others = [], [], []

    def add(self, messages):
        reports, told = read(messages)
        held, whole_at, latest, met = {}, {}, {}, {}
        for t, viewer, ship, stamp, found, mine in told:
            self.updates += 1
            if found is None or found["flags"] & ~KNOWN or found["hash"]:
                self.bad += 1
                continue
            flags, key = found["flags"], (viewer, ship)
            now = (t, stamp, mine, owner_at(reports, ship, t))
            if key in met:
                then = met[key]
                if t - then[0] > MET_AGAIN or stamp < then[1] or now[2:] != then[2:]:
                    for kept in (held, whole_at, latest):
                        kept.pop(key, None)
            met[key] = now
            if flags & WHOLE:
                self.incomplete += flags & MOVING != MOVING
                held[key] = found["whole"]
            position = found.get("whole")
            if "offset" in found:
                position = plus(held[key], found["offset"]) if key in held else None
            if key in whole_at:
                since = stamp - whole_at[key]
                self.timed += 1
                self.untimely += since < 0.999 if flags & WHOLE else since > 1.001
            if flags & WHOLE:
                whole_at[key] = stamp
            if position is None:
                continue
            truth = reported(reports, ship, t)
            if truth:
                self.errors.append(math.dist(position, truth))
            if "offset" in found:
                for (other, about), (then, seen) in latest.items():
                    if about != ship or other == viewer or t - then > 0.05 \
                            or (other, ship) not in held \
                            or math.dist(held[key], held[other, ship]) < 1.0:
                        continue
                    # The other's place is of another moment: moved on as the ship was.
                    was = reported(reports, ship, then)
                    if not truth or not was:
                        continue
                    seen = plus(seen, tuple(a - b for a, b in zip(truth, was)))
                    self.own.append(math.dist(position, seen))
                    self.others.append(
                        math.dist(plus(held[other, ship], found["offset"]), seen))
                latest[key] = (t, position)


def at(values, part):
    values = sorted(values)
    return values[int(part * (len(values) - 1))]


def judge(stock, ours):
    """[(item, "same" | "different" | "inconclusive", what was found)]."""
    out = []

    def say(item, enough, same, found):
        out.append((item, "inconclusive" if not enough else "same" if same
                    else "different", found))

    say("layout", stock.updates and ours.updates, not stock.bad and not ours.bad,
        f"updates that did not decode: {stock.bad} of {stock.updates}, "
        f"ours {ours.bad} of {ours.updates}")
    say("whole", min(stock.timed, ours.timed) >= ENOUGH_TIMED,
        all(x.untimely <= 0.01 * x.timed for x in (stock, ours)),
        f"whole without the rest: {stock.incomplete}, ours {ours.incomplete}; against the "
        f"one-second timer: {stock.untimely} of {stock.timed}, ours {ours.untimely} of "
        f"{ours.timed}")
    enough = min(len(stock.errors), len(ours.errors)) >= ENOUGH_PLACES
    found, same = [], enough
    for name, part in (("median", .5), ("95th", .95)) if enough else ():
        s, o = at(stock.errors, part), at(ours.errors, part)
        same = same and o <= s + 0.1
        found.append(f"{name} {s:.2f} ours {o:.2f}")
    say("error", enough, same, ", ".join(found) or "too few places")
    enough = min(len(stock.own), len(ours.own)) >= ENOUGH_PLACES
    say("baseline", enough,
        enough and all(at(s.own, .95) <= 0.5 < at(s.others, .95) for s in (stock, ours)),
        ", ".join(f"{name} own {at(s.own, .95):.2f} other's {at(s.others, .95):.2f}"
                  for name, s in (("original", stock), ("ours", ours)) if s.own)
        or "no two viewers with different whole positions")
    return out


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--stock", nargs="+", required=True)
    parser.add_argument("--ours", nargs="+", required=True)
    args = parser.parse_args(argv)
    servers = []
    for runs in (args.stock, args.ours):
        server = Server()
        for run in runs:
            server.add(update_rates.told(run))
        servers.append(server)
    results = judge(*servers)
    for item, verdict, found in results:
        print(f"{item:9} {verdict:12} {found}")
    verdicts = {v for _, v, _ in results}
    return 1 if "different" in verdicts else 2 if "inconclusive" in verdicts else 0


if __name__ == "__main__":
    sys.exit(main())
