#!/usr/bin/env python3
"""Did everybody in a recorded run see the same world, all the time?

    python tools/world_check.py RUN... [--all] [--json FILE] [--tsv FILE]

A RUN is a folder of one run of the lab (stock_controls.py and the like): the pilot's
log of every game (alpha.log, beta.log, ...; server.log when the original hosted) and,
of our server or a bot, its track (server.tsv, beta.tsv). A folder that holds runs is
searched. Nothing is written into a run.

What is held against what:

- Where a ship is, how fast it goes and which way it faces: against the game that flies
  it (the player's own, or the bot's track).
- Hull, shields and systems: against the host (the original's own log, or our track).
- Which ships there are: every game against the game that flies them and the host.

A game shows the others late and every game writes only about once a second, so what a
game shows at a moment is held against everything the other said from LAG seconds before
to LEAD seconds after. A disagreement is a stretch of samples outside the allowance.
"""
import argparse
import bisect
import collections
import json
import math
import multiprocessing
import os
import re
import sys

LAG, LEAD = 2.0, 0.7        # seconds the other's words may be older or newer
GAP = 3.0                   # seconds; further apart, two samples say nothing about between
EDGE = 3.0                  # seconds at a ship's beginning and end in which it may be missing
SAME_CYCLE = 0.05           # seconds; lines this close were written in one go
# How many systems the pilot lists for a ship of each type flown in the scenes, measured
# from the recordings (types 3 and 5 to 8 from every one of some 300,000 samples, 1, 2 and
# 4 from a roster run; the rest counted in our serialization.json, which agrees on those).
WHOLE = {1: 31, 2: 29, 3: 34, 4: 31, 5: 33, 6: 16, 7: 24, 8: 26, 9: 19, 10: 17, 11: 23,
         12: 29, 13: 24, 14: 23, 15: 15, 16: 12}
FACES = 6
PART_LINES_LOST = 0.02      # of a record's samples may lack them: a log cut mid-write
FRESH_ROW = 3.0             # seconds; older, a game is no longer listing ships
SLACK = 1.5                 # seconds; how late a game may be with a death or a new ship
COVER = 5.0                 # seconds a record may be silent while ships are listed
STALE_AFTER = 5.0           # seconds a ship may stay listed live after it has ended
# What may differ, and for how long before it is told of. From the original's own runs,
# see docs/validation/world-consistency.md.
ALLOWED = {"place": 10.0, "speed": 3.0, "facing": 30.0, "hull": 3.0, "shields": 12.0,
           "systems": 12.0}
AT_LEAST = {"place": 2.0, "speed": 3.0, "facing": 3.0, "hull": 3.0, "shields": 4.0,
            "systems": 4.0, "missing": 3.0, "leftover": 3.0, "twice": 3.0, "clash": 0.0}
FAR = 40.0                  # units; told of however short

CLIENT = re.compile(r"(?P<name>[a-z]+?)(?P<nr>\d*)\.(log|tsv)$")
NOT_CLIENTS = ("server", "sent", "messages", "wire", "bots")


class Sample:
    __slots__ = ("t", "at", "speed", "face", "hull", "shields", "systems", "dead", "name",
                 "player", "cycle")

    def __init__(self, t, at, speed, face, hull, shields, systems, dead, name, player):
        self.t, self.at, self.speed, self.face = t, at, speed, face
        self.hull, self.shields, self.systems = hull, shields, systems
        self.dead, self.name, self.player = dead, name, player


class View:
    """What one game, server or bot said it saw."""

    def __init__(self, name, player, host):
        self.name, self.player, self.host = name, player, host
        self.ships = collections.defaultdict(list)     # (number, name) -> [Sample]
        self.cycles = []            # the times at which it said what ships there are
        self.over = []              # the times at which it said the round was over

    def done(self):
        for samples in self.ships.values():
            samples.sort(key=lambda s: s.t)
        every = sorted((s for samples in self.ships.values() for s in samples),
                       key=lambda s: s.t)
        self.cycles = []
        for s in every:
            if not self.cycles or s.t - self.cycles[-1] > SAME_CYCLE:
                self.cycles.append(s.t)
            s.cycle = self.cycles[-1]
        return self


def percent(text):
    if text in ("*", "100"):
        return 100.0
    try:
        return float(text)
    except ValueError:
        return None


def percents(text, between=","):
    return [percent(x) for x in text.split(between) if x != ""]


