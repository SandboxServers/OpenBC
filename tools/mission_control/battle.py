"""One flight out of the telemetry store: where every ship was, who hit whom and where, and
what the server and the network did meanwhile. And, for all of them, a list and the pulse.

A flight that still sends is read again while somebody looks; one that is over is kept in
memory. Our server's flights go by game time, the original's by the wall clock, since what
watches it is not told the game's. What a flight did not tell is None, never nought.
"""
import collections
import concurrent.futures
import itertools
import re
import threading
import time
import urllib.error

from . import telemetry

NAME = re.compile(r'[\w.:+/-]{1,160}')      # a farm flight is session/try
FACES = ('front', 'rear', 'top', 'bottom', 'left', 'right')
LIVE = 20               # seconds without a row after which a flight no longer counts as live
SILENT = 6 * 3600         # a flight that never said it ended, and told nothing for so long, is over
PART, PARTED = 600, 1200  # a flight longer than the second is shown in parts of the first, in seconds
MOST = 20000            # rows of one kind for one flight

TRACK_FILE = 'server track'     # the source of what was read from a server's track file afterwards: where its ships were, and nothing else
CAPTAINS_NAMES = 'Arden Brisco Calloway Dray Ellery Farrow Garnet Hollis Ives Juno Kestrel Larkin Marlow Noor Okafor Pryce'.split()      # as bot_captain_name() in src/bot/bot_mind.c
PILOT = re.compile(rf'Captain (?:{"|".join(CAPTAINS_NAMES)})|(Captain|Cap|Alpha|Beta|Gamma|Delta)\d*')      # what our own test pilots are called there; anybody else may be a person
# Only flights whose server told of ships, and of each server its own newest: neither what cannot be
# shown, nor many flights on one server, nor those known from a track file alone push the others off the list.
RUNS = ('SELECT p.run AS run, any(p.server) AS server, any(p.scene) AS scene, any(p.machine) AS machine, '
        'any(p.build) AS build, toUnixTimestamp(min(p.started)) AS started, e.track AS track FROM openbc.producers AS p '
        "INNER JOIN (SELECT run, min(source = 'server track') AS track FROM openbc.event_minute WHERE event = 'ship.state' "
        "AND source IN ('server', 'server track') GROUP BY run) AS e ON e.run = p.run "
        'GROUP BY p.run, e.track ORDER BY started DESC LIMIT 40 BY server, track FORMAT JSON')
TRACKED = ("SELECT run, uniqExactIf(s['name'], event = 'track.spawn') AS ships, uniqExactIf((n['object'], s['name']), event = 'track.death') AS lost "
           "FROM openbc.events WHERE event IN ('track.spawn', 'track.death') AND source = 'server track' AND run IN (%s) GROUP BY run FORMAT JSON")
KINDS = ('hit', 'kill', 'shot.launch', 'ship.state', 'player.connect')
TOLD = ('SELECT run, event, sum(rows) AS n, uniqIf(slot, slot >= 0) AS slots FROM openbc.event_minute WHERE event IN %s '
        "AND source = 'server' AND run IN (%s) GROUP BY run, event FORMAT JSON")
ENDS = ("SELECT run, max(toUnixTimestamp64Milli(last_ts)) / 1000 AS last, min(ended) AS ended "
        'FROM openbc.producer_health WHERE run IN (%s) GROUP BY run FORMAT JSON')
# A player who leaves takes the ship along, which the server tells as a loss too: not one in battle.
LOST = ("SELECT run, uniqExact(ship) AS n FROM openbc.events WHERE event = 'ship.lost' AND source = 'server' AND run IN (%s) "
        "AND s['why'] != 'player left' AND (other > 0 OR (run, ship) NOT IN "
        "(SELECT run, ship FROM openbc.events WHERE event = 'player.leave' AND source = 'server' AND run IN (%s))) GROUP BY run FORMAT JSON")
# Totals of the day are about the stock game: modded flights are left out. What comes in (PULSE) counts all.
LOST_DAY = ("SELECT uniqExact(run, ship) AS n FROM openbc.unmodded_events WHERE event = 'ship.lost' AND source = 'server' AND ts > now() - INTERVAL 1 DAY "
            "AND s['why'] != 'player left' AND (other > 0 OR (run, ship) NOT IN (SELECT run, ship FROM openbc.unmodded_events "
            "WHERE event = 'player.leave' AND source = 'server' AND ts > now() - INTERVAL 25 HOUR)) FORMAT JSON")
PULSE = ('SELECT toUnixTimestamp(minute) AS at, sum(rows) AS n FROM openbc.event_minute '
         'WHERE minute > now() - INTERVAL 1 HOUR GROUP BY minute ORDER BY minute FORMAT JSON')
