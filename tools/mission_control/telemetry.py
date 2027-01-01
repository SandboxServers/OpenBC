"""The telemetry store: does it still take rows, how full is it, and does what the
flights send arrive whole.

Read with the store's read-only account, whose file (url, user, password) the
configuration names. Nothing of that file may reach a log or the page, so what
goes wrong is told without the address.
"""
import json
import re
import time
import urllib.error
import urllib.request

# Any server can be pointed at the store, with people on it. The page for everybody tells of the lab's own flights
# only, known by how the lab names them: a try of the farm, or a scene flown by hand. Whatever has another name, or
# is tagged as a service, is not shown, so that what nobody thought of stays out too.
LAB = r'^[A-Za-z0-9._+-]+(/try[0-9]+|-(ours|stock|hosted)-(client|bot)(-[a-z]+[0-9]+)*)$'
LAB_ONLY = f"match(run, '{LAB}') AND run NOT IN (SELECT run FROM openbc.producers WHERE mapContains(tags, 'service'))"


def lab(run):
    return bool(re.fullmatch(LAB[1:-1], run or '', re.ASCII))


def narrowed(query):
    """The same question about the lab's flights alone: the condition goes into its first WHERE."""
    if ' WHERE ' not in query:
        raise ValueError('a question without a place for the condition')
    return query.replace(' WHERE ', f' WHERE {LAB_ONLY} AND ', 1)


def for_lab(asked):
    """The queries below for the page for everybody. The runs of a day are chosen in one place, which the others use."""
    return asked.replace('FROM openbc.producers WHERE started', f'FROM openbc.producers WHERE {LAB_ONLY} AND started')


QUERY = ('SELECT room_bytes, ours_bytes, stopped, over_cap, '
         '(SELECT cap_bytes FROM openbc.store_health ORDER BY ts DESC LIMIT 1) AS cap_bytes '
         'FROM openbc.store_now FORMAT JSON')
# This view and lost_by_session came later than the rest: a store without them is read all the same.
FORECAST = 'SELECT hours_left FROM openbc.store_forecast FORMAT JSON'
BUILDS = ('SELECT toUnixTimestamp(ts) AS at, machine, build, kind, name, ok, seconds, said '
          'FROM openbc.builds ORDER BY ts DESC LIMIT 60 FORMAT JSON')

# Only the runs of the last day, so that the store does not go through all it holds. A busy day has thousands:
# told one by one are those with something wrong, and the newest. That list is for the page alone: TALLY, WATCH and
# LACKING ask for the whole day, so that no alarm hangs on what is shown.
DAY = 'openbc.producer_health WHERE run IN (SELECT run FROM openbc.producers WHERE started > now() - INTERVAL 1 DAY)'
SHOWN = 150
BAD = 'rows_missing > 0 OR lost_at_producer > 0'
ORDER = ('silent', 'gaps', 'clock', 'sending', 'whole')     # the first of its programs' states is the run's
# A clock that runs ahead says nothing about when the last word came.
TALLY = (f"SELECT state, count() AS runs, toUnixTimestamp(max(heard)) AS newest FROM (SELECT run, maxIf(last_ts, last_ts < now() + INTERVAL 1 MINUTE) AS heard, min(multiIf(dateDiff('second', now(), last_ts) > 60, multiIf(NOT ended, 2, {BAD}, 1, 4), "
         f"connected, 3, NOT ended, 0, {BAD}, 1, 4)) AS state FROM {DAY} GROUP BY run) GROUP BY state FORMAT JSON")
# The programs an alarm may be about: a clock ahead, a buffer nearly full, stopped without an end within the hour.
WATCH = ("SELECT run, source, toUnixTimestamp(last_ts) AS last, ended, connected, rows_missing AS missing, lost_at_producer AS lost, ring_now AS buffer, "
         f"dateDiff('second', now(), last_ts) AS ahead FROM {DAY} AND (dateDiff('second', now(), last_ts) > 60 AND NOT ended "
         "OR connected AND ring_now > 0.8 OR NOT ended AND NOT connected AND last_ts > now() - INTERVAL 1 HOUR) ORDER BY last DESC FORMAT JSON")