def systems_of(parts):
    return [x for group in parts for x in percents(group)]


def known_as(name):
    """The game renames a wreck "NAME - D1" when its player has a new ship."""
    return re.sub(r" - D\d+$", "", name)


def read_log(path, view):
    """The pilot's own lines: the fullest account a game gives."""
    waiting = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            if not line.endswith("\n"):
                break
            field = line[:-1].split("\t")
            if len(field) < 3:
                continue
            kind = field[2]
            if kind == "state" and len(field) > 3 and field[3] == "round over":
                try:
                    view.over.append(float(field[1]))
                except ValueError:
                    pass
            if kind == "ship" and len(field) >= 16:
                try:
                    t = float(field[1])
                    number = int(field[4]) & 0xFFFFFFFF
                    at = tuple(float(x) for x in field[6:9])
                    speed = math.sqrt(sum(float(x) ** 2 for x in field[9:12]))
                    face = tuple(float(x) for x in field[15].split()) if len(field) > 15 else None
                except ValueError:
                    continue
                sample = Sample(t, at, speed, face, percent(field[12]), percents(field[13]),
                                None, field[14] != "0", field[3], field[5])
                view.ships[number, known_as(field[3])].append(sample)
                waiting[number] = (sample, [])
            elif kind == "parts" and len(field) >= 6:
                try:
                    number = int(field[3]) & 0xFFFFFFFF
                except ValueError:
                    continue
                if number in waiting:
                    sample, parts = waiting[number]
                    parts += [p for p in field[5].split("|") if p]
                    if field[4] == "1":
                        sample.systems = systems_of(parts)
                        del waiting[number]


def read_track(path, view):
    """A track of our server or a bot (include/openbc/track.h)."""
    with open(path, encoding="utf-8", errors="replace") as f:
        next(f, None)
        gone = set()
        for line in f:
            field = line.rstrip("\n").split("\t")
            if len(field) < 14 or field[2] not in ("ship", "spawn", "death"):
                continue
            try:
                t = int(field[0]) / 1000.0
                number = int(field[3], 16)
                at = tuple(float(x) for x in field[6:9])
                speed = float(field[9])
            except ValueError:
                continue
            if field[2] == "death":
                gone.add(number)
            elif field[2] == "spawn":
                gone.discard(number)            # the number is used again
            systems = systems_of(field[12].split("|")) if field[12] != "-" else None
            view.ships[number, known_as(field[4])].append(
                Sample(t, at, speed, None, percent(field[10]), percents(field[11]),
                       systems, number in gone, field[4], None))


def views_of(folder):
    """The views of one run: {name: View}."""
    files = set(os.listdir(folder))
    views = {}
    stems = {f.rsplit(".", 1)[0] for f in files if f.endswith((".log", ".tsv"))}
    for stem in sorted(stems):
        host = stem == "server"
        match = CLIENT.match(stem + ".log")
        if not host and (not match or match["name"] in NOT_CLIENTS):
            continue
        player = None if host else match["name"].capitalize()
        view = View(stem, player, host)
        if stem + ".log" in files:
            read_log(os.path.join(folder, stem + ".log"), view)
        if not view.ships and stem + ".tsv" in files:
            read_track(os.path.join(folder, stem + ".tsv"), view)
        if view.ships:
            views[stem] = view.done()
    return views


def between(samples, start, end):
    """The samples from start to end. They are in order of time."""
    low, high = 0, len(samples)
    while low < high:
        middle = (low + high) // 2
        if samples[middle].t < start:
            low = middle + 1
        else:
            high = middle
    found = []
    while low < len(samples) and samples[low].t <= end:
        found.append(samples[low])
        low += 1
    before = low - len(found) - 1
    return (samples[before] if before >= 0 else None), found, \
        (samples[low] if low < len(samples) else None)


def around(samples, t):
    """What the other said from t - LAG to t + LEAD, the ends filled in from the samples
    on either side. Empty if it said nothing near t."""
    start, end = t - LAG, t + LEAD
    before, found, after = between(samples, start, end)
    out = list(found)
    first = found[0] if found else after
    if before is not None and first is not None and first.t - before.t <= GAP:
        out.insert(0, part_way(before, first, (start - before.t) / (first.t - before.t)))
    last = found[-1] if found else before
    if after is not None and last is not None and after.t - last.t <= GAP:
        out.append(part_way(last, after, (end - last.t) / (after.t - last.t)))
    return out


