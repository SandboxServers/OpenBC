#!/usr/bin/env python3
"""How far from a ship's place are the other players told it is?

    python tools/motion_gap.py RUN... [--jobs N] [--tsv FILE] [--list FILE]

A RUN is a folder of a run made with --tap. Each state update the server sent a player
about another player's ship is held against where that ship's own game had it at the
moment the update passed the tap: the pilot's log rows and the tap share the PC's clock.
So the number holds the server's copy and the line, and nothing the viewer's game does
afterwards. It is measured the same way on the original and on OpenBC.

With --screen the other players' own screens are held against it instead: where the
watcher's game had the ship, which holds the line, the server and the watcher's game
together. It needs no tap, only two games' rows.

The control is the owner's own report, held against the same rows. It is what the method
itself is worth, and it sets the small shift between the two clocks of each run. A run
whose control is bad is left out and counted.

The last table matches like with like, which the two columns above it do not: only a motion,
scene and species with enough samples on both servers, each weighted alike on both.

Told apart by what the owner's ship was doing: straight, turning, changing speed, just
stopped, at rest, and in contact (another ship near), and by the ship's species.
"""
import argparse
import bisect
import collections
import glob
import json
import math
import multiprocessing
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402

ABSOLUTE, OFFSET, FORWARD, UP, SPEED = 0x01, 0x02, 0x04, 0x08, 0x10
ROW_GAP = 1.6           # seconds; rows further apart do not say where a ship was between
MOVING = 1.0            # units/s; slower is standing
TURNING = 5.0           # degrees/s
CHANGING = 0.5          # units/s in a second
NEAR = 9.0              # units between centres that counts as contact
FRESH = 6.0             # seconds not judged after a ship appears, or the lab puts it elsewhere
JUMP = 30.0             # units/s no ship flies: it was put somewhere
CONTROL = 0.3           # units; a run whose own reports miss the rows by more is left out


def percent_of(values, share):
    values = sorted(values)
    return values[min(len(values) - 1, int(share * len(values)))]


class Track:
    """Where one game had one ship, by the PC's clock."""

    def __init__(self):
        self.t, self.at, self.alive = [], [], []
        self.breaks = []                    # times it appeared or was put somewhere

    def add(self, t, at, alive):
        if self.t and t <= self.t[-1]:
            return
        if not self.t or t - self.t[-1] > 2.0 or \
                math.dist(at, self.at[-1]) > JUMP * max(t - self.t[-1], 0.1):
            self.breaks.append(t)
        self.t.append(t)
        self.at.append(at)
        self.alive.append(alive)

    def jumped(self, i):
        """The ship appeared, or was put somewhere, at row i."""
        k = bisect.bisect_left(self.breaks, self.t[i])
        return k < len(self.breaks) and self.breaks[k] == self.t[i]

    def where(self, t):
        """On a curve through the rows either side: the games write one to ten a second."""
        i = bisect.bisect_right(self.t, t)
        if i == 0 or i == len(self.t) or self.t[i] - self.t[i - 1] > ROW_GAP:
            return None
        if not (self.alive[i] and self.alive[i - 1]):
            return None
        h = self.t[i] - self.t[i - 1]
        f = (t - self.t[i - 1]) / h
        f2, f3 = f * f, f * f * f
        return tuple((2 * f3 - 3 * f2 + 1) * a + (f3 - 2 * f2 + f) * h * m
                     + (-2 * f3 + 3 * f2) * b + (f3 - f2) * h * n
                     for a, b, m, n in zip(self.at[i - 1], self.at[i], self.slope(i - 1),
                                           self.slope(i)))

    def slope(self, i):
        """Units a second at row i, from the rows about it."""
        joined = lambda k: self.t[k] - self.t[k - 1] <= ROW_GAP and not self.jumped(k)
        a = i - 1 if i > 0 and joined(i) else i
        b = i + 1 if i + 1 < len(self.t) and joined(i + 1) else i
        return tuple((y - x) / max(self.t[b] - self.t[a], 1e-3)
                     for x, y in zip(self.at[a], self.at[b]))

    def fresh(self, t):
        i = bisect.bisect_right(self.breaks, t + ROW_GAP)
        return i == 0 or t - self.breaks[i - 1] < FRESH

    def velocity(self, t):
        a, b = self.where(t - 0.25), self.where(t + 0.25)
        if a is None or b is None:
            return None
        return tuple((y - x) / 0.5 for x, y in zip(a, b))

    def doing(self, t):
        before, after = self.velocity(t - 0.5), self.velocity(t + 0.5)
        now = self.velocity(t)
        if now is None or before is None or after is None:
            return None
        speed, was, will = (math.hypot(*v) for v in (now, before, after))
        if abs(will - was) > CHANGING:
            return "changing speed"
        if speed < MOVING:
            earlier = self.velocity(t - 3.0)
            return "just stopped" if earlier and math.hypot(*earlier) > MOVING else "at rest"
        cos = sum(x * y for x, y in zip(before, after)) / max(was * will, 1e-9)
        return "turning" if math.degrees(math.acos(max(-1.0, min(1.0, cos)))) > TURNING \
            else "straight"


