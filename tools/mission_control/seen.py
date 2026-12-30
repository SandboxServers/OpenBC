"""What one player saw of a battle, beside what the server had at the same moment, and
whether the server or that player's line was slow just then.

What a player saw is only told by our own bots: where each ship was by the last word they
had of it. Their rows and the server's are set beside each other by the machine's clock, so
both must have run on one machine. Rows can be missing from the store (dropped, or kept in a
file for later, where the sender's build does that): where either side has a hole, nothing is compared.
"""
import bisect
import collections
import concurrent.futures
import threading
import time

from . import battle, telemetry

MS = 'toUnixTimestamp64Milli(ts)'
OBJECT = "toUInt32(n['object'])"
OF = "FROM openbc.events WHERE event = '{event}' AND source = '{source}' AND run = '{run}'"
OWN = f'SELECT proc, slot, {OBJECT} AS o, min({MS}), max({MS}), any(machine) {OF} GROUP BY proc, slot, o LIMIT 4000 FORMAT JSONCompact'
SHIPS = f'SELECT ship, {OBJECT} AS o, min({MS}), max({MS}), any(conn), any(slot), any(machine) {OF} GROUP BY ship, o LIMIT 4000 FORMAT JSONCompact'
EDGES = f'SELECT min({MS}), max({MS}) {OF} AND {{t}} > {{since}} AND {{t}} <= {{until}} FORMAT JSONCompact'       # a part of a flight, by the wall clock
SPAN = f'AND {MS} BETWEEN {{a}} AND {{b}}'
LAST = ', '.join(f"argMax(n['{c}'], ts)" for c in ('x', 'y', 'z', 'fx', 'fy', 'fz'))
# The last word of each stretch; `made` counts up when the ship is a new one.
VIEW = (f"SELECT {OBJECT} AS o, intDiv({MS}, {{ms}}) AS b, argMax(n['gone'], ts), argMax(n['exploding'], ts), {LAST} "
        f"{OF} AND proc = {{proc}} AND slot = {{slot}} {SPAN} GROUP BY o, b ORDER BY b LIMIT 200000 FORMAT JSONCompact")
TRUE = (f"SELECT {OBJECT} AS o, intDiv({MS}, {{ms}}) AS b, argMax(ship, ts), max({MS}), argMax(game_time, ts), argMax(n['alive'], ts), "
        f"argMax(n['dying'], ts), argMax(n['cloak'], ts), argMax(n['speed'], ts), {LAST} {OF} {SPAN} GROUP BY o, b ORDER BY b LIMIT 200000 FORMAT JSONCompact")
# A bot in the game tells of its ship at every tick: a stretch without a word is a hole in the record.
HEARD = (f'SELECT DISTINCT intDiv({MS}, {{ms}}) AS b FROM openbc.events WHERE event IN (\'bot.ship\', \'bot.view\') '
         f"AND source = 'bot' AND run = '{{run}}' AND proc = {{proc}} AND slot = {{slot}} {SPAN} ORDER BY b FORMAT JSONCompact")
TICKS = (f"SELECT intDiv({MS}, 1000) AS b, max(n['took_us']), max(n['gap_us']), argMax(n['cpu_us'], n['took_us']), "
         + ', '.join(f"argMax(n['us.{p}'], n['took_us'])" for p in battle.PARTS) + f' {OF} {SPAN} GROUP BY b ORDER BY b FORMAT JSONCompact')
LINE = f"SELECT intDiv({MS}, 1000) AS b, maxIf(n['rtt_ms'], n['known'] = 1), sum(n['resent'] > 0) {OF} AND conn IN ({{conns}}) {SPAN} GROUP BY b ORDER BY b FORMAT JSONCompact"
ROUNDS = (f"SELECT event, {MS} FROM openbc.events WHERE event IN ('round.end', 'round.start') AND source = 'server' AND run = '{{run}}' "
          'ORDER BY ts LIMIT 2000 FORMAT JSONCompact')
# May a phaser fire? It is asked when the player wants to, and told only when the answer changes.
FIRE = (f"SELECT {MS}, ship, n['bank'], s['weapon'], s['why'], n['charge'], n['least_charge'], n['range'], n['max_range'] {OF} "
        f"AND mapContains(n, 'bank') AND {{who}} {SPAN} ORDER BY ts LIMIT 20000 FORMAT JSONCompact")

TICK = 33.4             # ms the server has for one tick
FAR = 4.0               # game units from which a difference is worth a look


def step_of(ms):
    return next((s for s in (200, 500, 1000, 2000, 5000) if ms / s <= 3000), 10000)