def part_way(a, b, f):
    f = min(1.0, max(0.0, f))

    def mix(x, y):
        return None if x is None or y is None else x + (y - x) * f

    def mixes(x, y):
        return None if x is None or y is None else [mix(p, q) for p, q in zip(x, y)]
    face = mixes(a.face, b.face)
    return Sample(mix(a.t, b.t), tuple(mixes(a.at, b.at)), mix(a.speed, b.speed), face,
                  mix(a.hull, b.hull), mixes(a.shields, b.shields),
                  mixes(a.systems, b.systems), a.dead if f < 1.0 else b.dead, a.name,
                  a.player)


def to_path(p, samples):
    """How far a point is from the way through these samples."""
    best = min(math.dist(p, s.at) for s in samples)
    for a, b in zip(samples, samples[1:]):
        way = [y - x for x, y in zip(a.at, b.at)]
        length = sum(x * x for x in way)
        if length:
            f = sum((p[i] - a.at[i]) * way[i] for i in range(3)) / length
            if 0.0 < f < 1.0:
                best = min(best, math.dist(p, [a.at[i] + way[i] * f for i in range(3)]))
    return best


def angle(a, b):
    la, lb = math.hypot(*a), math.hypot(*b)
    if not la or not lb:
        return 0.0
    cos = sum(x * y for x, y in zip(a, b)) / (la * lb)
    return math.degrees(math.acos(max(-1.0, min(1.0, cos))))


def outside(value, others):
    """How far a number is outside what the other said."""
    others = [x for x in others if x is not None]
    if value is None or not others:
        return None
    return max(0.0, min(others) - value, value - max(others))


def differences(mine, others, quantity):
    """One sample held against what the other said around that time; None: no telling."""
    if quantity == "place":
        return to_path(mine.at, others)
    if quantity == "speed":
        return outside(mine.speed, [s.speed for s in others])
    if quantity == "facing":
        faces = [s.face for s in others if s.face]
        if not mine.face or not faces:
            return None
        between_them = [[(x + y) / 2 for x, y in zip(a, b)] for a, b in zip(faces, faces[1:])]
        return min(angle(mine.face, f) for f in faces + between_them)
    if quantity == "hull":
        return outside(mine.hull, [s.hull for s in others])
    values = getattr(mine, quantity)
    theirs = [getattr(s, quantity) for s in others if getattr(s, quantity)]
    if not values or not theirs:
        return None
    worst = None
    for i, value in enumerate(values):
        off = outside(value, [t[i] for t in theirs if i < len(t)])
        if off is not None and (worst is None or off > worst):
            worst = off
    return worst


class Episode:
    def __init__(self, quantity, ship, name, seer, against, start):
        self.quantity, self.ship, self.name = quantity, ship, name
        self.seer, self.against = seer, against
        self.start = self.end = start
        self.worst, self.worst_at, self.samples = 0.0, start, 0
        self.until_the_end = False

    def add(self, t, amount):
        self.end = t
        self.samples += 1
        if amount >= self.worst:
            self.worst, self.worst_at = amount, t

    def as_dict(self, t0):
        return {"quantity": self.quantity, "ship": f"0x{self.ship:08X}", "name": self.name,
                "seer": self.seer, "against": self.against,
                "start": round(self.start - t0, 2), "seconds": round(self.end - self.start, 2),
                "worst": round(self.worst, 2), "worst_at": round(self.worst_at - t0, 2),
                "samples": self.samples, "until_the_end": self.until_the_end}


class Stretches:
    """Makes episodes of the samples that are outside what is allowed."""

    def __init__(self, found):
        self.found, self.open = found, {}

    def sample(self, key, t, amount, allowed, make):
        episode = self.open.get(key)
        if episode is not None and t - episode.end > GAP:
            self.close(key)
            episode = None
        if amount is None:
            return
        if amount > allowed:
            if episode is None:
                episode = self.open[key] = make(t)
            episode.add(t, amount)
        elif episode is not None:
            self.close(key)

    def close(self, key, still=False):
        episode = self.open.pop(key, None)
        if episode is None:
            return
        episode.until_the_end = still
        long_enough = episode.end - episode.start >= AT_LEAST[episode.quantity]
        if long_enough or (episode.quantity == "place" and episode.worst > FAR):
            self.found.append(episode)

    def close_all(self):
        for key in list(self.open):
            self.close(key, True)


