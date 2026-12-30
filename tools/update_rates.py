#!/usr/bin/env python3
"""How often is each player told where a ship is, by how far off it is (VIEW-01, VIEW-02)?

    python tools/update_rates.py RUN...
    python tools/update_rates.py --steps RUN...     step by step: Alpha, about Beta's ship

A RUN is a lab run recorded with --tap (wire.tsv) or with the games' own packet logs
(--switch packet-log), with the pilot's logs beside it. For
every state update the server sent, the time since its last one to the same player about
the same ship is filed under how far that ship then was from the player's own, taken from
the logs. Folders that hold runs are searched. The original's runs and ours are told apart
by their names.
"""
import bisect
import collections
import json
import math
import os
import re
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wire_view                                            # noqa: E402
import world_check                                          # noqa: E402

UPDATE = 0x1C
PLAYERS = {"127.0.0.1": "Alpha", "127.0.0.2": "Beta", "127.0.0.3": "Gamma"}
GAMES = {"alpha": "127.0.0.1", "beta": "127.0.0.2", "gamma": "127.0.0.3"}
CAPTURE = re.compile(r"(alpha|beta|gamma)(\d*)\.packets\.trace$")     # a number: joined again
BANDS = (170, 228, 343)         # where the original tells less often
NEAR_EDGE = 5.0                 # samples this close to an edge are left out
QUIET = 3.0                     # a longer gap is a ship that was not there


def band(distance):
    if any(abs(distance - edge) < NEAR_EDGE for edge in BANDS):
        return None
    return sum(distance > edge for edge in BANDS)


NAMES = (f"under {BANDS[0]}", f"{BANDS[0]} to {BANDS[1]}", f"{BANDS[1]} to {BANDS[2]}",
         f"over {BANDS[2]}")


class Places:
    """Where a ship was, from what one game said."""

    def __init__(self, samples):
        self.times = [s.t for s in samples]
        self.samples = samples

    def nearest(self, t):
        i = bisect.bisect_left(self.times, t)
        near = [s for s in self.samples[max(0, i - 1):i + 1] if abs(s.t - t) <= 1.5]
        return min(near, key=lambda s: abs(s.t - t)) if near else None

    def at(self, t):
        sample = self.nearest(t)
        return sample and sample.at


def from_games(run):
    """The tap's lines, made from the packet logs of the players' games: when each game
    sent or read a packet, instead of when it passed between them."""
    lines = []
    for name in sorted(os.listdir(run)):
        capture = CAPTURE.match(name)
        if not capture:
            continue
        # each connection by an address of its own, as a tap would give it
        player = f"{GAMES[capture[1]]}:{int(capture[2] or 1)}"
        path = os.path.join(run, name)
        with open(path, encoding="ascii") as f:
            rows = [row for row in (line.split() for line in f)
                    if len(row) == 6 and not row[3].startswith("255.")]
        to = collections.Counter(row[3] for row in rows if row[2] == ">")
        if not to:
            continue
        server = to.most_common(1)[0][0]
        lines += [(int(t) / 1e6, "C>S" if way == ">" else "S>C", player, data)
                  for t, _, way, address, _, data in rows if address == server]
    return [f"{t:.6f}\t{way}\t{player}\t{data}" for t, way, player, data in sorted(lines)]


def told(run):
    """Every message of one run, as wire_view.messages gives them."""
    tap = os.path.join(run, "wire.tsv")
    if os.path.exists(tap):
        return wire_view.messages(tap)
    try:
        with open(os.path.join(run, "run.json"), encoding="utf-8") as f:
            speed = json.load(f).get("speed")
    except FileNotFoundError:
        speed = None
    if speed not in (None, 1):
        raise ValueError("flown accelerated: its packet logs tell the wall's time and the rest "
                         "the game's, so only a tap says when")
    return wire_view.decoded(from_games(run))