def tracks_of(path):
    """The ships a game listed, by number, from its rows."""
    out = collections.defaultdict(Track)
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        if head[:1] != ["wall_ms"]:
            return out
        col = {name: i for i, name in enumerate(head)}
        for line in f:
            field = line.rstrip("\n").split("\t")
            if len(field) < len(head) or field[col["kind"]] != "ship":
                continue
            try:
                number = int(field[col["ship_id"]], 16)
                t = int(field[col["wall_ms"]]) / 1000.0
                at = tuple(float(field[col[c]]) for c in "xyz")
            except ValueError:
                continue
            out[number].add(t, at, field[col["hull"]] not in ("0", "0.0", "0.00"))
    return out


def position(body):
    """(absolute, offset) of a state update, whichever it carries."""
    flags, at = body[9], 10
    absolute = offset = None
    if flags & ABSOLUTE:
        absolute = struct.unpack_from("<fff", body, at)
        at += 12
        has_hash = body[at] & 1
        at += 1 + (2 if has_hash else 0)
    if flags & OFFSET:
        x, y, z, encoded = struct.unpack_from("<bbbH", body, at)
        offset = tuple(v / 127.0 * cf16(encoded) for v in (x, y, z))
    return absolute, offset


def cf16(encoded):
    """The wire's short float, as bc_cf16_decode reads it."""
    mantissa, scale, low, high = encoded & 0xFFF, (encoded >> 12) & 7, 0.0, 0.001
    for _ in range(scale):
        low, high = high, high * 10.0
    value = low + mantissa / 4095.0 * (high - low)
    return -value if encoded & 0x8000 else value


def games(run):
    """{address: {ship number: Track}} of every player with a game of its own."""
    tracks = {}
    for side, address in (("alpha", "1"), ("beta", "2")):
        if not os.path.exists(os.path.join(run, side + ".log")):
            continue                        # no game of its own: a bot, or nobody
        merged = collections.defaultdict(Track)
        rows = []
        for path in glob.glob(os.path.join(run, side + "*.tsv")):
            for number, track in tracks_of(path).items():
                rows.extend((t, number, at, alive)
                            for t, at, alive in zip(track.t, track.at, track.alive))
        for t, number, at, alive in sorted(rows):
            merged[number].add(t, at, alive)
        tracks[address] = merged
    return tracks


def read_run(run):
    wire = os.path.join(run, "wire.tsv")
    tracks = games(run)
    owner, species, updates = {}, {}, []
    for when, way, player, _, body in wire_view.messages(wire):
        address = player.rsplit(".", 1)[-1]
        if not body:
            continue
        if body[0] in (0x02, 0x03):
            blob = 2 if body[0] == 0x02 else 3
            if len(body) >= blob + 9 and struct.unpack_from("<i", body, blob)[0] == 0x8008:
                species[struct.unpack_from("<I", body, blob + 4)[0]] = body[blob + 8]
        elif body[0] == 0x1C and len(body) >= 10:
            number = struct.unpack_from("<I", body, 1)[0]
            if way == "C>S" and address in tracks:
                owner[number] = address
            updates.append((when, way, address, number, position(body)))
    return tracks, owner, species, updates