DAY = ('SELECT event, server, sum(rows) AS n FROM openbc.unmodded_event_minute WHERE minute > now() - INTERVAL 1 DAY '
       'GROUP BY event, server FORMAT JSON')
TICKS = ('SELECT sum(ticks) AS ticks, sum(took_us) AS took, max(worst_us) AS worst, sum(late) AS late '
         'FROM openbc.unmodded_tick_minute WHERE minute > now() - INTERVAL 1 DAY FORMAT JSON')
MODDED = "SELECT run, mod FROM openbc.modded WHERE run IN (%s) FORMAT JSON"


def quoted(names):
    """For a query; only names that are plain get this far."""
    return ', '.join(f"'{n}'" for n in names if NAME.fullmatch(n)) or "''"


def number(x):
    return None if x is None else float(x)


def unmodded(rows, query):
    """Without the modded flights; a store that cannot tell them apart yet is asked for all."""
    try:
        return rows(query)
    except urllib.error.HTTPError as e:
        if e.code != 404:
            raise
        return rows(query.replace('openbc.unmodded_', 'openbc.'))


def look(path, ask=telemetry.ask_store, everybody=False):
    """Every flight the store knows, newest first, and what came in lately. For everybody: of the lab's flights alone."""
    of = telemetry.narrowed if everybody else str

    def read(rows):
        now, runs = time.time(), rows(of(RUNS))
        names = quoted(r['run'] for r in runs)
        told, ends = collections.defaultdict(dict), {}
        for r in rows(TOLD % ('(' + quoted(KINDS) + ')', names)):
            told[r['run']][r['event']] = (int(r['n']), int(r['slots']))
        for r in rows(ENDS % names):
            ends[r['run']] = (float(r['last']), bool(int(r['ended'])))
        lost = {r['run']: int(r['n']) for r in rows(LOST % (names, names))}
        mods = {r['run']: r['mod'] for r in telemetry.may(rows, MODDED % names)}
        files = quoted(r['run'] for r in runs if int(r.get('track') or 0))
        filed = {r['run']: r for r in rows(TRACKED % files)} if files != "''" else {}
        out = []
        for r in runs:
            t, (last, ended) = told[r['run']], ends.get(r['run'], (float(r['started']), True))
            if int(r.get('track') or 0):        # its hits are not known, which is not the same as none
                f = filed.get(r['run'], {})
                out.append({**{k: r[k] for k in ('run', 'server', 'scene', 'machine', 'build')}, 'started': float(r['started']), 'last': last,
                            'modded': mods.get(r['run'], ''), 'live': False, 'track': True, 'ships': int(f.get('ships') or 0) or None,
                            'hits': None, 'lost': int(f['lost']) if f else None, 'shots': None})
                continue
            if 'ship.state' not in t:           # it told no ships: nothing to show
                continue
            n = {k: t[k][0] if k in t else None for k in KINDS}
            out.append({'run': r['run'], 'server': r['server'], 'scene': r['scene'], 'machine': r['machine'],
                        'build': r['build'], 'started': float(r['started']), 'last': last, 'modded': mods.get(r['run'], ''),
                        'live': not ended and now - last < LIVE, 'ships': t['ship.state'][1] or None,
                        # Our server tells of every hit and kill, so none told is none; the original's watcher sees neither.
                        'hits': n['hit'] or 0 if r['server'] == 'ours' else n['hit'],
                        'lost': lost.get(r['run'], 0) if r['server'] == 'ours' else None,
                        'shots': n['shot.launch']})
        day = collections.defaultdict(lambda: collections.defaultdict(int))
        for r in unmodded(rows, of(DAY)):
            day[r['server']][r['event']] += int(r['n'])
        tick = unmodded(rows, of(TICKS))[0]
        ticks = float(tick['ticks'] or 0)
        return {'runs': out, 'lost_day': int(unmodded(rows, of(LOST_DAY))[0]['n']), 'minutes': [[int(r['at']), int(r['n'])] for r in rows(of(PULSE))],
                'day': {s: dict(e) for s, e in day.items()},
                'ticks': {'n': int(ticks), 'mean_us': float(tick['took'] or 0) / ticks if ticks else None,
                          'worst_us': float(tick['worst'] or 0) if ticks else None, 'late': int(tick['late'] or 0)}}
    return telemetry.reading(path, ask, read)


HEAD = ("SELECT any(server) AS server, any(scene) AS scene, any(machine) AS machine, any(build) AS build, "
        'toUnixTimestamp64Milli(min(ts)) / 1000 AS first, toUnixTimestamp64Milli(max(ts)) / 1000 AS last, max(game_time) AS game '
        "FROM openbc.events WHERE event = 'ship.state' AND source = 'server' AND run = '{run}' FORMAT JSON")


