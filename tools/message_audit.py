#!/usr/bin/env python3
"""Every kind of message of many recordings, the original server's against ours.

    python tools/message_audit.py ROOT... --cache DIR [--original MESSAGES.tsv]...

ROOT is searched for runs made with --tap (wire.tsv beside run.json; run.json says whose
server it was). --original takes a message list of an original server without a run
(tools/read_trace.py). Each recording is decoded once and kept in --cache.

For every first byte, and for every kind of event inside 0x06, and for each side:

  passed on   a client's message that other players then got unchanged: which of them,
              whether the sender got it back, and reliably or not
  own         what the server sent that no client had sent: to whom, reliably or not,
              how long, and which bytes are always the same
  join        the order of what somebody joining is sent
  before      what the server sent the same player right before

A player counts as in the game from their "new player in game" (0x2A), ship (0x03) or
first state update to the last packet of that stay: a checksum answer (0x21) after it starts the next one. Where a
message did not reach exactly the others who were in, "odd" says who it was:

  to one joining      a player who had connected and not yet said 0x2A
  to one gone         a player whose last packet had passed
  not to one new      a player whose 0x2A was less than 2 s before
  not to one leaving  a player whose last packet came less than 2 s after
  not to one in       none of these: to be looked at

Bots are not the original's client: what they send is left out of the counts unless
--bots is given. Who was a bot is what the run says of itself (run.json, and the bot
crowds in steps.json), never the address alone: a stock client may have any. Nothing of a message is printed but its bytes, lengths and counts;
player names stay in the recordings.
"""
import argparse
import bisect
import collections
import json
import multiprocessing
import os
import pickle
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_trace                                           # noqa: E402
import wire_view                                            # noqa: E402

STATE, IN_GAME, EVENT = 0x1C, 0x2A, 0x06
PASSED_WITHIN = 3.0             # seconds in which a server passes a message on
GAP = 40                        # numbered messages held before a missing one is given up
DECODED = 3                     # raise when decoding changes, to decode anew
# The kinds the records have a row for (RX and TX): each is reported, also when no
# recording of either side has it, or two that lack it would seem to agree
ROWS = (*range(0x00, 0x20), 0x28, 0x29, 0x2A, 0x2C, 0x2D, 0x35, 0x36, 0x37, 0x38, 0x39,
        0x3F, 0x40, 0x41)
SAME_SENDING = 0.25             # copies of one message to several players


def load_tsv(path):
    """A message list: seconds, direction, player, r or u, hex."""
    out = []
    with open(path, encoding="ascii") as f:
        for line in f:
            when, way, player, kind, body = line.rstrip("\n").split("\t")
            out.append((float(when), way, player, kind == "r", bytes.fromhex(body)))
    return out


def bots_of(where, run):
    """The addresses the run's bots played from."""
    bots = {"127.0.0.2"} if run.get("other") == "bot" else set()
    try:
        with open(os.path.join(where, "steps.json"), encoding="utf-8") as f:
            steps = json.load(f)
    except (OSError, ValueError):
        return bots
    for step in steps:
        # crowd COUNT SECONDS [SHIP X,Y,Z [TEAM NAME FROM]]: from that address up
        words = str(step.get("what", "")).split()
        if words[:1] == ["crowd"] and len(words) > 1:
            net, _, last = (words[7] if len(words) > 7 else "127.0.0.3").rpartition(".")
            bots |= {f"{net}.{int(last) + i}" for i in range(int(words[1]))}
    return bots


def find(roots):
    """(side, path, addresses of its bots) for each run below the roots."""
    for root in roots:
        for where, _, files in os.walk(root):
            if "wire.tsv" not in files or "run.json" not in files:
                continue
            try:
                with open(os.path.join(where, "run.json"), encoding="utf-8") as f:
                    run = json.load(f)
            except (OSError, ValueError):
                continue
            side = {"stock": "original", "ours": "ours"}.get(run.get("server"))
            if side:
                yield side, os.path.join(where, "wire.tsv"), bots_of(where, run)