def control_shift(tracks, owner, updates):
    """The shift of the tap's clock against the rows that fits the owner's own reports
    best, and how far they still miss."""
    reports = []
    for when, way, address, number, (absolute, _) in updates:
        if way == "C>S" and absolute and owner.get(number) == address:
            track = tracks[address].get(number)
            if track and not track.fresh(when):
                v = track.velocity(when)
                if v and math.hypot(*v) > MOVING:
                    reports.append((when, absolute, track))
    if len(reports) < 5:
        return None, None, len(reports)
    best = None
    for i in range(-30, 31):
        shift = i / 100.0
        miss = [math.dist(p, at) for at, p in
                ((track.where(when - shift), p) for when, p, track in reports) if at]
        if len(miss) >= 5:
            middle = percent_of(miss, 0.5)
            if best is None or middle < best[0]:
                best = (middle, shift)
    if best is None:
        return None, None, 0
    return best[1], best[0], len(reports)


def compared(tracks, who, number, t, told):
    """(doing, miss, along, speed) of one word about a ship, None if it cannot be held."""
    track = tracks[who][number]
    true = track.where(t)
    if true is None or track.fresh(t):
        return None
    doing = track.doing(t)
    if doing is None:
        return None
    for other, others in tracks[who].items():
        if other != number:
            p = others.where(t)
            if p and math.dist(p, true) < NEAR:
                doing = "contact"
                break
    v = track.velocity(t)
    speed = math.hypot(*v)
    along = sum((r - p) * u for r, p, u in zip(true, told, v)) / speed \
        if speed > MOVING else 0.0
    return doing, math.dist(told, true), along, speed


def judge_screen(run):
    """As judge, but for where each watcher's game had another player's ship. A ship is
    its own player's when it is first in that game's rows under that player's name."""
    try:
        tracks = games(run)
        with open(os.path.join(run, "run.json"), encoding="utf-8"):
            pass
        owner, species = {}, {}
        for side, address in (("alpha", "1"), ("beta", "2")):
            if address not in tracks:
                continue
            for path in glob.glob(os.path.join(run, side + "*.tsv")):
                for number, name in names_of(path):
                    if name.lower() == side:
                        owner[number] = address
        if os.path.exists(os.path.join(run, "wire.tsv")):
            species = read_run(run)[2]
    except (OSError, ValueError, KeyError, struct.error, IndexError) as error:
        return run, "unreadable: %s" % type(error).__name__, None, None, []
    samples = []
    for viewer, ships in tracks.items():
        for number, seen in ships.items():
            who = owner.get(number)
            if who is None or who == viewer or number not in tracks[who]:
                continue
            for t, at, alive in zip(seen.t, seen.at, seen.alive):
                got = alive and compared(tracks, who, number, t, at)
                if got:
                    samples.append((viewer, species.get(number, 0)) + got)
    return run, "judged" if samples else "no ship of one game on the other's", 0.0, 0.0, \
        samples


def names_of(path):
    """(number, name) of every ship a game listed."""
    out = set()
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        if head[:1] == ["wall_ms"]:
            for line in f:
                field = line.split("\t")
                if len(field) > 4 and field[2] == "ship":
                    out.add((int(field[3], 16), field[4]))
    return out


def judge(run):
    """[(viewer, species, doing, miss, along, speed)] of one run, and why not."""
    try:
        tracks, owner, species, updates = read_run(run)
    except (OSError, ValueError, KeyError, struct.error, IndexError) as error:
        return run, "unreadable: %s" % type(error).__name__, None, None, []
    shift, miss, count = control_shift(tracks, owner, updates)
    if shift is None:
        return run, "too few reports of a moving ship", None, None, []
    if miss > CONTROL:
        return run, "the control misses", shift, miss, []
    base, samples = {}, []
    for when, way, viewer, number, (absolute, offset) in updates:
        if way != "S>C":
            continue
        if absolute:
            base[viewer, number] = absolute
        if not (absolute or offset) or (viewer, number) not in base:
            continue
        who = owner.get(number)
        if who is None or who == viewer:
            continue
        if number not in tracks[who]:
            continue
        told = absolute or tuple(b + o for b, o in zip(base[viewer, number], offset))
        got = compared(tracks, who, number, when - shift, told)
        if got:
            samples.append((viewer, species.get(number, 0)) + got)
    return run, "judged", shift, miss, samples