HEAD_FILE = HEAD.replace("source = 'server'", f"source = '{TRACK_FILE}'")


def stretch(long, live, part=None):
    """(how many parts a flight of so many seconds has, the number of the one shown, from, to).
    None are 0 parts; the last minutes of a live one have no number."""
    if long <= PARTED:
        return 0, None, -1.0, 1e12
    parts = int(long / PART + .5)               # a short rest belongs to the last
    if part is None and live:
        return parts, None, float(long - PART), 1e12
    shown = min(part or 0, parts - 1)
    return parts, shown, float(shown * PART) or -1.0, float((shown + 1) * PART) if shown + 1 < parts else 1e12


def by_wall(head):
    """Whether a flight goes by the wall clock from its first word, not by game time: the
    original's watcher tells no game time that could be used."""
    return head['server'] != 'ours' or not float(head['game'])


# What differs between a server's own rows and those from its track file. There a ship's number is
# used again for somebody else's, so the name belongs to it; and a dead ship stays until it is gone.
SERVER_ROWS = {'source': 'server', 'ship': "if(ship > 0, ship, toUInt32(n['object']))", 'dying': "n['dying']"}
FILE_ROWS = {'source': TRACK_FILE, 'ship': "toUInt32(cityHash64(n['object'], s['name']))", 'dying': "n['dead']"}
OF = "FROM openbc.events WHERE event = '{event}' AND source = '{source}' AND run = '{run}' AND {t} > {since} AND {t} <= {until}"
HASHED = re.compile(r'#[0-9a-f]{16}')         # a name the sender did not want to tell
TRACK = (f"SELECT {{ship}} AS k, floor({{t}} / {{step}}) AS b, any(slot) AS slot, anyIf(s['class'], s['class'] != '') AS class, "
         "anyIf(s['name'], s['name'] != '') AS name, any(n['team']) AS team, any(conn) AS conn, max(n['species']) AS species, "
         + ', '.join(f"argMin(n['{c}'], ts) AS {c}" for c in ('x', 'y', 'z', 'fx', 'fy', 'fz', 'speed', 'cloak')) +
         ", argMin({dying}, ts) AS dying, argMin(if(mapContains(n, 'hull'), n['hull'], n['hull_pct']), ts) AS hull, "
         + ', '.join(f"argMin(if(mapContains(n, 'shield.{f}'), n['shield.{f}'], n['shield_pct.{f}']), ts) AS s{i}" for i, f in enumerate(FACES)) +
         ", argMin(if(mapContains(n, 'battery.main'), n['battery.main'], -1), ts) AS battery "
         f'{OF} GROUP BY k, b ORDER BY b LIMIT 60000 FORMAT JSONCompact')
HITS = (f"SELECT round({{t}}, 2), ship, ship_other, s['weapon'], n['damage'], n['counts_shields'], n['counts_hull'], n['facing'], "
        f"n['from_x'], n['from_y'], n['from_z'], shot {OF} ORDER BY ts LIMIT {MOST} FORMAT JSONCompact")
SHOTS = (f"SELECT round({{t}}, 2), shot, ship, s['kind'], n['x'], n['y'], n['z'] {OF} ORDER BY ts LIMIT {MOST} FORMAT JSONCompact")
FLYING = (f"SELECT round(floor({{t}} * 2) / 2, 1) AS b, shot, argMin(n['x'], ts), argMin(n['y'], ts), argMin(n['z'], ts) {OF} "
          'AND shot > 0 GROUP BY b, shot ORDER BY b LIMIT 60000 FORMAT JSONCompact')
LANDED = (f"SELECT round({{t}}, 2), shot, n['hit'], n['x'], n['y'], n['z'] {OF} ORDER BY ts LIMIT {MOST} FORMAT JSONCompact")
MARKS = ("SELECT round({t}, 2), event, ship, ship_other, s['why'], n['state'], s['class'] FROM openbc.events "
         "WHERE event IN ('kill', 'ship.lost', 'cloak.state', 'player.connect', 'player.leave', 'round.start', 'round.end') "
         "AND source = 'server' AND run = '{run}' AND {t} > {since} AND {t} <= {until} ORDER BY ts LIMIT 4000 FORMAT JSONCompact")
DEATHS = (f"SELECT round({{t}}, 2), 'ship.lost', {{ship}}, 0, '', 0, s['class'] {OF} ORDER BY ts LIMIT 4000 FORMAT JSONCompact")
SYSTEMS = (f"SELECT {{ship}} AS k, floor({{t}} / {{slow}}) * {{slow}} AS b, argMin(n, ts) AS health, any(s['class']) AS class {OF} "
           'GROUP BY k, b, cityHash64(mapKeys(n)) ORDER BY b LIMIT 20000 FORMAT JSONCompact')     # a ship of many systems tells them in two rows