# Every run of the day with a hole, by source. One program's loss explains no hole of another, so what is away is counted by program.
LACKING = ('SELECT run, source, sum(rows_told) AS told, sum(rows_missing) AS missing, sum(lost_at_producer) AS lost, '
           'sum(greatest(toInt64(rows_missing) - toInt64(lost_at_producer), 0)) AS away, toUnixTimestamp(max(last_ts)) AS last '
           f'FROM {DAY} GROUP BY run, source HAVING sum(rows_missing) > 0 OR sum(lost_at_producer) > 0 FORMAT JSON')
SENDERS = ('SELECT h.run AS run, h.source AS source, p.server AS server, p.machine AS machine, p.build AS build, '
           'p.scene AS scene, toUnixTimestamp(h.first_ts) AS first, toUnixTimestamp(h.last_ts) AS last, '
           'h.ended AS ended, h.connected AS connected, h.rows_told AS told, h.rows_missing AS missing, '
           'h.lost_at_producer AS lost, h.ring_worst AS buffer_worst, h.ring_now AS buffer, '
           'dateDiff(\'second\', now(), h.last_ts) AS ahead, h.delay_now_ms AS delay_ms, h.delay_worst_ms AS delay_worst_ms, h.rows_per_s_in_all AS rate '
           f'FROM (SELECT * FROM openbc.producer_health WHERE run IN (SELECT run FROM {DAY} GROUP BY run '
           f'ORDER BY max({BAD} OR (NOT ended AND NOT connected AND last_ts > now() - INTERVAL 1 HOUR)) DESC, max(last_ts) DESC LIMIT {SHOWN})) AS h '
           'LEFT JOIN openbc.producers AS p ON p.proc = h.proc AND p.run = h.run '
           'ORDER BY last DESC FORMAT JSON')
GROWTH = 'SELECT ours_bytes, cap_bytes, bytes_per_day, bytes_per_flight_hour, days_of_room FROM openbc.growth FORMAT JSON'
# The store counts the rows of the kept flights every few minutes; checked is when it last did.
KEPT = ('SELECT count() AS kept, countIf(whole = 0) AS damaged, toUnixTimestamp(max(at)) AS checked FROM '
        "(SELECT run, min(complete) AS whole, max(checked) AS at FROM openbc.kept_check WHERE run != '' GROUP BY run) FORMAT JSON")
# Only what a program told itself; what else is missing shows in LACKING alone.
LOST = ('SELECT run, source, lost_rows AS lost, toUnixTimestamp(last_lost) AS last '
        "FROM openbc.lost_by_session WHERE run != '' FORMAT JSON")
# How many rows a program wrote to its file; older builds do not tell.
FILED = ("SELECT run, source, sum(rows) AS filed FROM (SELECT run, source, proc, max(n['spooled_in_all']) AS rows FROM openbc.events "
         "WHERE event = 'telemetry.heartbeat' AND ts > now() - INTERVAL 2 DAY AND mapContains(n, 'spooled_in_all') GROUP BY run, source, proc) "
         'GROUP BY run, source FORMAT JSON')
WORDS = ('run', 'source', 'server', 'machine', 'build', 'scene')


class Stay(urllib.request.HTTPRedirectHandler):
    """No redirect is followed: it would take the account's password along."""

    def redirect_request(self, *args):
        return None


ask_store = urllib.request.build_opener(Stay).open


def state_of(p):
    """What became of one program's rows. While it sends, a gap may only be a batch still
    on its way, so gaps are counted once it is done."""
    if p['ahead'] > 60:                 # stamped in the store's future: "just now" says nothing
        return 'clock' if not p['ended'] else 'gaps' if p['missing'] > 0 or p['lost'] > 0 else 'whole'
    if p['connected']:
        return 'sending'
    if not p['ended']:
        return 'silent'
    return 'gaps' if p['missing'] > 0 or p['lost'] > 0 else 'whole'


def may(rows, query):
    """The rows of a view a store may not have; none then. Whatever else goes wrong still does."""
    try:
        return rows(query)
    except urllib.error.HTTPError as e:
        if e.code != 404:                   # what ClickHouse answers for a table it does not know
            raise
        return []


def kept_flights(rows, of=str):
    """How many flights are kept as evidence, and how many of them have lost rows, and when that was counted.
    Where the store cannot say, this alone is not known."""
    try:
        row = rows(of(KEPT))[0]
        return {k: int(row[k]) for k in ('kept', 'damaged', 'checked')}
    except urllib.error.HTTPError:
        return {'kept': None, 'damaged': None, 'checked': None}


