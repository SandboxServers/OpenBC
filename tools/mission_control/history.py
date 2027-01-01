"""What the page remembers, for trends and for "what happened while I was away": a sample of
the few numbers once a minute, and an event when something changes. SQLite, in the state
folder, outside the repository."""
import os
import sqlite3
import threading
import time

SETTLE = 600        # seconds until the alarms count although a source was never read


def events_between(old, new):
    """What changed between two snapshots, as (kind, key, text). Pure, so it has tests."""
    out = []

    def keyed(snap, part, key):
        return {x[key]: x for x in (snap.get(part) or [])}

    a, b = keyed(old, 'sessions', 'name'), keyed(new, 'sessions', 'name')
    for name, s in b.items():
        o = a.get(name)
        if old.get('sessions') is None:
            break
        if not o:
            out.append(('session', name, f'{s["short"]} started'))
            continue
        if o['status'] != s['status'] and s['status'] == 'ended':
            out.append(('session', name, f'{s["short"]} ended'))
        if s.get('report') and s['report'] != o.get('report'):
            out.append(('report', name, f'{s["short"]} to {s["report"]["to"]}: {s["report"]["text"][:240]}'))
    if old.get('alarms') is not None:
        was = {x['key']: x for x in old['alarms']}
        is_ = {x['key']: x for x in new.get('alarms', [])}
        for k, x in is_.items():
            if k not in was and x['kind'] != 'watch':
                out.append((x['kind'], k, x['title']))
        for k, x in was.items():
            if k not in is_ and x['kind'] != 'watch':
                out.append(('cleared', k, 'Cleared: ' + x['title']))
    known = old.get('pulls') is not None        # none open is known too
    pa = {p['number']: p for p in (old.get('pulls') or {}).get('pulls', [])}
    for p in (new.get('pulls') or {}).get('pulls', []):
        o = pa.get(p['number'])
        if known and (not o or o['state'] != p['state']):
            verb = {'open': 'opened', 'merged': 'merged', 'closed': 'closed'}[p['state']]
            out.append(('code', f'pr:{p["number"]}', f'PR #{p["number"]} {verb}: {p["title"]}'))
    ra, rb = old.get('records'), new.get('records')
    if ra and rb and ra['closed'] != rb['closed']:
        out.append(('progress', 'checks', f'Checks closed: {ra["closed"]} to {rb["closed"]} of {rb["checks"]}'))
    return out


def sample_of(snap):
    """The numbers kept once a minute: name -> value."""
    out = {}
    f = snap.get('flights')
    if f:
        for kind, s in f['slots'].items():
            out[f'slots_{kind}_taken'], out[f'slots_{kind}_limit'] = s['taken'], s['limit']
        out['flying'] = sum(j['state'] == 'run' for q in f['queues'] for j in q['jobs'])
        out['queued'] = sum(j['state'] == 'wait' for q in f['queues'] for j in q['jobs'])
    h = snap.get('host') or {}
    for key in ('cpu', 'memory_free_gb', 'own_cpu'):
        if h.get(key) is not None:
            out[key] = h[key]
    s = snap.get('sessions')
    if s is not None:
        out['sessions_busy'] = sum(x['status'] == 'busy' for x in s)
        out['sessions_alive'] = sum(x['alive'] for x in s)
        out['tokens_out'] = sum(x['tokens']['out'] for x in s)
    farm = snap.get('farm')
    if farm:
        out['machines_heard'] = sum(snap['now'] - m['heard'] < 180 for m in farm['machines'])
    r = snap.get('records')
    if r:
        out['checks_closed'] = r['closed']
    return out


class History:
    def __init__(self, config):
        os.makedirs(config.state, exist_ok=True)
        self.path = os.path.join(config.state, 'history.sqlite')
        self.lock = threading.Lock()
        self.last, self.sampled, self.began = {}, 0.0, 0.0
        with self.open() as db:
            db.execute('create table if not exists sample (at real, name text, value real)')
            db.execute('create index if not exists sample_at on sample (at)')
            db.execute('create table if not exists event (at real, kind text, key text, text text)')
            db.execute('create index if not exists event_at on event (at)')

    def open(self):
        return Closing(self.path)

    def add(self, kind, key, text, at=None):
        with self.lock, self.open() as db:
            db.execute('insert into event values (?,?,?,?)', (at or time.time(), kind, key, text))

    def note(self, snap):
        now = snap['now']
        self.began = self.began or now
        # Each part is compared once it has been read, whatever another still waits for. Only
        # the alarms build on all parts: they begin when all are read, or after a while.
        if snap.get('starting') and now - self.began < SETTLE:
            snap = {k: v for k, v in snap.items() if k != 'alarms'}
        found = events_between(self.last, snap) if self.last else []
        self.last = {**self.last, **{k: v for k, v in snap.items() if v is not None}}
        with self.lock, self.open() as db:
            db.executemany('insert into event values (?,?,?,?)', [(now, *e) for e in found])
            if now - self.sampled >= 60:
                self.sampled = now
                db.executemany('insert into sample values (?,?,?)', [(now, k, v) for k, v in sample_of(snap).items()])
                db.execute('delete from sample where at < ?', (now - 60 * 86400,))

    def events(self, limit=200, before=None, kinds=None):
        """The newest first. Whoever may see some kinds only asks for those: taken out afterwards, a busy day's
        others would leave nothing of them."""
        only = f' and kind in ({",".join("?" * len(kinds))})' if kinds else ''
        with self.lock, self.open() as db:
            rows = db.execute(f'select at,kind,key,text from event where at < ?{only} order by at desc limit ?',
                              (before or 1e12, *(kinds or ()), limit)).fetchall()
        return [dict(zip(('at', 'kind', 'key', 'text'), r)) for r in rows]

    def since(self, at):
        with self.lock, self.open() as db:
            rows = db.execute('select at,kind,key,text from event where at > ? order by at desc limit 5000', (at,)).fetchall()
        return [dict(zip(('at', 'kind', 'key', 'text'), r)) for r in rows]

    def series(self, names, hours=24, points=144):
        since = time.time() - hours * 3600
        step = hours * 3600 / points
        out = {n: [None] * points for n in names}
        with self.lock, self.open() as db:
            marks = ','.join('?' * len(names))
            for name, i, v in db.execute(
                    f'select name, cast((at - ?) / ? as int), avg(value) from sample where at >= ? '
                    f'and name in ({marks}) group by 1, 2', (since, step, since, *names)):
                if 0 <= i < points:
                    out[name][i] = round(v, 2)
        return {'since': since, 'step': step, 'series': out}


class Closing:
    """A connection that is closed again, so that the file is nobody's between the uses."""

    def __init__(self, path):
        self.path = path

    def __enter__(self):
        self.db = sqlite3.connect(self.path, timeout=10)
        return self.db

    def __exit__(self, kind, *a):
        if kind is None:
            self.db.commit()
        self.db.close()