def owners(views):
    """{ship: the views that fly it, one after another}. A ship is a number and a name,
    and comes again when its player leaves and joins anew."""
    out = {}
    for ship in {ship for view in views.values() for ship in view.ships}:
        flown = [(v.ships[ship][0].t, v.name) for v in views.values()
                 if v.player == ship[1] and ship in v.ships]
        out[ship] = [views[v] for _, v in sorted(flown)]
    return out


def stretches_of(times):
    """[(first, last)] of the stretches without a break in these times."""
    out = []
    for t in sorted(times):
        if out and t - out[-1][1] <= GAP:
            out[-1][1] = t
        else:
            out.append([t, t])
    return out


def clashes(views, found):
    """One number for two ships at the same time: a game shows only one of them under it,
    and what is sent about the number cannot say which is meant. One after the other is
    how numbers are used again, and is not this. One game hears of that later than
    another, so what two games say has to overlap for longer than LAG."""
    spans = collections.defaultdict(list)       # number -> (first, last, name, view)
    for view in views.values():
        for (number, name), samples in view.ships.items():
            times = [s.t for s in samples if not s.dead]
            spans[number] += [(first, last, name, view.name)
                              for first, last in stretches_of(times)]
    both = collections.defaultdict(list)        # (number, names) -> (start, end, views)
    for number, listed in spans.items():
        listed.sort()
        for i, (first, last, name, seer) in enumerate(listed):
            for later, until, other, second in listed[i + 1:]:
                end = min(last, until)
                if other != name and later <= end and (seer == second or end - later > LAG):
                    both[number, f"{name} and {other}"].append((later, end, second, seer))
    for (number, names), overlaps in both.items():
        overlaps.sort()
        episode = None
        for start, end, seer, against in overlaps:
            if episode is None or start > episode.end + GAP:
                episode = Episode("clash", number, names, seer, against, start)
                episode.add(start, 1.0)
                found.append(episode)
            if end > episode.end:
                episode.add(end, 1.0)


def check(views):
    """The episodes of one run and what was looked at."""
    found, looked = [], collections.Counter()
    stretches = Stretches(found)
    host = views.get("server")
    owner_of = owners(views)
    every = [s.t for v in views.values() for samples in v.ships.values() for s in samples]
    if not every:
        return found, looked, 0.0
    for ship, flyers in sorted(owner_of.items()):
        number, name = ship
        owner = joined(flyers, ship) if flyers else None
        for view in views.values():
            samples = view.ships.get(ship, [])
            for quantities, reference in ((("place", "speed", "facing"), owner or host),
                                          (("hull", "shields", "systems"), host)):
                if (reference is None or reference is view or ship not in reference.ships
                        or reference is owner and view in flyers):
                    continue
                said = reference.ships[ship]
                for mine in samples:
                    others = around(said, mine.t)
                    if not others:
                        continue
                    # A wreck burns, drifts and goes on every machine by itself.
                    if mine.dead or all(s.dead for s in others):
                        continue
                    for quantity in quantities:
                        amount = differences(mine, others, quantity)
                        if amount is None:
                            continue
                        looked[quantity] += 1
                        stretches.sample((quantity, ship, view.name), mine.t, amount,
                                         ALLOWED[quantity],
                                         lambda t, q=quantity, r=reference.name:
                                         Episode(q, number, name, view.name, r, t))
        lives = flyers or ([host] if host else [])
        for i, reference in enumerate(lives):
            after = lives[i + 1].ships[ship][0].t if i + 1 < len(lives) else math.inf
            presence(views, ship, reference, after, stretches, looked)
    twice(views, stretches)
    clashes(views, found)
    stretches.close_all()
    found.sort(key=lambda e: (e.start, e.quantity))
    return found, looked, min(every)


def joined(flyers, ship):
    """What all the games that flew a number said, as if one."""
    if len(flyers) == 1:
        return flyers[0]
    view = View("+".join(v.name for v in flyers), flyers[0].player, False)
    view.ships[ship] = sorted((s for v in flyers for s in v.ships[ship]),
                                key=lambda s: s.t)
    view.cycles = sorted({t for v in flyers for t in v.cycles})
    return view