def watchers(own, ships):
    """Which of the server's players told what they saw: {conn: [(proc, slot, from, to)]},
    found by the ship each flew. An object's number is used again, so the time must fit too."""
    out, told = collections.defaultdict(dict), collections.defaultdict(list)
    for ship, o, a, b, conn, slot, machine in ships:
        told[int(o)].append((int(a), int(b), int(conn), machine))
    for proc, slot, o, a, b, machine in own:
        a, b, best = int(a), int(b), (0, None, '')
        for a2, b2, conn, there in told[int(o)]:
            best = max(best, (min(b, b2) - max(a, a2), conn, there), key=lambda x: x[0])
        if best[1]:
            here = out[best[1]].setdefault((int(proc), int(slot)), [a, b, True])
            here[0], here[1] = min(here[0], a), max(here[1], b)
            here[2] = here[2] and (machine == best[2] or not machine or not best[2])
    return {conn: [(p, s, *v) for (p, s), v in w.items()] for conn, w in out.items()}


def waits(rows, gaps=(), least=500):
    """When no phaser of a ship could fire, and why not: [from, to, {why: how many}] in ms.

    Only changes are told, so a phaser whose last answer was "may" may still do. None could for
    certain when every one was asked and the last answer of each was no. After a gap in the
    record nothing is known until each has answered again: the yes may be what is missing."""
    out, ships = [], collections.defaultdict(list)
    for r in rows:
        ships[int(r[1])].append((int(r[0]), int(float(r[2])), r[4]))
    for told in ships.values():
        banks, last, since, i = {b for _, b, _ in told}, {}, None, 0
        before = told[0][0]
        while i < len(told):
            at = told[i][0]
            if any(a < at and b > before for a, b in gaps):
                last, since = {}, None
            before = at
            while i < len(told) and told[i][0] - at <= 20:          # one search goes from phaser to phaser
                last[told[i][1]] = told[i][2]
                i += 1
            if 'may' in last.values():
                if since and at - since[0] >= least:
                    out.append([since[0], at, since[1]])
                since = None
            elif not since and len(last) == len(banks):
                since = (at, dict(collections.Counter(last.values())))
    return sorted(out)


def firing(rows, gaps, game):
    """One side's answers as the page shows them, and its waits in the flight's time."""
    return {'told': [[game(int(r[0])), int(r[1]), int(float(r[2])), r[3], r[4], *(round(float(x), 1) for x in r[5:9])] for r in rows],
            'waits': [[game(a), game(b), why] for a, b, why in waits(rows, gaps)]}