def server_of(run):
    try:
        with open(os.path.join(run, "run.json"), encoding="utf-8") as f:
            about = json.load(f)
    except (OSError, ValueError):
        about = {}
    name = os.path.basename(run)
    server = about.get("server") or ("ours" if "-ours" in name else
                                     "stock" if "-stock" in name else "?")
    scene = (about.get("scene") or name).split(" ")[0]
    return server, scene, about.get("speed") or 1, about.get("link")


def line(values):
    return "%6d  %6.2f  %6.2f  %6.2f" % (len(values), percent_of(values, 0.5),
                                         percent_of(values, 0.95), max(values))


CELL = 20               # samples a server needs for a motion, scene and species to be matched


def matched(used, about):
    """{doing: (cells, {server: [(miss, weight)]})}: like held against like. A cell, one
    motion of one species in one scene, counts as much on both servers."""
    cells = collections.defaultdict(lambda: {"stock": [], "ours": []})
    for run, _, _, samples in used:
        server, scene = about[run][0], about[run][1]
        for _, kind, doing, miss, _, _ in samples:
            if doing != "at rest" and server in ("stock", "ours"):
                cells[doing, scene, kind][server].append(miss)
    out = {}
    for (doing, _, _), by in cells.items():
        least = min(len(v) for v in by.values())
        if least < CELL:
            continue
        count, pooled = out.setdefault(doing, [0, {"stock": [], "ours": []}])
        out[doing][0] += 1
        for server, values in by.items():
            pooled[server] += [(x, least / len(values)) for x in values]
    return out


def weighted(pairs, share):
    """The least value with that share of the weight at or below it. A share met exactly
    must not tip over by the rounding of the sum: equal halves give the lower value."""
    total, sofar = math.fsum(w for _, w in pairs), 0.0
    for value, weight in sorted(pairs):
        sofar += weight
        if sofar >= (share - 1e-9) * total:
            return value
    return max(v for v, _ in pairs)


DRAWS = 200             # resamplings of the original's runs for its own spread
SHARES = (0.5, 0.95)    # graded; the worst is not


def limits(used, about, draws=DRAWS):
    """{doing: (median, 95%)}: how far out the original's own runs put these figures.
    Its runs are drawn again with replacement; the limit is the figure that 97.5 of 100
    drawings stay under. The same cells and weights as matched(): a run is only drawn in
    place of one that feeds the same cells, so no drawing loses a cell or its weight."""
    cells = collections.defaultdict(lambda: {"stock": collections.defaultdict(list),
                                             "ours": []})
    for run, _, _, samples in used:
        server, scene = about[run][0], about[run][1]
        for _, kind, doing, miss, _, _ in samples:
            if doing != "at rest" and server == "stock":
                cells[doing, scene, kind]["stock"][run].append(miss)
            elif doing != "at rest" and server == "ours":
                cells[doing, scene, kind]["ours"].append(miss)
    by_doing = collections.defaultdict(list)
    for (doing, _, _), by in cells.items():
        least = min(sum(map(len, by["stock"].values())), len(by["ours"]))
        if least >= CELL:
            by_doing[doing].append((least, by["stock"]))
    dice = random.Random(1)
    out = {}
    for doing, mine in sorted(by_doing.items()):
        flat = sorted((v, c, r) for c, (_, stock) in enumerate(mine)
                      for r, values in stock.items() for v in values)
        feeds = collections.defaultdict(list)
        for c, (_, stock) in enumerate(mine):
            for r in stock:
                feeds[r].append(c)
        alike = collections.defaultdict(list)
        for r in sorted(feeds):
            alike[tuple(feeds[r])].append(r)
        seen = [[] for _ in SHARES]
        for _ in range(draws):
            times = collections.Counter()
            for _, runs in sorted(alike.items()):
                times.update(dice.choices(runs, k=len(runs)))
            size = [sum(times[r] * len(v) for r, v in stock.items()) for _, stock in mine]
            weight = [least / n if n else 0.0 for (least, _), n in zip(mine, size)]
            total = math.fsum(w * n for w, n in zip(weight, size))
            sofar, at = 0.0, 0
            for v, c, r in flat:
                sofar += weight[c] * times[r]
                while at < len(SHARES) and sofar >= (SHARES[at] - 1e-9) * total and total:
                    seen[at].append(v)
                    at += 1
                if at == len(SHARES):
                    break
        out[doing] = tuple(percent_of(x, 0.975) for x in seen)
    return out