PARTS = ('timers', 'ships', 'world', 'torpedoes', 'updates', 'respawn', 'flush', 'tell')
SERVER = ("SELECT floor({t} / {coarse}) * {coarse} AS b, avg(n['took_us']), max(n['took_us']), max(n['players']), max(n['unacked']), "
          + ', '.join(f"avg(n['us.{p}'])" for p in PARTS) + f' {OF} GROUP BY b ORDER BY b FORMAT JSONCompact')
SPREAD = ("SELECT count(), quantile(0.5)(n['took_us']), quantile(0.99)(n['took_us']), max(n['took_us']), argMax({t}, n['took_us']) "
          f'{OF} FORMAT JSONCompact')
TRAFFIC = ("SELECT slot, event, sum(n['len']), count() FROM openbc.events WHERE event IN ('net.packet.in', 'net.packet.out') "
           "AND source = 'server' AND run = '{run}' AND slot >= 0{when} GROUP BY slot, event FORMAT JSONCompact")
TRIPS = f"SELECT slot, quantile(0.5)(n['rtt_ms']), quantile(0.95)(n['rtt_ms']), sum(n['resent'] > 0), count() {OF} AND n['known'] = 1 GROUP BY slot FORMAT JSONCompact"
WORDS = (f"SELECT s['name'] AS name, sum(n['len']) AS bytes, count() {OF} AND name != '' GROUP BY name ORDER BY bytes DESC LIMIT 10 FORMAT JSONCompact")
MISSES = f"SELECT ship, count(), countIf(n['missed'] = 1 OR other != n['wanted']) {OF} GROUP BY ship FORMAT JSONCompact"

NAMES = ("SELECT conn, any(s['name']) {of} AND conn > 0 AND s['name'] != '' "
         "AND NOT (startsWith(s['name'], '#') AND length(s['name']) = 17) GROUP BY conn FORMAT JSONCompact").format(of=OF)     # those are hashed
# How much of each is read at most; what comes to it is said to be cut short.
LIMITS = {'track': (60000, 'ships'), 'hits': (MOST, 'hits'), 'shots': (MOST, 'launches'), 'flying': (60000, 'torpedo paths'),
          'landed': (MOST, 'ends of shots'), 'marks': (4000, 'comings and goings'), 'systems': (20000, 'systems')}


# What 100 % is, over the whole flight: a ship may be hurt already when a part begins.
FULL = (f"SELECT {{ship}} AS k, max(if(mapContains(n, 'hull'), n['hull'], n['hull_pct'])), "
        + ', '.join(f"max(if(mapContains(n, 'shield.{f}'), n['shield.{f}'], n['shield_pct.{f}']))" for f in FACES) +
        f", max(n['battery.main']) {OF} GROUP BY k FORMAT JSONCompact")
# Our own captains say who they are while they fly; the server tells a name only when somebody
# leaves. A row for each of their programs and its seat: the same captain in the same ship number
# may fly twice, with somebody else in between. Whoever is none of ours is a person, and called by a number where everybody can look.
CAPTAINS = ("SELECT toUInt32(n['object']), s['bot'], toUnixTimestamp64Milli(min(ts)), toUnixTimestamp64Milli(max(ts)) FROM openbc.events "
            "WHERE event = 'bot.ship' AND source = 'bot' AND run = '{run}' AND s['bot'] != '' GROUP BY 1, 2, proc, slot LIMIT 4000 FORMAT JSONCompact")
SEATED = (f"SELECT conn, toUInt32(n['object']), toUnixTimestamp64Milli(min(ts)), toUnixTimestamp64Milli(max(ts)) {OF} "
          'AND conn > 0 GROUP BY 1, 2 LIMIT 8000 FORMAT JSONCompact')
WHOLE = f'SELECT {{ship}} AS k, maxMap(n) {OF} GROUP BY k FORMAT JSONCompact'


def percent(value, full):
    return None if not full else round(100 * value / full, 1)


def ships_of(rows, original):
    """The rows of the tracks, by ship. Health is per cent of the most the ship was seen with."""
    ships = {}
    for k, b, slot, cls, name, team, conn, species, *v in rows:
        s = ships.setdefault(int(k), {'key': int(k), 'slot': int(slot) if int(slot) >= 0 else None, 'conn': int(conn), 'class': '', 'species': 0, 'name': '',
                                      'team': None if original else int(team), 'rows': []})
        s['class'], s['name'] = s['class'] or cls, s['name'] or name
        s['species'] = s['species'] or int(species)
        s['rows'].append([float(b)] + [round(float(x), 3) for x in v])
    return ships