def presence(views, ship, reference, after, stretches, looked):
    number, name = ship
    """A ship that a game never hears of, and one it keeps after it has ended."""
    if ship not in reference.ships:
        return
    live = [s for s in reference.ships[ship] if not s.dead]
    if not live:
        return
    born, ended = live[0].t, live[-1].t
    for view in views.values():
        if view is reference:
            continue
        mine = view.ships.get(ship, [])
        times = {s.cycle for s in mine}
        for t in view.cycles:
            if born + EDGE < t < ended - EDGE:
                looked["missing"] += 1
                stretches.sample(("missing", ship, view.name), t,
                                 0.0 if t in times else 1.0, 0.5,
                                 lambda s: Episode("missing", number, name, view.name,
                                                   reference.name, s))
        for s in mine:
            # Only while the reference still lists ships: at the end of a round and
            # out of the game it lists none, and then says nothing about this one.
            if ended + STALE_AFTER < s.t < after and listing(reference, s.t):
                looked["leftover"] += 1
                stretches.sample(("leftover", ship, view.name), s.t,
                                 0.0 if s.dead else 1.0, 0.5,
                                 lambda t: Episode("leftover", number, name, view.name,
                                                   reference.name, t))


def listing(view, t):
    """Did the view list any ship around then?"""
    i = bisect.bisect_left(view.cycles, t - GAP)
    return i < len(view.cycles) and view.cycles[i] <= t + GAP


def twice(views, stretches):
    """Two live ships of one player on one screen."""
    for view in views.values():
        at = collections.defaultdict(list)          # (time, player) -> numbers
        for (number, _), samples in view.ships.items():
            for s in samples:
                if not s.dead and s.player not in (None, "0"):
                    at[s.cycle, s.player].append((number, s.name))
        players = {player for _, player in at}
        for player in players:
            for t in view.cycles:
                ships = sorted(at.get((t, player), []))
                newest = ships[-1] if ships else (0, "")
                stretches.sample(("twice", player, view.name), t,
                                 float(len(ships) > 1), 0.5,
                                 lambda s: Episode("twice", newest[0], newest[1], view.name,
                                                   view.name, s))


def blind(looked):
    """What was never held against anything. Two games that lack the same thing agree
    perfectly, so a run is only clean as far as it was looked at."""
    return [q for q in (*ALLOWED, "missing") if not looked[q]]


# What the grader holds ours to. Facing is left out: the original shows turns late by
# seconds, and how long differs from run to run.
GRADED = ("place", "speed", "hull", "shields", "systems", "missing", "leftover", "twice",
          "clash")
# How much longer than the longest on the original a disagreement of ours may last.
LONGER, AND = 1.5, 3.0


def listed_then(step):
    """Was any game listing ships when the step ended?"""
    return any(ship.get("at") is not None and (ship.get("age") or 0.0) < FRESH_ROW
               and ship.get("dead") != "1"
               for screen in step.values() if isinstance(screen, dict)
               for ship in screen.get("ships", {}).values())


def steps_of(folder):
    """The steps of a run, or None."""
    try:
        with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def untimed(folder):
    """Is it from before the steps said when they were?"""
    steps = steps_of(folder)
    return bool(steps) and not any("began" in s for s in steps)


def nothing_to_list(a, b, seen):
    """Did the games, recording then, show no living ship from a to b? A host's record
    lists no wrecks, so it says nothing while everybody is dead."""
    inside = [alive for t, alive in seen if a + SLACK < t < b - SLACK]
    return bool(inside) and not any(inside)


def silences(name, marks, seen):
    """The stretches in which a record says nothing and ought to."""
    return [(a, b) for a, b in zip(marks, marks[1:])
            if b - a > COVER and not (name == "server" and nothing_to_list(a, b, seen))]


def behind_the_others(folder, said, seen, there):
    """For a run whose steps have no times: a record may not stop, or fall silent, while
    another still says there is a ship. What all of them lack is not found. seen: the
    (time, alive) of every ship in every game."""
    out = []
    end = max((t[-1] for t in said.values() if t), default=0.0)
    for name, mine in said.items():
        if not mine:
            out.append(f"the record of {name} is empty in {folder}")
            continue
        others = sorted(t for other, times in said.items() if other != name for t in times)
        at_the_end = name == "server" or name.capitalize() in there[-1]
        for a, b in silences(name, [*mine, end] if at_the_end else mine, seen):
            i = bisect.bisect_right(others, a + FRESH_ROW)
            if i < len(others) and others[i] < b - FRESH_ROW:
                out.append(f"the record of {name} is silent while others are not, "
                           f"in {folder}")
                break
    return out