def silences(seconds, first, last):
    """The stretches in ms in which a server told of no tick for a whole second."""
    have = set(seconds)
    return [[s * 1000, s * 1000 + 1000] for s in range(first // 1000 + 1, last // 1000) if s not in have]


def middle(values, part=.5):
    values = sorted(values)
    return values[min(len(values) - 1, int(part * len(values)))] if values else None


def between(rounds, end):
    """From each round's end to the next one's start: the players stop telling where they are."""
    out = []
    for event, at in rounds:
        if event == 'round.end' and (not out or out[-1][1] is not None):
            out.append([int(at), None])
        elif event == 'round.start' and out and out[-1][1] is None:
            out[-1][1] = int(at)
    return [[a, end if b is None else b] for a, b in out]


def compare(view, true, heard, ms, pauses=(), first_word=None):
    """Both sides at the end of every stretch, by ship: [time, x, y, z, fx, fy, fz, distance, speed, cloaked].
    The distance is None where one side is not on record. With first_word, the moment in seconds the
    flight began, the time is the wall clock's since then, as battle.py has it for the original.
    Where the server told of no ship at all there is no clock, and None in its place."""
    by_b = collections.defaultdict(dict)
    for o, b, gone, exploding, *v in view:
        by_b[int(b)][int(o)] = None if float(gone) else (bool(float(exploding)), [float(x) for x in v])
    truth, clock = collections.defaultdict(dict), []
    for o, b, ship, at, game, alive, dying, cloak, speed, *v in true:
        truth[int(o)][int(b)] = (int(at), int(ship), float(alive) > 0 and not float(dying) > 0, float(cloak) > 0, float(speed), [float(x) for x in v])
        clock.append((int(at), float(game) if first_word is None else int(at) / 1000 - first_word))
    clock = sorted(set(clock))
    ats = [c[0] for c in clock]
    heard, ships, now, last = {int(r[0]) for r in heard}, collections.defaultdict(list), {}, {}
    def game(at):
        c = clock[max(0, bisect.bisect_right(ats, at) - 1)]
        return round(c[1] + (at - c[0]) / 1000, 2)
    if not clock or not heard:
        return {}, [], game if clock else None
    holes = []
    first, end = min(heard), max(heard)

    known = False
    for b in range(first, end + 1):
        at = (b + 1) * ms
        if b not in heard:
            if known:
                holes.append([game(b * ms), game(at)])
            else:
                holes[-1][1] = game(at)
            known, now = False, {}          # what was told meanwhile is not known: every view starts anew
            continue
        known = True
        now.update(by_b.get(b, {}))
        for o, seen in list(now.items()):
            t = truth[o].get(b)
            if t:
                before, last[o] = last.get(o, t[1]), t[1]
                if before != t[1] and o not in by_b.get(b, {}):       # the number is another ship's now, and nobody saw that one yet
                    del now[o]
                    continue
            if seen is None or o not in last:
                continue
            exploding, v = seen
            d = None
            if t and at - t[0] <= max(100, ms // 4):
                n, place = truth[o].get(b + 1), t[5][:3]
                if n and n[1] == t[1] and n[0] > t[0]:           # where it was at the very end of the stretch
                    f = (at - t[0]) / (n[0] - t[0])
                    place = [p + (q - p) * f for p, q in zip(place, n[5][:3])]
                if t[2] and not exploding and not any(p < at <= q + 1000 for p, q in pauses):     # a second to settle
                    d = round(sum((p - q) ** 2 for p, q in zip(v, place)) ** .5, 2)
            ships[last[o]].append([game(at), *(round(x, 2) for x in v), d, round(t[4], 2) if t else None, int(t[3]) if t else 0])
    return dict(ships), holes, game


def slowness(ticks, line, game):
    """By second: the server's longest tick and pause in ms, what it did in it; the line's longest answer."""
    server = [[game(int(r[0]) * 1000), round(float(r[1]) / 1000, 1), round(float(r[2]) / 1000, 1), round(float(r[3]) / 1000, 1),
               battle.PARTS[max(range(len(battle.PARTS)), key=lambda i: float(r[4 + i]))]] for r in ticks]
    return server, [[game(int(r[0]) * 1000), round(float(r[1])), int(float(r[2]))] for r in line]


def slow(server, line, at, back=2.0):
    """The worst of the last two seconds before a moment: [longest tick, longest pause, processor
    time of that tick, what it did longest, longest answer, sent again], None where not told."""
    ticks = [r for r in server if at - back - 1 < r[0] <= at]
    said = [r for r in line if at - back - 1 < r[0] <= at]
    worst = max(ticks, key=lambda r: r[1]) if ticks else None
    return [worst and worst[1], max(r[2] for r in ticks) if ticks else None, worst and worst[3], worst and worst[4],
            max(r[1] for r in said) if said else None, sum(r[2] for r in said) if said else None]


def was_slow(w):
    """(the server, the line): was it slow; a tick may take 33 ms, and a pause is not over 100."""
    return (w[0] or 0) > TICK or (w[1] or 0) > 100, (w[4] or 0) > 150 or bool(w[5])


def summary(ships, server, line):
    """How far the two usually were apart, whether slowness goes with it, and the worst moments."""
    every = [(r[7], r[0], k, r[8], r[9]) for k, rows in ships.items() for r in rows if r[7] is not None]
    seconds = {}
    for _, at, *_ in every:
        if int(at) not in seconds:
            seconds[int(at)] = was_slow(slow(server, line, int(at) + 1))
    parts = {'fine': [e[0] for e in every if not any(seconds[int(e[1])])], 'server': [e[0] for e in every if seconds[int(e[1])][0]],
             'line': [e[0] for e in every if seconds[int(e[1])][1]]}
    moments = []
    for d, at, k, speed, cloak in sorted(every, reverse=True):
        if d < FAR or len(moments) == 5:
            break
        if all(abs(at - m['at']) > 5 for m in moments):
            w = slow(server, line, at)
            moments.append({'at': at, 'ship': k, 'far': d, 'speed': speed, 'cloak': cloak, 'slow': w, 'was': was_slow(w)})
    ds = [e[0] for e in every]
    return {'n': len(ds), 'mid': middle(ds), 'p95': middle(ds, .95), 'most': max(ds, default=None),
            'far': sum(1 for d in ds if d >= FAR) / len(ds) if ds else None,
            # As far as it flies in this time: a reckoning, not a measured delay.
            'behind': middle([e[0] / e[3] for e in every if e[3] and e[3] > 2]),
            'by': {k: {'n': len(v), 'mid': middle(v), 'p95': middle(v, .95)} for k, v in parts.items()}, 'moments': moments}


class Seen:
    """Asked for one player at a time, when somebody wants to look through their eyes."""

    def __init__(self, path, ask=telemetry.ask_store):
        self.path, self.ask, self.lock, self.kept, self.gate = path, ask, threading.Lock(), collections.OrderedDict(), threading.Lock()

    def get(self, run, by=None, part=None):
        """Of a long flight only a part, the same as battle.py shows: everything said here is of that part."""
        if not battle.NAME.fullmatch(run or ''):
            return None
        with self.gate:
            with self.lock:
                at, d = self.kept.get((run, by, part), (0, None))
            # Rows may come late, from files, also for a flight that is over.
            if d and time.time() - at < (15 if d['live'] else 600):
                return d
            d = telemetry.reading(self.path, self.ask, lambda rows: self.read(rows, run, by, part))
            with self.lock:
                self.kept[run, by, part] = (time.time(), d)
                self.kept.move_to_end((run, by, part))
                while len(self.kept) > 12:
                    self.kept.popitem(last=False)
            return d

    def read(self, rows, run, by, part=None):
        def ask(query, event='', source='server', **more):
            return rows(query.format(event=event, source=source, run=run, **more))
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            own, ships = pool.submit(ask, OWN, 'bot.ship', 'bot'), pool.submit(ask, SHIPS, 'ship.state')
            own, ships = own.result(), ships.result()
            players = watchers(own, ships)
            mine = collections.defaultdict(set)
            for ship, _, _, _, conn, _, _ in ships:
                mine[int(conn)].add(int(ship))
            last = max((int(r[3]) for r in ships), default=0) / 1000
            out = {'run': run, 'live': time.time() - last < battle.LIVE, 'players': [{'ships': sorted(mine[c]), 'clocks': all(w[4] for w in l)} for c, l in players.items()]}
            conn = next((c for c in players if by in mine[c]), None)
            if by is None or conn is None:
                return out
            if not all(w[4] for w in players[conn]):        # another machine's clock: nothing to set beside each other
                return dict(out, by=by, clocks=False)
            nothing = dict(out, by=by, clocks=True, step=1, ships=[], holes=[], between=[], server=[], line=[],
                           fire={'pilot': firing([], [], None), 'server': firing([], [], None)}, own=summary({}, [], []), others=summary({}, [], []))
            a, b = min(w[2] for w in players[conn]), max(w[3] for w in players[conn])
            head = rows(battle.HEAD.format(run=run))[0]
            wall, first = battle.by_wall(head), float(head['first'])
            parts, _, since, until = battle.stretch(float(head['last']) - first if wall else float(head['game']), out['live'], part)
            if parts:
                low, high = ask(EDGES, 'ship.state', t=f'({MS} / 1000 - {first})' if wall else 'game_time', since=since, until=until)[0]
                a, b = max(a, int(low)), min(b, int(high))
                if b <= a:                                  # the player did not fly in this part
                    return nothing
            ms = step_of(b - a)
            span = {'a': a - 1000, 'b': b + 1000, 'ms': ms}
            view = [pool.submit(ask, VIEW, 'bot.view', 'bot', proc=w[0], slot=w[1], **span) for w in players[conn]]
            heard = [pool.submit(ask, HEARD, proc=w[0], slot=w[1], **span) for w in players[conn]]
            true, ticks = pool.submit(ask, TRUE, 'ship.state', **span), pool.submit(ask, TICKS, 'tick', **span)
            fire = [pool.submit(ask, FIRE, 'fire.decision', 'bot', who=f'proc = {w[0]} AND slot = {w[1]}', **span) for w in players[conn]]
            fired = pool.submit(ask, FIRE, 'fire.decision', who=f"ship IN ({', '.join(map(str, sorted(mine[conn])))})", **span)
            pauses = between(pool.submit(ask, ROUNDS).result(), b)
            line = pool.submit(ask, LINE, 'msg.ack', conns=conn, **span)
            seen, holes, game = compare([r for v in view for r in v.result()], true.result(), [r for h in heard for r in h.result()], ms, pauses,
                                        first if wall else None)
            if not game:                                    # the server's rows of this stretch are missing: nothing to set beside it
                return dict(nothing, step=ms / 1000)
            seen = {k: [r for r in v if since < r[0] <= until] for k, v in seen.items()}          # a second more was asked for, to compare with
            quiet = [[b * ms, b * ms + ms] for b in sorted(set(range(a // ms + 1, b // ms)) - {int(r[0]) for h in heard for r in h.result()})]
            fire = {'pilot': firing(sorted((r for f in fire for r in f.result()), key=lambda r: int(r[0])), quiet + pauses, game),
                    'server': firing(fired.result(), silences([int(r[0]) for r in ticks.result()], a, b) + pauses, game)}
            server, line = slowness(ticks.result(), line.result(), game)
        own = {k: v for k, v in seen.items() if k in mine[conn]}       # where the player flew, and where the server had it
        return dict(out, by=by, clocks=True, step=ms / 1000, ships=[{'key': k, 'own': k in own, 'rows': v} for k, v in seen.items()], holes=holes, between=[[game(p), game(q)] for p, q in pauses],
                    server=server, line=line, fire=fire, own=summary(own, server, line),
                    others=summary({k: v for k, v in seen.items() if k not in own}, server, line))