class GapStream:
    """The numbered messages of one direction, in order, each with when it was written
    down. A recording can lack a packet that reached its reader: that message is lost to
    the audit, but not the whole ones behind it."""
    def __init__(self):
        self.next, self.held = None, {}

    def put(self, when, number, part, total, body):
        if self.next is None:
            self.next = number
        if (number - self.next) & 0x8000:       # seen before
            return
        self.held.setdefault(number, {}).setdefault(part or 0, (total, body, when))
        yield from self.ready()
        while len(self.held) > GAP:
            yield from self.skip()

    def ready(self):
        while self.next in self.held:
            got = self.held[self.next]
            if 0 not in got or len(got) < got[0][0]:
                return
            yield (max(p[2] for p in got.values()),
                   b"".join(got[i][1] for i in sorted(got)))
            del self.held[self.next]
            self.next = (self.next + 1) & 0xFFFF

    def skip(self):
        """Give up the number waited for, and hand out what follows it."""
        self.held.pop(self.next, None)
        self.next = (self.next + 1) & 0xFFFF
        if self.held:
            self.next = min(self.held, key=lambda n: (n - self.next) & 0xFFFF)
        yield from self.ready()

    def flush(self):
        """The line has ended: everything held that is whole."""
        while self.held:
            yield from self.skip()


def recorded(path):
    """(seconds, direction, player, reliable, payload), once each, in the order they can
    be read. A message held back keeps the time it was written down at."""
    streams = {}

    def ended(key):
        for when, whole in streams.pop(key).flush() if key in streams else ():
            yield when, key[0], key[1].rsplit(":", 1)[0], True, whole

    with open(path, encoding="ascii") as f:
        for line in f:
            when, way, player, data = line.rstrip("\n").split("\t")
            data = bytes.fromhex(data)
            if len(data) < 2 or data[0] == 0x5C:        # a question from the server list
                continue
            data = wire_view.decrypt(data)
            host = player.rsplit(":", 1)[0]
            try:
                for kind, number, part, total, body in read_trace.parts(data):
                    if kind == 3 and way == "C>S":      # somebody new at this address
                        yield from ended(("S>C", player))
                        yield from ended(("C>S", player))
                    if kind != 0x32:
                        continue
                    if number is None:
                        yield float(when), way, host, False, body
                        continue
                    line_of = streams.setdefault((way, player), GapStream())
                    for at, whole in line_of.put(float(when), number, part, total, body):
                        yield at, way, host, True, whole
            except IndexError:
                print("bad packet at", when, file=sys.stderr)
    for key in list(streams):
        yield from ended(key)


def decoded(job):
    path, cache = job
    stat = os.stat(path)
    name = os.path.join(cache, "%08x-%x-%x-%d.pickle" % (
        zlib.crc32(os.path.abspath(path).encode()), stat.st_size, stat.st_mtime_ns,
        DECODED))
    if not os.path.exists(name):
        try:
            got = [m for m in recorded(path) if m[4]]
        except (ValueError, UnicodeDecodeError) as e:
            print("not read:", path, e, file=sys.stderr)
            got = []
        # its own file: two audits may decode one recording at once
        handle, part = tempfile.mkstemp(".part", dir=cache)
        with os.fdopen(handle, "wb") as f:
            pickle.dump(got, f, pickle.HIGHEST_PROTOCOL)
        os.replace(part, name)
    return name


def key_of(body):
    """What a message is: its first byte, and for an event the class and the event."""
    if body[0] == EVENT and len(body) >= 9:
        return (EVENT, body[1:9].hex())
    return (body[0], "")


class Side:
    def __init__(self):
        self.passed = collections.defaultdict(collections.Counter)
        self.own = collections.defaultdict(collections.Counter)
        self.sent = collections.defaultdict(collections.Counter)    # by clients
        self.lengths = collections.defaultdict(collections.Counter)
        self.odd = collections.defaultdict(collections.Counter)
        self.where = collections.defaultdict(collections.Counter)   # (key, reason): run
        self.bytes = {}                                             # (key, length)
        self.before = collections.defaultdict(collections.Counter)
        self.joins = collections.Counter()
        self.order = collections.Counter()
        self.runs = collections.defaultdict(set)
        self.delivered = collections.defaultdict(set)   # runs the server sent the kind in
        self.files = 0

    def seen(self, key, run):
        self.runs[key].add(run)

    def fields(self, key, body):
        """The values each byte of the server's own message has had."""
        cells = self.bytes.setdefault((key, len(body)), [set() for _ in body])
        for cell, value in zip(cells, body):
            if len(cell) <= 8:
                cell.add(value)