def cut_short(name, i, since, ended, said, seen, over):
    """A step at whose end no ship lives any more, if one did during it: the record has to
    speak for as long as one did. None if it does. over: when games said the round was."""
    alive = [t for t, living in seen if living and since < t <= ended]
    ends = [t for t in over if since < t <= ended]
    # Over just before the step: what the step before still listed was a row a moment old.
    before = [t for t in over if since - FRESH_ROW < t <= since]
    if (not alive and before
            and not any(living and before[-1] < t < since for t, living in seen)):
        return None
    until = max([*alive, *ends[:1]], default=since)
    # Somebody has to have seen how it ended, or nobody knows how long it was: a wreck
    # listed afterwards, or a game saying that the round was over.
    if (not ends and ended - until > COVER
            and not any(until < t <= ended + COVER for t, _ in seen)):
        return f"no telling how long ships lived in step {i + 1}"
    marks = [since, *(t for t in said if since < t < until), until]
    if any(silences(name, marks, seen)):
        return f"the record of {name} is silent in step {i + 1}"
    return None


def kinds_of(scene):
    """{player: the numbers of systems its ships have}; empty where one is not known."""
    ships = {name: {scene["setup"][name]["ship"]} for name in ("Alpha", "Beta", "Gamma")
             if "ship" in scene["setup"].get(name, {})}
    for rule in scene["steps"]:
        words = rule["do"].split()
        if words[0] == "ship" and words[1] in ships and int(words[2]):  # 0: choose none
            ships[words[1]].add(int(words[2]))
    return {name: {WHOLE[s] for s in found} if found <= set(WHOLE) else set()
            for name, found in ships.items()}


def not_whole(folder, name, views, kinds):
    """Why one record's samples are not whole, or None."""
    for ship, counts in sorted(kinds.items()):
        samples = [s for v in views for k, found in v.ships.items() if k[1] == ship
                   for s in found]
        if not samples:
            continue
        if not counts:
            return f"no telling how many systems {ship}'s ship has, in {folder}"
        bad = sum(s.systems is None or len(s.systems) not in counts
                  or len(s.shields) != FACES for s in samples)
        if bad > max(2, PART_LINES_LOST * len(samples)):
            return (f"the record of {name} is not whole: {bad} of {len(samples)} samples "
                    f"of {ship}'s ship lack faces or systems, in {folder}")
    return None


def alive_then(step, ship):
    """Did a screen list the player's ship, alive, as the step ended?"""
    return any(x.get("at") is not None and x.get("dead") != "1"
               and (x.get("age") or 0.0) < FRESH_ROW
               for screen in step.values() if isinstance(screen, dict)
               for x in [screen.get("ships", {}).get(ship, {})])