def verdict(ours, limit):
    """Ours may not be farther off than the original's runs themselves reach. Closer
    than the original is no fault of what this check asks."""
    return "MATCHED" if all(o <= x + 1e-9 for o, x in zip(ours, limit)) else "DIFFERENT"


def once(runs):
    """Each folder once, however often and however it was named."""
    return list({os.path.normcase(os.path.realpath(r)): r for r in runs}.values())


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", nargs="*")
    ap.add_argument("--screen", action="store_true",
                    help="the watchers' screens, not what the server sent")
    ap.add_argument("--list", metavar="FILE", help="runs, one folder a line")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--tsv", metavar="FILE", help="every sample, to look into")
    a = ap.parse_args()
    runs = [r.rstrip("/\\") for r in a.run]
    if a.list:
        with open(a.list, encoding="utf-8") as f:
            runs += [x.strip() for x in f if x.strip()]
    runs = once(runs)
    with multiprocessing.Pool(a.jobs) as pool:
        judged = pool.map(judge_screen if a.screen else judge, runs, chunksize=1)

    about = {r: server_of(r) for r in runs}
    why = collections.Counter((about[r][0], w) for r, w, _, _, _ in judged)
    print("runs:", ", ".join("%s %s %d" % (s, w, n) for (s, w), n in sorted(why.items())))
    # Only scenes judged on both servers, and no run with a slowed line or clock, so both
    # columns hold the same flying.
    used = [(r, shift, miss, samples) for r, w, shift, miss, samples in judged
            if w == "judged" and samples and about[r][2] == 1 and not about[r][3]]
    scenes = [{about[r][1] for r, _, _, _ in used if about[r][0] == s}
              for s in ("stock", "ours")]
    both = scenes[0] & scenes[1]
    used = [x for x in used if about[x[0]][1] in both]
    print("scenes flown on both:", len(both), " ".join(sorted(both)))
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8", newline="\n") as f:
            for r, _, _, samples in used:
                for viewer, kind, doing, miss, along, speed in samples:
                    f.write("%s\t%s\t%s\t%s\t%d\t%s\t%.3f\t%.3f\t%.2f\n" % (
                        about[r][0], r, about[r][1], viewer, kind, doing, miss, along,
                        speed))
    for server in ("stock", "ours"):
        mine = [x for x in used if about[x[0]][0] == server]
        if not mine:
            continue
        print("\n%s: %d runs; control median %.3f units, clock shift median %+.2f s" % (
            server, len(mine), percent_of([x[2] for x in mine], 0.5),
            percent_of([x[1] for x in mine], 0.5)))
        groups = collections.defaultdict(list)
        for _, _, _, samples in mine:
            for _, kind, doing, miss, along, speed in samples:
                groups["all"].append(miss)
                groups[doing].append(miss)
                groups["species %2d %s" % (kind, doing)].append(miss)
                if speed > MOVING and doing != "contact":
                    groups["behind, seconds"].append(along / speed)
        print("%-32s %6s  %6s  %6s  %6s" % ("", "n", "median", "95%", "worst"))
        for name in sorted(groups):
            if len(groups[name]) >= 30:
                print("%-32s %s" % (name, line(groups[name])))
    print("\nmatched by motion, scene and species; median / 95% / worst")
    print("%-18s %5s  %-24s %-24s %-14s %s" % ("", "cells", "stock", "ours", "limit",
                                                "verdict"))
    limit = limits(used, about)
    for doing, (count, pooled) in sorted(matched(used, about).items()):
        ours = tuple(weighted(pooled["ours"], s) for s in SHARES)
        print("%-18s %5d  %-24s %-24s %-14s %s" % ((doing, count) + tuple(
            "%.2f / %.2f / %.2f" % (weighted(pooled[s], 0.5), weighted(pooled[s], 0.95),
                                    max(v for v, _ in pooled[s]))
            for s in ("stock", "ours")) + ("%.2f / %.2f" % limit[doing],
                                           verdict(ours, limit[doing]))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