def shares(ships, full=None):
    """Turns hull, shields and battery into per cent; full keeps what 100 % was between two readings."""
    full = {} if full is None else full
    for k, s in ships.items():
        most = full.setdefault(k, [0.0] * 8)
        for r in s['rows']:
            for i in range(8):
                most[i] = max(most[i], r[10 + i])
        for r in s['rows']:
            r[10:18] = [percent(r[10 + i], most[i]) if r[10 + i] >= 0 else None for i in range(8)]
    return full


def name_types(ships):
    """In a modded flight a number is no stock ship: 3 is another one in every mod. A ship
    that told no class is called by its number alone, and the page says of which mod."""
    for s in ships.values():
        s['class'] = s['class'] or (f"ship type {s['species']}" if s['species'] else '')


def crew(seated, captains, names):
    """{conn: (a captain's name or '', a person's number or 0)}. A ship's number is used again,
    so the time must fit too. A person who comes back keeps the number once the name is told.
    Captains whose names were kept back are told apart by a number of their own."""
    flown, out, numbers, hidden = collections.defaultdict(list), {}, {}, {}
    free = (n for n in itertools.count(1) if f'Captain {n}' not in {c[1] for c in captains})
    for o, name, a, b in captains:
        flown[int(o)].append((int(a), int(b), name))
    best = {}
    for conn, o, a, b in seated:
        best.setdefault(int(conn), (0, ''))
        for a2, b2, name in flown[int(o)]:
            best[int(conn)] = max(best[int(conn)], (min(int(b), b2) - max(int(a), a2), name))
    for conn in sorted(best):
        long, name = best[conn]
        if long > 0:
            if HASHED.fullmatch(name):
                if name not in hidden:
                    hidden[name] = f'Captain {next(free)}'
                name = hidden[name]
            out[conn] = (name, 0)
        else:
            out[conn] = ('', numbers.setdefault(names.get(conn) or conn, len(numbers) + 1))
    return out


def by_player(ships):
    """One player may fly several ships after another. Each ship learns its player: the
    first of the ships. A seat may be taken by somebody else later, so the connection tells who it is."""
    players = {}
    for s in ships.values():
        who = ('conn', s['conn']) if s['conn'] else ('slot', s['slot']) if s['slot'] is not None else ('name', s['name'] or s['key'])
        p = players.setdefault(who, {'key': s['key'], 'slot': s['slot'], 'name': s['name'], 'classes': []})
        s['player'] = p['key']
        if s['class'] and s['class'] not in p['classes']:
            p['classes'].append(s['class'])
    return list(players.values())


def together(players, ships):
    """One entry for whoever left and came back: the same captain, or the same person."""
    out, seen = [], {}
    for p in players:
        who = p['captain'] or p['person']
        old = seen.setdefault(who, p) if who else p
        if old is p:
            out.append(p)
            continue
        old['slot'] = p['slot']
        old['classes'] += [c for c in p['classes'] if c not in old['classes']]
        for s in ships.values():
            if s['player'] == p['key']:
                s['player'] = old['key']
    return out


def left(marks):
    """The same marks, with a ship its player took along told apart from one lost."""
    gone = {(m[2], m[0]) for m in marks if m[1] == 'player.leave'}
    return [[m[0], 'ship.left', *m[2:]] if m[1] == 'ship.lost' and (m[4] == 'player left' or (m[2], m[0]) in gone and m[3] <= 0) else m for m in marks]


def changes(rows, most=()):
    """Each ship's systems, only where they changed: [time, {system: per cent}]. `most` tells
    the most each had over the whole flight, where the rows are only a part of it."""
    out, full, last = {}, {(int(k), name): float(v) for k, health in most for name, v in health.items()}, {}
    for k, _, health, _ in rows:            # first the most each ever had: a system may be hurt when first seen
        for name, v in health.items():
            full[int(k), name] = max(full.get((int(k), name), 0.0), float(v))
    for k, b, health, _ in rows:
        k, new = int(k), {}
        for name, v in health.items():
            if name == 'object' or name.startswith('group'):
                continue
            p = percent(float(v), full[k, name])
            if last.get((k, name)) != p:
                last[k, name] = new[name] = p
        if new:
            told = out.setdefault(k, [])
            if told and told[-1][0] == float(b):
                told[-1][1].update(new)
            else:
                told.append([float(b), new])
    return out