def audit(side, run, messages, bots=frozenset()):
    """Take one recording into the side's counts. bots: the addresses whose messages
    are not to be counted."""
    side.files += 1
    # In the order read, each line's own, and by when written down, to match copies by.
    # A message held for one that was lost is read after one written down later.
    read = [m for m in messages if m[4]]
    seq = sorted(range(len(read)), key=lambda i: read[i][0])
    ways = [read[i] for i in seq]
    stays = {}                          # player: [first packet, 0x2A or None, last]
    for when, way, player, _, body in ways:
        if way != "C>S":
            continue
        mine = stays.setdefault(player, [[when, None, when]])
        if body[0] == 0x21 and mine[-1][1] is not None:
            mine.append([when, None, when])
        mine[-1][2] = when
        # A player's own ship and updates show as much, where the 0x2A was lost
        if body[0] in (IN_GAME, 0x03, STATE) and mine[-1][1] is None:
            mine[-1][1] = when

    def present(when):
        return {p for p, mine in stays.items()
                if any(b is not None and b <= when <= c for _, b, c in mine)}

    def odd_extra(player, when):
        for first, ready, last in stays.get(player, []):
            if first - 1 <= when <= last:
                return "to one joining" if ready is None or when < ready else None
        return "to one gone" if player in stays else "to one joining"

    def odd_missing(player, when):
        for _, ready, last in stays[player]:
            if ready is not None and ready <= when <= last:
                if when - ready < 2:
                    return "not to one new"
                if last - when < 2:
                    return "not to one leaving"
        return "not to one in"

    # What each player was sent, by content, to be taken once
    to_players = collections.defaultdict(list)
    for i, (when, way, player, reliable, body) in enumerate(ways):
        if way == "S>C" and body[0] != STATE:
            to_players[body].append(i)
    taken = set()
    times = [m[0] for m in ways]

    sent_at = [i for i, m in enumerate(ways) if m[1] == "C>S" and m[4][0] != STATE]
    sends = [ways[i] for i in sent_at]
    gots = [{} for _ in sends]
    copies = [{} for _ in sends]                    # receiver: which of ways it got
    # Who else got it first, and only then the sender's own copy: two players may send the
    # same bytes, and one's sending must not take the other's delivery for an echo.
    for own in (False, True):
        for (when, _, player, _, body), got, copy in zip(sends, gots, copies):
            where = to_players.get(body, [])
            first = bisect.bisect_left(where, bisect.bisect_left(times, when))
            end = bisect.bisect_left(where, bisect.bisect_right(times, when + PASSED_WITHIN))
            for at in range(first, end):
                i = where[at]
                _, _, p2, r2, _ = ways[i]
                if (p2 == player) != own or i in taken or p2 in got:
                    continue
                got[p2] = r2
                taken.add(i)
                if not own:
                    copy[p2] = seq[i]

    # Order, as each line was read. The same bytes from one sender to one receiver may
    # stand for one another, so their copies are dealt out in the order they were sent.
    alike = collections.defaultdict(list)
    for n in sorted(range(len(sends)), key=lambda n: seq[sent_at[n]]):
        _, _, player, _, body = sends[n]
        for p2 in copies[n]:
            alike[player, p2, body].append(n)
    for (_, p2, _), ns in alike.items():
        for n, at in zip(ns, sorted(copies[n][p2] for n in ns)):
            copies[n][p2] = at
    latest = {}                                     # (sender, receiver): last one passed
    for n in sorted(range(len(sends)), key=lambda n: seq[sent_at[n]]):
        _, _, player, _, body = sends[n]
        if player in bots:
            continue
        for p2, at in copies[n].items():
            side.order["passed"] += 1
            if at < latest.get((player, p2), -1):
                side.order["before an earlier one of the same sender"] += 1
                side.order[key_of(body)[0]] += 1
            latest[player, p2] = max(at, latest.get((player, p2), -1))

    for (when, _, player, reliable, body), got in zip(sends, gots):
        key = key_of(body)
        if player in bots:          # its copies are taken, so none counts as the server's
            continue
        side.sent[key]["reliable" if reliable else "unreliable"] += 1
        side.seen(key, run)
        side.lengths["client", key][len(body)] += 1
        others = present(when) - {player}
        if not others:
            who = "nobody else in"
        else:
            reached = others & set(got)
            who = ("all others" if reached == others else
                   "no other" if not reached else "some of the others")
        echo = ", sender too" if player in got else ""
        how = ""
        if got:
            how = " reliable" if all(got.values()) else (
                " unreliable" if not any(got.values()) else " mixed")
        side.passed[key][who + echo + how] += 1
        if got:
            for p in set(got) - others - {player}:
                reason = odd_extra(p, when)
                if reason:
                    side.odd[key][reason] += 1
                    side.where[key, reason][run] += 1
        if others:
            for p in others - set(got):
                reason = odd_missing(p, when)
                side.odd[key][reason] += 1
                side.where[key, reason][run] += 1

    # The rest is the server's own
    # One sending's copies go out together, so they are put together by time: a line
    # written late may be read after a later sending's copy, or before another's first.
    groups, last = [], {}
    for i in sorted((i for i, m in enumerate(ways)
                     if i not in taken and m[1] == "S>C" and m[4][0] != STATE),
                    key=lambda i: (ways[i][0], seq[i])):
        when, _, player, reliable, body = ways[i]
        # the same message may be sent twice in a burst, so a copy belongs to the
        # oldest recent sending its player has none of
        recent = [g for g in last.get(body, ()) if when - g[0] <= SAME_SENDING]
        g = next((g for g in recent if player not in g[1]), None)
        if g is None:
            g = [when, {}, key_of(body)]
            recent.append(g)
            groups.append(g)
        last[body] = recent
        g[1][player] = reliable

    previous = {}
    join = {}
    for i in sorted(range(len(ways)), key=seq.__getitem__):     # what came before what
        when, way, player, reliable, body = ways[i]
        if way != "S>C" or body[0] == STATE:
            continue
        key = key_of(body)
        side.delivered[key].add(run)
        if i not in taken:
            side.seen(key, run)
            side.lengths["own", key][len(body)] += 1
            side.fields(key, body)
        if player in previous and abs(when - previous[player][0]) <= SAME_SENDING:
            side.before[key][previous[player][1]] += 1
        else:
            side.before[key][None] += 1
        previous[player] = (when, key)
        if body[0] == 0x00:                             # the settings: somebody joins
            if player in join:
                side.joins[tuple(join[player][1])] += 1
            join[player] = [when, []]
        if player in join and when - join[player][0] <= 20:
            order = join[player][1]
            if not order or order[-1] != body[0]:
                order.append(body[0])
    for _, order in join.values():
        side.joins[tuple(order)] += 1

    for when, got, key in groups:
        there = present(when)
        how = "reliable" if all(got.values()) else (
            "unreliable" if not any(got.values()) else "mixed")
        outside = set(got) - there
        if outside:
            who = "somebody not yet in" if len(got) == 1 else "%d, some not in" % min(len(got), 2)
        elif len(there) < 2:
            who = "the only one in"
        elif set(got) == there:
            who = "everybody"
        elif len(got) == 1:
            who = "one of several"
        elif len(got) == len(there) - 1:
            who = "all but one"
        else:
            who = "some"
        side.own[key][who + ", " + how] += 1