def unseen(folder, views, there, bot=False, kinds=None):
    """Why a run's records do not show all that they have to; nothing if they do.
    there: who was in the game at each step of the scene, from steps.json's own steps.
    The host and everybody who was in have to have said, for as long as they were and
    ships were listed, what ships there were and how they stood. With bot, Beta is a bot:
    its track writes of its own ship only."""
    steps = steps_of(folder)
    if not steps:
        return [f"no steps in {folder}"]
    if len(steps) != len(there):
        return [f"{len(steps)} steps instead of {len(there)} in {folder}"]
    names = ["server", *sorted({p.lower() for who in there for p in who})]
    old = untimed(folder)
    if not old:
        try:
            times = [(float(s["began"]), float(s["ended"])) for s in steps]
        except (KeyError, ValueError, TypeError):
            return [f"no telling when some steps of {folder} were"]
    listed = [listed_then(s) for s in steps]
    if not any(listed):
        return [f"no step of {folder} tells that ships were listed"]
    seen = sorted((s.t, not s.dead) for v in views.values() if not v.host
                  for samples in v.ships.values() for s in samples)
    over = sorted(t for v in views.values() for t in v.over)
    out, kept = [], {}
    for name in names:
        # A player who comes back may do so with another copy of the game: beta2.
        mine = [v for v in views.values()
                if v.name == name or v.player == name.capitalize()]
        if not mine:
            out.append(f"no record of what {name} saw in {folder}")
            continue
        track = bot and name == "beta"
        said = sorted({s.cycle for v in mine for samples in v.ships.values()
                       for s in samples if track or s.systems is not None})
        if kinds and not track:
            why = not_whole(folder, name, mine, kinds)
            if why:
                out.append(why)
        # Every player's ship that lived has to be in the record, not only some ship.
        # Every step is told: a gap early on must not hide a ship missing later.
        for i, step in enumerate(steps if not track else []):
            if not (name == "server" or name.capitalize() in there[i]):
                continue
            since = 0.0 if old else times[i - 1][1] if i else times[i][0]
            until = math.inf if old else times[i][1] + COVER
            gone = [ship for ship in sorted(there[i]) if alive_then(step, ship)
                    and not any(since - COVER <= s.t <= until for v in mine
                                for k, found in v.ships.items() if k[1] == ship
                                for s in found)]
            if gone:
                # With rows of other ships in that time the record is there and the ship
                # is not: that is a reading. With none at all the record has a gap.
                rows = any(since - COVER <= s.t <= until for v in mine
                           for found in v.ships.values() for s in found)
                out.append(f"{', '.join(gone)}'s ship is not in the record of {name} in "
                           f"step {i + 1}{'' if rows else ', nor any ship'} of {folder}")
        if old:
            if not track:
                kept[name] = said
            continue
        asked = [listed[i] and (name == "server" or name.capitalize() in there[i])
                 for i in range(len(steps))]
        for i, (began, ended) in enumerate(times):
            if not asked[i]:
                since = times[i - 1][1] if i else began
                lived = (i and listed[i - 1]) or any(
                    living and since < t <= ended for t, living in seen)
                if (not listed[i] and lived and not track
                        and (name == "server" or name.capitalize() in there[i])
                        and (not i or name == "server" or name.capitalize() in there[i - 1])):
                    why = cut_short(name, i, since, ended, said, seen, over)
                    if why:
                        out.append(f"{why} of {folder}")
                        break
                continue
            # A bot writes nothing while it has no ship.
            if track and not any("at" in x and x.get("dead") != "1" for x in
                                 (s.get("ships", {}).get("Beta", {})
                                  for s in steps[i].values() if isinstance(s, dict))):
                continue
            joins = str(steps[i].get("what", "")).startswith(f"join {name.capitalize()}")
            since = (None if joins else times[i - 1][1] if i and asked[i - 1]
                     else began if not i else None)
            if since is None:       # it has only just come: at the end of the step
                silent = not any(abs(t - ended) <= COVER for t in said)
            else:
                marks = [since, *(t for t in said if since < t < ended), ended]
                # The whole silence, also what of it is outside this step.
                silent = any(silences(name, [max((t for t in said if t <= a), default=a),
                                             min((t for t in said if t >= b), default=b)],
                                      seen)
                             for a, b in silences(name, marks, []))
            if silent:
                out.append(f"the record of {name} is silent in step {i + 1} of {folder}")
                break
    if old:
        out += behind_the_others(folder, kept, seen, there)
    return out


def longest(views):
    """({quantity: seconds of its longest disagreement}, what was looked at) of a run,
    or None if it has no two records to hold against each other."""
    if len(views) < 2:
        return None
    episodes, looked, _ = check(views)
    out = {}
    for e in episodes:
        out[e.quantity] = max(out.get(e.quantity, 0.0), e.end - e.start)
    return out, looked


# Reasons of unseen() that say a record is missing, not that a ship or a player was.
RECORD_GAPS = ("no record of what ", "no records of what ", "the record of ", "no telling how long ",
       "no telling how many systems ", ", nor any ship of ")
# An original whose world cannot be read is left out of the world check, if that leaves
# this many of them and takes no more than one in so many. Ours never is.
LEFT = 5
OUT_OF = 4


def gap(reason):
    return reason.startswith(RECORD_GAPS[:-1]) or RECORD_GAPS[-1] in reason


def gaps(folder, there, bot=False, kinds=None):
    """Why a run's world cannot be read, if that is for gaps in its records and for nothing
    else; an empty list otherwise."""
    views = views_of(folder)
    why = (([] if longest(views) else [f"no records of what was seen in {folder}"])
           + unseen(folder, views, there, bot, kinds))
    return why if all(map(gap, why)) else []