def tally(hits, landed, misses, player):
    """Who did how much to whom, on which face, and how often a shot found somebody."""
    pairs, faces, weapons = collections.defaultdict(lambda: [0, 0.0, 0.0, 0.0]), {}, collections.defaultdict(lambda: [0, 0.0])
    for t, by, to, weapon, damage, shields, hull, face, *_ in hits:
        by, to = player.get(int(by), int(by)), player.get(int(to), int(to))
        p = pairs[by, to]
        p[0] += 1
        p[1] += float(damage)
        p[2] += float(shields)
        p[3] += float(hull)
        if 0 <= int(face) < 6:
            faces.setdefault(to, [0.0] * 6)[int(face)] += float(damage)
        w = weapons[weapon]
        w[0] += 1
        w[1] += float(damage)
    ended = len(landed)
    return {'pairs': [[a, b, n, round(d), round(s), round(h)] for (a, b), (n, d, s, h) in sorted(pairs.items(), key=lambda x: -x[1][1])],
            'faces': {k: [round(x) for x in v] for k, v in faces.items()},
            'weapons': {k: [n, round(d)] for k, (n, d) in weapons.items()},
            'torpedoes': [ended, sum(1 for r in landed if float(r[2]))] if ended else None,
            'beams': [sum(int(m[1]) for m in misses), int(sum(float(m[2]) for m in misses))] if misses else None}


def moment(s):
    return f'{s:.0f} s' if s < 600 else f'{int(s) // 3600}:{int(s) // 60 % 60:02}:{int(s) % 60:02}'


def findings(d):
    """What stands out, in a sentence each, and what it is counted from."""
    out, ships = [], {s['key']: s for s in d['ships']}
    players = {p['key']: p for p in d['players']}

    def name(k):
        p = players.get(ships[k]['player'] if k in ships else k)
        if p and p.get('who'):
            return p['who'] + (f' ({p["classes"][0]})' if len(p['classes']) == 1 else '')
        return (p['name'] or '/'.join(p['classes']) or f'ship {k}') + (f' {p["slot"]}' if p['slot'] is not None else '') if p else 'a ship'
    t = d['tally']
    dealt, taken = collections.Counter(), collections.Counter()
    for a, b, _, damage, _, _ in t['pairs']:
        if a != b:
            dealt[a] += damage
        taken[b] += damage
    if sum(dealt.values()):
        k, most = dealt.most_common(1)[0]
        share = 100 * most / sum(dealt.values())
        out.append([f'{name(k)} did the most damage: {most:,.0f}, {share:.0f} % of all.', 'every hit the server counted'])
    losses = [m for m in d['marks'] if m[1] == 'ship.lost']
    if losses:
        out.append([f'{len(losses)} ship{"s" if len(losses) > 1 else ""} lost, the first after {moment(losses[0][0])}: {name(losses[0][2])}.', 'ship.lost'])
    faces = [(v, k, i) for k, f in t['faces'].items() for i, v in enumerate(f)]
    if faces and max(faces)[0]:
        v, k, i = max(faces)
        whole = sum(t['faces'][k])
        out.append([f'{name(k)} took {100 * v / whole:.0f} % of its damage on the {FACES[i]} shield.', 'the face each hit met'])
    if t['torpedoes']:
        n, hit = t['torpedoes']
        out.append([f'{hit} of {n} torpedoes and pulses hit ({100 * hit / n:.0f} %).', 'how each shot ended'])
    if t['beams'] and t['beams'][1]:
        n, missed = t['beams']
        out.append([f'{missed} of {n} phaser hits met nothing or another ship first.', 'phaser.damage'])
    s = d['spread']
    if s:
        limit = 33333
        slow = f'The server needed {s["p99"] / 1000:.1f} ms or less for 99 of 100 ticks; it has 33 ms.'
        if s['worst'] > limit:
            slow += f' Its worst took {s["worst"] / 1000:.0f} ms, after {moment(s["at"])}.'
        out.append([slow, f'{s["n"]:,} ticks'])
    if sum(w[1] for w in d['words']):
        whole, top = sum(w[1] for w in d['words']), d['words'][0]
        out.append([f'{top[0]} is {100 * top[1] / whole:.0f} % of what the ten largest kinds of message take.', 'bytes of messages sent'])
    trips = [n for n in d['net'] if n['rtt'] is not None]
    if trips:
        far = max(trips, key=lambda n: n['rtt95'])
        out.append([f'The slowest line is player {far["slot"]}: 95 of 100 answers within {far["rtt95"]:.0f} ms.', 'acknowledged messages'])
    return out