def name_of(key):
    return "%02X%s" % (key[0], " " + key[1] if key[1] else "")


def counts(counter):
    return "; ".join(f"{k} {n}" for k, n in counter.most_common()) or "-"


def constants(side, key, length):
    cells = side.bytes.get((key, length))
    return {i: c for i, c in enumerate(cells or []) if len(c) <= 4}


def report(sides, out):
    keys = set().union(*(s.runs for s in sides.values()))
    keys = sorted(keys | {(code, "") for code in ROWS
                          if not any(k[0] == code for k in keys)})
    for key in keys:
        out.write(f"\n## {name_of(key)}\n")
        if key[0] == STATE:     # not looked for, so not to be called absent
            out.write("- left out on purpose: state updates go by the frame and are not "
                      "compared here\n")
            continue
        for label, side in sides.items():
            if key not in side.runs:
                out.write(f"- {label}: in none of {side.files} recordings\n")
                continue
            out.write(f"- {label}: in {len(side.runs[key])} recordings\n")
            if key in side.sent:
                out.write(f"    - clients sent: {counts(side.sent[key])}; bytes "
                          f"{span(side.lengths['client', key])}\n")
                out.write(f"    - passed on: {counts(side.passed[key])}\n")
                if side.odd[key]:
                    out.write(f"    - odd: {counts(side.odd[key])}\n")
                    for reason in side.odd[key]:
                        top = side.where[key, reason].most_common(4)
                        out.write(f"        - {reason}, {len(side.where[key, reason])} runs: "
                                  + "; ".join(f"{run_name(r)} {n}" for r, n in top) + "\n")
            if key in side.own:
                out.write(f"    - own, to: {counts(side.own[key])}; bytes "
                          f"{span(side.lengths['own', key])}\n")
            if key in side.before:
                top = side.before[key].most_common(3)
                out.write("    - before it: " + "; ".join(
                    f"{name_of(k) if k else 'nothing'} {n}" for k, n in top) + "\n")
        # Bytes that never change on one side and do, or differ, on the other
        a, b = sides["original"], sides["ours"]
        for length in sorted({n for k, n in a.bytes if k == key} &
                             {n for k, n in b.bytes if k == key}):
            ca, cb = a.bytes[key, length], b.bytes[key, length]
            differ = [f"[{i}] original {values(x)} ours {values(y)}"
                      for i, (x, y) in enumerate(zip(ca, cb))
                      if (len(x) <= 4 and y - x) or (len(y) <= 4 and x - y)]
            if differ:
                out.write(f"- own bytes that differ, {length} long: "
                          + ", ".join(differ[:12]) + "\n")
        only = {n for k, n in a.bytes if k == key} ^ {n for k, n in b.bytes if k == key}
        if only and key in a.own and key in b.own:
            out.write(f"- own lengths on one side only: {sorted(only)[:12]}\n")
    for label, side in sides.items():
        out.write(f"\n## Order of what is passed on, {label}\n- "
                  + counts(side.order).replace("; ", "\n- ") + "\n")
        out.write(f"\n## Order to somebody joining, {label}\n")
        for order, n in side.joins.most_common(8):
            out.write(f"- {n}: {' '.join('%02X' % b for b in order[:60])}\n")


