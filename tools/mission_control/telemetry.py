"""The telemetry store: does it still take rows, how full is it, and does what the
flights send arrive whole.

Read with the store's read-only account, whose file (url, user, password) the
configuration names. Nothing of that file may reach a log or the page, so what
goes wrong is told without the address.
"""
import json
import time
import urllib.error
import urllib.request

QUERY = ('SELECT room_bytes, ours_bytes, stopped, '
         '(SELECT cap_bytes FROM openbc.store_health ORDER BY ts DESC LIMIT 1) AS cap_bytes '
         'FROM openbc.store_now FORMAT JSON')
BUILDS = ('SELECT toUnixTimestamp(ts) AS at, machine, build, kind, name, ok, seconds, said '
          'FROM openbc.builds ORDER BY ts DESC LIMIT 60 FORMAT JSON')

# Only the runs of the last day, so that the store does not go through all it holds.
SENDERS = ('SELECT h.run AS run, h.source AS source, p.server AS server, p.machine AS machine, p.build AS build, '
           'p.scene AS scene, toUnixTimestamp(h.first_ts) AS first, toUnixTimestamp(h.last_ts) AS last, '
           'h.ended AS ended, h.connected AS connected, h.rows_told AS told, h.rows_missing AS missing, '
           'h.lost_at_producer AS lost, h.ring_worst AS buffer_worst, h.ring_now AS buffer, '
           'h.delay_now_ms AS delay_ms, h.delay_worst_ms AS delay_worst_ms, h.rows_per_s_in_all AS rate '
           'FROM (SELECT * FROM openbc.producer_health WHERE run IN '
           '(SELECT run FROM openbc.producers WHERE started > now() - INTERVAL 1 DAY)) AS h '
           'LEFT JOIN openbc.producers AS p ON p.proc = h.proc AND p.run = h.run '
           'ORDER BY last DESC LIMIT 400 FORMAT JSON')
GROWTH = 'SELECT ours_bytes, cap_bytes, bytes_per_day, bytes_per_flight_hour, days_of_room FROM openbc.growth FORMAT JSON'
KEPT = ('SELECT count() AS kept, countIf(whole = 0) AS damaged FROM '
        '(SELECT run, min(complete) AS whole FROM openbc.kept_check GROUP BY run) FORMAT JSON')
WORDS = ('run', 'source', 'server', 'machine', 'build', 'scene')


class Stay(urllib.request.HTTPRedirectHandler):
    """No redirect is followed: it would take the account's password along."""

    def redirect_request(self, *args):
        return None


ask_store = urllib.request.build_opener(Stay).open


def state_of(p):
    """What became of one program's rows. While it sends, a gap may only be a batch still
    on its way, so gaps are counted once it is done."""
    if p['connected']:
        return 'sending'
    if not p['ended']:
        return 'silent'
    return 'gaps' if p['missing'] > 0 or p['lost'] > 0 else 'whole'


def health(path, ask=ask_store):
    """Who sent in the last day and whether it arrived, by run."""
    def number(x):
        return float(x or 0)

    def read(rows):
        runs = {}
        for r in rows(SENDERS):
            p = {k: r[k] if k in WORDS else number(r[k]) for k in r}
            p['state'] = state_of(p)
            runs.setdefault(p['run'], []).append(p)
        order = ('silent', 'gaps', 'sending', 'whole')
        out = []
        for run, senders in runs.items():
            told, missing = (sum(p[k] for p in senders) for k in ('told', 'missing'))
            out.append({'run': run, 'senders': senders, 'last': max(p['last'] for p in senders),
                        'state': min((p['state'] for p in senders), key=order.index),
                        'arrived': 1 - missing / told if told else None})
        growth, kept = rows(GROWTH)[0], rows(KEPT)[0]
        return {'runs': sorted(out, key=lambda r: -r['last']), 'kept': int(kept['kept']), 'damaged': int(kept['damaged']),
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
        out['full'] = bool(int(row['stopped']))
        out['builds'] = [dict(b, at=int(b['at']), ok=bool(int(b['ok']))) for b in rows(BUILDS) if 'build' in b]
        return out
    return reading(path, ask, read)