class Battles:
    """Reads flights on demand. However many look, the store is asked once."""

    def __init__(self, path, ask=telemetry.ask_store, everybody=False):
        self.everybody = everybody
        self.path, self.ask, self.lock, self.kept = path, ask, threading.Lock(), collections.OrderedDict()
        self.running, self.told = {}, (0, None)

    def look(self):
        """The list, and what stands out in the last battle that is over: read at most every five minutes."""
        out = look(self.path, self.ask, self.everybody)
        last = next((r['run'] for r in out['runs'] if r['hits'] and not r['live'] and not r['modded']), None)
        at, report = self.told
        if last and (not report or report['run'] != last) and time.time() - at > 300:
            d = self.get(last)
            report = d and {'run': last, 'findings': d['findings'], 'plain': public(d)['findings'], 'long': d['long'], 'part': bool(d['parts']), 'classes': [c for p in d['players'] for c in p['classes']]}
            self.told = (time.time(), report)
        return dict(out, report=report)

    def get(self, run, since=-1.0, part=None):
        """The whole flight, or of one that is live only what came after `since`. Of a long one a
        part: the one asked for, else the last minutes while it is live and the first when it is over."""
        if not NAME.fullmatch(run or ''):
            return None
        key = (run, since, part)

        def fresh(at, d):       # over: once and for all; silent but not over: rows may still come
            return d and time.time() - at < (float('inf') if d['over'] else 1.5 if d['live'] else 15)
        with self.lock:
            at, d = self.kept.get(key, (0, None))
            if fresh(at, d):
                self.kept.move_to_end(key)
                return d
            gate = self.running.setdefault(run, threading.Lock())
        with gate:
            with self.lock:
                at, d = self.kept.get(key, (0, None))
                if fresh(at, d):
                    return d
            d = self.read(run, since, part)
            with self.lock:
                if d:
                    self.kept[key] = (time.time(), d)
                while len(self.kept) > 20:
                    self.kept.popitem(last=False)
                if len(self.running) > 200:
                    self.running.clear()
            return d

    def read(self, run, since, part=None):
        def read(rows):
            head, kind = rows(HEAD.format(run=run))[0], SERVER_ROWS
            if not head['server']:
                head, kind = rows(HEAD_FILE.format(run=run))[0], FILE_ROWS
            if not head['server']:
                return {'none': True}
            track = kind is FILE_ROWS
            original = by_wall(head)
            first, last = float(head['first']), float(head['last'])
            ends = rows(ENDS % quoted([run]))
            over = bool(ends and int(ends[0]['ended'])) or time.time() - last > SILENT
            t = f'(toUnixTimestamp64Milli(ts) / 1000 - {first})' if original else 'game_time'
            long = last - first if original else float(head['game'])
            live, whole_flight = not track and not over and time.time() - last < LIVE, long
            parts, shown, began, until = stretch(long, live, part)
            began = max(since, began)
            if parts:
                long = PART if since >= 0 else (long if until > long else until) - max(0, began)
            step = next((s for s in (.2, .5, 1, 2, 5, 10) if long / s <= 1500), 30)
            fill = {**kind, 'run': run, 't': t, 'since': repr(float(began)), 'until': repr(float(until)),
                    'when': f' AND {t} > {began!r} AND {t} <= {until!r}' if parts else '', 'step': step, 'slow': max(2, step * 4), 'coarse': max(1, round(long / 240))}
            whole = dict(fill, since='-1.0', until='1e12')
            asked = {'track': (TRACK, 'ship.state', fill), 'hits': (HITS, 'hit', fill), 'shots': (SHOTS, 'shot.launch', fill),
                     'flying': (FLYING, 'shot.state', fill), 'landed': (LANDED, 'shot.end', fill), 'marks': (DEATHS, 'track.death', fill) if track else (MARKS, '', fill)}
            if since < 0:
                asked.update(systems=(SYSTEMS, 'ship.systems', fill), server=(SERVER, 'tick', fill), spread=(SPREAD, 'tick', fill),
                             traffic=(TRAFFIC, '', fill), trips=(TRIPS, 'msg.ack', fill), words=(WORDS, 'msg.out', fill),
                             misses=(MISSES, 'phaser.damage', fill), names=(NAMES, 'player.leave', whole),
                             seated=(SEATED, 'ship.state', whole), captains=(CAPTAINS, '', whole))
                if parts:
                    asked.update(full=(FULL, 'ship.state', whole), most=(WHOLE, 'ship.systems', whole))
            with concurrent.futures.ThreadPoolExecutor(6) as pool:
                got = dict(zip(asked, pool.map(lambda a: rows(a[0].format(event=a[1], **a[2])), asked.values())))
            ships = ships_of(got['track'], original)
            mod = next((r['mod'] for r in telemetry.may(rows, MODDED % quoted([run]))), '')
            if mod and since >= 0:
                name_types(ships)
            d = {'run': run, 'server': head['server'], 'scene': head['scene'], 'machine': head['machine'], 'build': head['build'], 'modded': mod, 'track': track,
                 'first': first, 'last': last, 'long': long, 'step': step, 'clock': 'wall' if original else 'game',
                 'over': over, 'live': live, 'since': since, 'whole': whole_flight, 'parts': parts, 'part': shown, 'part_s': PART,
                 'hits': [[float(r[0]), int(r[1]), int(r[2]), r[3], *(round(float(x), 2) for x in r[4:7]), int(r[7]), *(round(float(x), 2) for x in r[8:11]), int(r[11])] for r in got['hits']],
                 'shots': [[float(r[0]), int(r[1]), int(r[2]), r[3], *(round(float(x), 2) for x in r[4:])] for r in got['shots']],
                 'flying': [[float(r[0]), int(r[1]), *(round(float(x), 2) for x in r[2:])] for r in got['flying']],
                 'landed': [[float(r[0]), int(r[1]), int(float(r[2])), *(round(float(x), 2) for x in r[3:])] for r in got['landed']],
                 'marks': [[float(r[0]), r[1], int(r[2]), int(r[3]), r[4], float(r[5]), r[6]] for r in got['marks']],
                 'ships': list(ships.values()), 'cut': [what for k, (most, what) in LIMITS.items() if len(got.get(k, ())) >= most]}
            d['marks'] = left(d['marks'])
            if since >= 0:                      # the page knows what 100 % was
                return d
            for k, _, _, cls in got['systems']:    # the original's watcher names the class only here
                if int(k) in ships:
                    ships[int(k)]['class'] = ships[int(k)]['class'] or cls
            if mod:
                name_types(ships)
            d['players'] = by_player(ships)
            names = {int(conn): name for conn, name in got['names']}      # told when somebody goes, not while they fly
            seats = crew(got['seated'], got['captains'], names)
            for p in d['players']:
                conn = ships[p['key']]['conn']
                p['captain'], p['person'] = seats.get(conn, ('', 0))
                p['who'] = p['captain'] or names.get(conn, '') or (f'Player {p["person"]}' if p['person'] else '')
            if track:                           # there is no seat to know them by, only a name
                others = {}
                for p in d['players']:
                    if PILOT.fullmatch(p['name']):
                        p['captain'] = p['who'] = p['name']
                    else:
                        p['person'] = others.setdefault(p['name'], len(others) + 1)
                        p['who'] = p['name'] or f'Player {p["person"]}'
            d['players'] = together(d['players'], ships)
            full = shares(ships, {int(k): [float(x) for x in v] for k, *v in got['full'] if int(k) in ships} if parts else None)
            d['full'] = {k: v for k, v in full.items()}
            d['systems'] = changes(got['systems'], got['most'] if parts else ())
            d['tick'] = {'parts': PARTS, 'rows': [[round(float(x), 1) for x in r] for r in got['server']]}
            n, p50, p99, worst, at = got['spread'][0]
            d['spread'] = {'n': int(n), 'p50': float(p50), 'p99': float(p99), 'worst': float(worst), 'at': float(at)} if int(n) else None
            net = {}
            for slot, event, size, count in got['traffic']:
                p = net.setdefault(int(slot), {'slot': int(slot), 'bytes_in': None, 'bytes_out': None, 'rtt': None, 'rtt95': None, 'resent': None})
                p['bytes_in' if event.endswith('in') else 'bytes_out'] = float(size)
            for slot, p50, p95, resent, count in got['trips']:
                if int(slot) in net:
                    net[int(slot)].update(rtt=float(p50), rtt95=float(p95), resent=int(resent))
            d['net'] = [net[k] for k in sorted(net)]
            d['words'] = [[r[0], float(r[1]), int(r[2])] for r in got['words']]
            d['tally'] = tally(got['hits'], got['landed'], got['misses'], {s['key']: s['player'] for s in ships.values()})
            d['findings'] = findings(d)
            return d
        got = telemetry.reading(self.path, self.ask, read)
        return None if got.get('none') else got


def public(d):
    """Without the names of people, also in what stands out: they are Player 1, Player 2. Our own captains keep theirs. Of a mod only its name and its
    ships' names may be seen by everybody, not what it calls their systems."""
    if d is None:
        return None
    d = dict(d, ships=[dict(s, name='') for s in d['ships']], players=[
        dict(p, name='', who=p.get('captain') or (f'Player {p["person"]}' if p.get('person') else '')) for p in d.get('players', [])])
    if d.get('modded') and 'systems' in d:
        d['systems'] = None             # the page then says that they are not shown
    if 'findings' in d:
        d['findings'] = findings(d)
    return d