def run_name(path):
    return os.path.basename(os.path.dirname(path)) or os.path.basename(path)


def span(lengths):
    return f"{min(lengths)}" + (f" to {max(lengths)}" if max(lengths) > min(lengths) else "")


def values(cell):
    return "any" if len(cell) > 8 else "/".join("%02x" % v for v in sorted(cell))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("roots", nargs="*")
    ap.add_argument("--cache", required=True)
    ap.add_argument("--original", action="append", default=[], metavar="TSV")
    ap.add_argument("--bots", action="store_true")
    ap.add_argument("--skip", action="append", default=[], metavar="TEXT",
                    help="leave out runs whose folder has this in its name")
    ap.add_argument("--since", type=float, default=0, metavar="EPOCH",
                    help="of ours, only recordings written after this: older builds "
                         "had differences that are fixed")
    ap.add_argument("--out", default="-")
    a = ap.parse_args()
    os.makedirs(a.cache, exist_ok=True)
    runs = [(side, path, bots) for side, path, bots in find(a.roots)
            if (side == "original" or os.path.getmtime(path) >= a.since)
            and not any(t in run_name(path) for t in a.skip)]
    with multiprocessing.Pool() as pool:
        names = pool.map(decoded, [(path, a.cache) for _, path, _ in runs], chunksize=1)
    sides = {"original": Side(), "ours": Side()}
    for (side, path, bot_run), name in zip(runs, names):
        with open(name, "rb") as f:
            got = pickle.load(f)
        audit(sides[side], path, got, set() if a.bots else bot_run)
    for path in a.original:
        audit(sides["original"], path, load_tsv(path))
    out = sys.stdout if a.out == "-" else open(a.out, "w", encoding="utf-8", newline="\n")
    out.write("# " + ", ".join(f"{k}: {s.files} recordings" for k, s in sides.items()) + "\n")
    report(sides, out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