def losses(senders, told, filed=()):
    """By run and source: rows lost for good, and rows that have not arrived: some
    builds write them to a file, which is loaded later. A program's own count can be behind, so the higher one of the two holds."""
    out = {}

    def of(run, source):
        return out.setdefault((run, source), {'run': run, 'source': source, 'lost': 0, 'away': 0, 'told': 0, 'last': None, 'heard': None})
    for p in senders:
        x = of(p['run'], p['source'])
        for k in ('lost', 'told'):
            x[k] += p[k]
        x['away'] += p['away'] if 'away' in p else max(p['missing'] - p['lost'], 0)     # by program: what one lost explains no hole of another
        x['heard'] = max(x['heard'] or 0, p['last'])
    for r in told:
        x = of(r['run'], r['source'])
        more = max(float(r['lost']) - x['lost'], 0)
        x['lost'], x['away'], x['last'] = x['lost'] + more, max(x['away'] - more, 0), float(r['last'])
    files = {(r['run'], r['source']): float(r['filed']) for r in filed}
    for x in out.values():
        x['filed'] = files.get((x['run'], x['source']))
        x['share'] = min((x['lost'] + x['away']) / x['told'], 1) if x['told'] else None
    return sorted((x for x in out.values() if x['lost'] or x['away']), key=lambda x: -x['lost'] - x['away'])


def health(path, ask=ask_store, everybody=False):
    """Who sent in the last day and whether it arrived, by run. For everybody: of the lab's flights alone."""
    of_day, of = (for_lab, narrowed) if everybody else (str, str)

    def number(x):
        return float(x or 0)

    def numbers(r):
        return {k: r[k] if k in WORDS else number(r[k]) for k in r}

    def with_state(r):
        p = numbers(r)
        return dict(p, state=state_of(p))

    def read(rows):
        runs = {}
        for p in map(with_state, rows(of_day(SENDERS))):
            runs.setdefault(p['run'], []).append(p)
        out = []
        for run, senders in runs.items():
            told, missing = (sum(p[k] for p in senders) for k in ('told', 'missing'))
            out.append({'run': run, 'senders': senders, 'last': max(p['last'] for p in senders),
                        'state': min((p['state'] for p in senders), key=ORDER.index),
                        'arrived': 1 - missing / told if told else None})
        growth, tally = rows(GROWTH)[0], rows(of_day(TALLY))
        return {'lost': losses(list(map(numbers, rows(of_day(LACKING)))), may(rows, of(LOST)), rows(of(FILED))),
                'runs': sorted(out, key=lambda r: -r['last']), 'tally': {ORDER[int(r['state'])]: int(r['runs']) for r in tally},
                'newest': max((int(r['newest']) for r in tally), default=0) or None, 'watch': list(map(with_state, rows(of_day(WATCH)))), **kept_flights(rows, of),
                'growth': {k: None if v is None else number(v) for k, v in growth.items()}}
    return reading(path, ask, read)


def reading(path, ask, read):
    """read(rows) with rows(query) -> list of dicts; what goes wrong is told without the address."""
    try:
        with open(path, encoding='utf-8-sig') as f:
            reader = json.load(f)

        def rows(query):
            request = urllib.request.Request(reader['url'], data=query.encode(), headers={
                'X-ClickHouse-User': reader['user'], 'X-ClickHouse-Key': reader['password']})
            with ask(request, timeout=10) as answer:
                return json.load(answer)['data']
        out = read(rows)
    except urllib.error.HTTPError as e:
        raise RuntimeError(f'the store answered {e.code}') from None
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        raise RuntimeError(f'no answer from the store ({type(e).__name__})') from None
    out['at'] = time.time()
    return out


def look(path, ask=ask_store):
    def read(rows):
        row = rows(QUERY)[0]
        # ClickHouse gives 64-bit numbers as strings.
        out = {k: int(row[k] or 0) for k in ('room_bytes', 'ours_bytes', 'cap_bytes')}
        out['full'], out['over_cap'] = bool(int(row['stopped'])), bool(int(row['over_cap'] or 0))
        left = next((r['hours_left'] for r in may(rows, FORECAST)), None)
        out['hours_left'] = None if left is None else float(left)
        out['builds'] = [dict(b, at=int(b['at']), ok=bool(int(b['ok']))) for b in rows(BUILDS) if 'build' in b]
        return out
    return reading(path, ask, read)