def against_originals(originals, ours, there=None, bot=False, kinds=None, left=None):
    """Why a run on our server cannot count as seeing the world as the original's runs
    did; nothing if it can. With there (see unseen), the records of every run have to be
    of everybody and of all the time."""
    if there is not None:
        lacking = [(folder, why) for folder in originals
                   for why in [gaps(folder, there, bot, kinds)] if why]
        if (lacking and len(originals) - len(lacking) >= LEFT
                and len(lacking) * OUT_OF <= len(originals)):
            gone = {folder for folder, _ in lacking}
            originals = [x for x in originals if x not in gone]
            if left is not None:
                left.extend(lacking)
    views = [views_of(folder) for folder in [*originals, ours]]     # each log read once
    *theirs, mine = [longest(of) for of in views]
    out = [f"no records of what was seen in {folder}" for folder, found
           in zip([*originals, ours], [*theirs, mine]) if found is None]
    if there is not None:
        for folder, of in zip([*originals, ours], views):
            out += unseen(folder, of, there, bot, kinds)
    if out:
        return out
    # Not facing: our host's track has none, so a scene with one ship could never have it.
    for quantity in ("place", "speed", "hull", "shields", "systems", "missing"):
        if not mine[1][quantity] and any(looked[quantity] for _, looked in theirs):
            out.append(f"{quantity} was never looked at on ours, and was on the original")
    if not any(mine[1].values()):
        out.append("nothing at all was held against anything on ours")
    for quantity in GRADED:
        if quantity not in mine[0]:
            continue
        seen = [found[quantity] for found, _ in theirs if quantity in found]
        if not seen:
            out.append(f"{quantity}: ours disagreed for {mine[0][quantity]:.0f} s, "
                       "no run of the original did")
        elif mine[0][quantity] > max(seen) * LONGER + AND:
            out.append(f"{quantity}: ours disagreed for {mine[0][quantity]:.0f} s, the "
                       f"original's runs for {max(seen):.0f} s at most")
    return out


def runs_in(path):
    """The run folders at or below a path."""
    for folder, below, files in os.walk(path):
        below.sort()
        if any(f.endswith(".log") and f != "server.log" for f in files):
            yield folder


def summary(episodes):
    """Per quantity: the longest and the largest."""
    out = {}
    for e in episodes:
        longest, largest = out.get(e.quantity, (e, e))
        out[e.quantity] = (e if e.end - e.start > longest.end - longest.start else longest,
                           e if e.worst > largest.worst else largest)
    return out


def told(e, t0):
    what = (f"{e.seer}: {e.name} 0x{e.ship:08X} {e.quantity}"
            + (f" off by up to {e.worst:.1f}" if e.quantity in ALLOWED else "")
            + (f" (against {e.against})" if e.against != e.seer else ""))
    return (f"{e.start - t0:8.1f}s for {e.end - e.start:6.1f}s  {what}"
            + ("  [to the end]" if e.until_the_end else ""))


def one_run(folder):
    """(folder, what was found, the episodes and the time they are told from)."""
    views = views_of(folder)
    if len(views) < 2:
        return folder, None, [], 0.0
    episodes, looked, t0 = check(views)
    return folder, {"views": sorted(views), "looked": looked, "blind": blind(looked),
                    "episodes": [e.as_dict(t0) for e in episodes]}, episodes, t0


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("runs", nargs="+")
    p.add_argument("--all", action="store_true", help="every episode, not only the worst")
    p.add_argument("--json", help="write every run's episodes to this file")
    p.add_argument("--tsv", help="write one line per episode to this file")
    p.add_argument("--jobs", type=int, default=1, help="runs looked at at once")
    a = p.parse_args()
    out, folders = {}, [f for path in a.runs for f in runs_in(path)]
    pool = multiprocessing.Pool(a.jobs) if a.jobs > 1 else None
    for folder, result, episodes, t0 in (pool.imap(one_run, folders) if pool
                                         else map(one_run, folders)):
        if result is None:
            print(f"{folder}: nothing to compare")
            continue
        out[folder], looked = result, result["looked"]
        print(f"{folder}: {len(episodes)} disagreements, {sum(looked.values())} things looked at"
              + (f"; NOT looked at: {', '.join(blind(looked))}" if blind(looked) else ""))
        if a.all:
            for e in episodes:
                print(" ", told(e, t0))
        else:
            for quantity, (longest, largest) in sorted(summary(episodes).items()):
                print(f"  longest {told(longest, t0)}")
                if largest is not longest:
                    print(f"  largest {told(largest, t0)}")
    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump(out, f, indent=1)
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8") as f:
            columns = ["quantity", "ship", "name", "seer", "against", "start", "seconds",
                       "worst", "worst_at", "samples", "until_the_end"]
            f.write("\t".join(["run", *columns]) + "\n")
            for folder, run in out.items():
                for e in run["episodes"]:
                    f.write("\t".join([folder, *(str(e[c]) for c in columns)]) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