def intervals(run):
    """{(whose, band): [seconds]} of one run; whose: "own" or "other" ship."""
    views = world_check.views_of(run)
    own = collections.defaultdict(list)         # player -> (sample, number) of the own ship
    ships = collections.defaultdict(list)       # number -> samples by the owner
    for view in views.values():
        for (number, name), samples in view.ships.items():
            if view.player == name:
                own[name] += [(s, number) for s in samples if not s.dead]
                ships[number] += samples
    numbers = {id(s): number for v in own.values() for s, number in v}
    own = {k: Places(sorted((s for s, _ in v), key=lambda s: s.t)) for k, v in own.items()}
    ships = {k: Places(sorted(v, key=lambda s: s.t)) for k, v in ships.items()}
    out, last = collections.defaultdict(list), {}
    for t, way, host, _, body in told(run):
        if way != "S>C" or len(body) < 5 or body[0] != UPDATE:
            continue
        number = wire_view.ship_of(body) & 0xFFFFFFFF
        player = PLAYERS.get(host)
        before, last[player, number] = last.get((player, number)), t
        if before is None or t - before > QUIET or number not in ships or player not in own:
            continue
        there, mine_then = ships[number].at(t), own[player].nearest(t)
        if there is None or mine_then is None:
            continue
        here = mine_then.at
        mine = numbers[id(mine_then)] == number
        which = 0 if mine else band(math.dist(there, here))
        if which is not None:
            out["own" if mine else "other", which].append(t - before)
    return out


def by_step(run, viewer="Alpha", about="Beta", settle=1.5):
    """[(what the step did, how many updates, median seconds or None)]: the updates the
    viewer got about the other's ship in each step of a scene, once it had settled."""
    views = world_check.views_of(run)
    numbers = {number for view in views.values() if view.player == about
               for number, name in view.ships if name == about}
    host = next(a for a, name in PLAYERS.items() if name == viewer)
    # by ship: after a respawn a wreck and its successor bear one name, and the time
    # from one's update to the other's is no gap of either
    ships = collections.defaultdict(list)
    for t, way, at, _, body in told(run):
        if way == "S>C" and at == host and len(body) >= 5 and body[0] == UPDATE \
                and wire_view.ship_of(body) & 0xFFFFFFFF in numbers:
            ships[wire_view.ship_of(body) & 0xFFFFFFFF].append(t)
    with open(os.path.join(run, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    out = []
    for step in steps:
        # "watched": when the action had been answered; "began" is before it was ordered
        start = step.get("watched") or step["began"]
        inside = [[t for t in times if start + settle <= t < step["ended"]]
                  for times in ships.values()]
        gaps = [b - a for times in inside for a, b in zip(times, times[1:])]
        out.append((step["what"], sum(map(len, inside)),
                    statistics.median(gaps) if gaps else None))
    return out


def main(paths):
    if paths[:1] == ["--steps"]:
        for run in paths[1:]:
            print(os.path.basename(run.rstrip("/\\")))
            for do, count, median in by_step(run):
                print(f"  {do:24} {count:4} updates  median "
                      f"{'-' if median is None else round(1000 * median)} ms")
        return 0
    total = collections.defaultdict(list)
    for path in paths:
        for folder, below, files in os.walk(path):
            below.sort()
            server = "stock" if "-stock" in folder else "ours" if "-ours" in folder else None
            recorded = "wire.tsv" in files or any(f.endswith(".packets.trace") for f in files)
            if not recorded or not server:
                continue
            try:
                found = intervals(folder)
            except (OSError, ValueError) as error:
                print(f"{folder}: {error}", file=sys.stderr)
                continue
            for key, values in found.items():
                total[(*key, server)] += values
    print(f"{'ship':6} {'distance':12} {'server':6} {'updates':>8} {'median':>7} {'mean':>7} ms")
    for (whose, which, server), values in sorted(total.items()):
        print(f"{whose:6} {NAMES[which] if whose == 'other' else '-':12} {server:6} "
              f"{len(values):8} {1000 * statistics.median(values):7.0f} "
              f"{1000 * statistics.fmean(values):7.0f}")
    return 0 if total else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
