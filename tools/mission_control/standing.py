"""What the closed checks are worth today: whether each still holds on the build in question, how
many can be renewed by a flight that needs nobody, and what changed each day. The build in question
is the frozen one, the build that checks are being renewed on, if the shared folder names one; main's
newest is then counted beside it. With none named it is main's newest. The few merges before that are
counted too, so that a reader can choose the build.

A check is closed on one build. When code it rests on changes, tools/evidence calls it old: not wrong,
but not confirmed either. That reckoning takes minutes, so it runs in a process of its own, at low
priority, when main has moved, and its last answer is kept. New and reopened checks are read from the
history of the tables; renewed ones only from the answers kept here, so not from before the first."""
import json
import os
import re
import subprocess
import sys
import threading
import time

from . import records
from .repo import run

LOW = getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0) | getattr(subprocess, 'CREATE_NO_WINDOW', 0)
STANDS = {'holds', 'ground'}
STATES = ('holds', 'ground', 'old', 'differs', 'unknown')     # the tool's own; what the page calls them is in app.js
BEFORE = 4                                              # so many of main's merges before its newest: each costs the reckoning half a minute, a new one more
ITSELF = {'test', 'our test', 'audit', 'source'}       # shown anew by every run of the tests, or read from the source
AGAIN = 1800                                            # at most this often, however fast main moves
MAIN = 'origin/main'
FROZEN = 'frozen-build.txt'                             # one line in the shared folder: the commit of the frozen build
INPUTS = ('renewals.tsv', 'proven-scenes', 'undrawn-scenes', 'drawn-flies')     # of the shared folder: what the reckoning reads beside git


def day(at):
    return time.strftime('%Y-%m-%d', time.localtime(at))


def split(rows):
    """Every check once, by where it stands in the tables."""
    out = {'closed': [], 'partly': [], 'different': [], 'open': [], 'approved': []}
    for r in rows:
        s = r['status']
        out['closed' if s in records.CLOSED else 'different' if s == 'Different' else 'open' if s == 'Open' else 'partly'].append(r['id'])
        if s == 'Deviation':
            out['approved'].append(r['id'])
    return out


def way(check, jobs):
    """How an old result can be shown again: 'alone' when a scene that needs no other tool renews all of it,
    'screen' when such a scene has to be drawn, 'proof' when flying it without a picture is not proven to be
    the same yet, None when no such way is on record."""
    mine = [j for j in jobs if check['id'] in j['checks']]
    named = {j['scene'] for j in mine}
    parts = [str(e.get('scene') or '').split(' ')[0] for e in check.get('renew') or []]
    if not mine or any(j.get('also needs') for j in mine) or any(p not in named for p in parts):
        return None
    return 'screen' if any(j['drawn'] for j in mine) else 'proof' if any('proof' in (j.get('waits') or '') for j in mine) else 'alone'


def reckon(report):
    """What tools/evidence says, one short entry for each check; main: whether each stands on main's newest; builds: the tool's own word for each, on every build asked for."""
    t = report['targets'][0]
    m = next((x for x in report['targets'][1:] if x.get('name') != 'before'), t)
    return {'commit': t['target'], 'frozen': m is not t, 'made': report['made'],       # main is asked about beside it only when a build is frozen
            'main': {'commit': m['target'], 'checks': {c['id']: c['state'] in STANDS for c in m['checks']}},
            'checks': {c['id']: {'stands': c['state'] in STANDS, 'closed': c.get('status') in records.CLOSED, 'by': c.get('by'),
                                 'way': 'itself' if c['state'] in STANDS and c.get('by') in ITSELF else None if c['state'] in STANDS else way(c, t['jobs'])}
                       for c in t['checks']},
            'builds': [{'commit': x['target'], 'states': {c['id']: c['state'] for c in x['checks']}} for x in report['targets']]}


def builds(got, closed, frozen, main, merges):
    """The closed checks on each build that was asked about, the build in question first. merges: {commit: (its
    pull request, title)}. A check the reckoning has not seen yet is counted apart, never as holding."""
    out = {}
    for b in got.get('builds') or []:
        said = {s: [k for k in closed if b['states'].get(k) == s] for s in STATES}
        pr, title = merges.get(b['commit'], (None, ''))
        out.setdefault(b['commit'], {
            'commit': b['commit'][:8], 'pr': pr, 'title': title, 'frozen': b['commit'] == frozen, 'main': b['commit'] == main,
            'holding': sum(len(said[s]) for s in STANDS), **{s: len(v) for s, v in said.items()},
            'unsaid': len(closed) - sum(len(v) for v in said.values()), 'which': {s: said[s] for s in STATES if s not in STANDS}})
    return list(out.values())


def by_day(tables, stood, today, days=10, on=None):
    """tables: [(day, ids closed)] of every change of the records, oldest first; stood: {day: {closed check: stands}},
    as last reckoned that day. Every change counts, also one taken back the same day. -> newest first;
    renewed and grew_old are None where the reckoning before it is not known, and where it was for another frozen build
    (on: {day: that build}): then the question changed, not the checks."""
    on = on or {}
    empty, told, ever, was = {'new': 0, 'again': 0, 'reopened': 0, 'net': 0, 'renewed': None, 'grew_old': None}, {}, set(), set()
    for d, closed in tables:
        r = told.setdefault(d, {'day': d, **empty})
        r['new'] += len(closed - ever)
        r['again'] += len((closed & ever) - was)
        r['reopened'] += len(was - closed)
        r['net'] += len(closed) - len(was)
        ever, was = ever | closed, closed
    marks = sorted(stood)
    for before, d in zip(marks, marks[1:]):
        r = told.setdefault(d, {'day': d, **empty})
        if on.get(before) != on.get(d):
            continue
        a, b = stood[before], stood[d]
        r['renewed'] = sum(k in a and not a[k] and v for k, v in b.items())
        r['grew_old'] = sum(k in a and a[k] and not v for k, v in b.items())
    told.setdefault(today, {'day': today, **empty})
    return sorted(told.values(), key=lambda r: r['day'], reverse=True)[:days]


class Standing:
    def __init__(self, config, ask=None):
        self.config, self.ask, self.paused = config, ask or self.evidence, getattr(config, 'evidence_paused', False)
        self.path = os.path.join(config.state, 'standing.json')
        self.tables, self.lock, self.busy, self.error, self.tried = {}, threading.Lock(), False, None, 0
        try:
            with open(self.path, encoding='utf-8') as f:
                self.kept = json.load(f)
        except (OSError, ValueError):
            self.kept = {'now': None, 'days': {}}

    def frozen(self):
        """-> (the whole name of the frozen build or None, what is wrong with the line that names it or None)."""
        try:
            with open(os.path.join(self.config.shared, FROZEN), encoding='utf-8-sig') as f:
                word = f.readline(200).strip()
        except FileNotFoundError:
            return None, None
        except (OSError, ValueError):
            return None, 'cannot be read'
        if not re.fullmatch('[0-9a-f]{7,40}', word):
            return None, 'names no commit'
        try:
            return run(['git', 'rev-parse', '--verify', '--quiet', word + '^{commit}'], self.config.repo).strip(), None
        except subprocess.CalledProcessError:
            return None, 'names a commit that is not known here'

    def merges(self, most=60):
        """{commit: (pull request or None, title)} of main's last merges, newest first."""
        try:
            said = run(['git', 'log', MAIN, '--first-parent', f'-{most}', '--format=%H%x1f%s%x1f%b%x1e'], self.config.repo)
        except (subprocess.CalledProcessError, OSError):
            return {}
        out = {}
        for entry in said.split('\x1e'):
            commit, _, rest = entry.strip().partition('\x1f')
            subject, _, body = rest.partition('\x1f')
            pr = re.match(r'Merge pull request #(\d+)', subject)
            if commit:
                out[commit] = (int(pr[1]) if pr else None, ((body.strip().splitlines() or [''])[0] if pr else subject)[:120])
        return out

    def evidence(self):
        folder = os.path.join(self.config.state, 'evidence')
        os.makedirs(folder, exist_ok=True)
        out = os.path.join(folder, 'holds.json')
        frozen = self.frozen()[0]
        before = [c for c in list(self.merges(BEFORE + 1))[1:] if c != frozen]
        python = getattr(self.config, 'evidence_python', '') or sys.executable.replace('pythonw', 'python')
        done = subprocess.run([python, '-B', os.path.join('tools', 'evidence'), 'holds', '--target', frozen or MAIN,
                               *(['--also', 'main=' + MAIN] if frozen else []),
                               *(w for c in before for w in ('--also', 'before=' + c)), '--records', MAIN,
                               '--shared', self.config.shared, '--state', folder, '--json', out], cwd=self.config.repo, capture_output=True, text=True,
                              errors='replace', timeout=3000, creationflags=LOW)
        if done.returncode:
            raise RuntimeError((done.stderr.strip().splitlines() or ['failed'])[-1][:200])
        with open(out, encoding='utf-8') as f:
            return json.load(f)

    def inputs(self):
        """The state of the files a renewal is written to: they change without main moving."""
        out = []
        for name in INPUTS:
            try:
                s = os.stat(os.path.join(self.config.shared, name))
                out.append([name, s.st_size, s.st_mtime_ns])
            except OSError:
                out.append([name, None, None])
        return out

    def make(self):
        try:
            inputs = self.inputs()                              # before it is asked: what comes meanwhile is asked for again
            got = dict(reckon(self.ask()), inputs=inputs)
            days = dict(self.kept['days'], **{day(got['made']): {k: c['stands'] for k, c in got['checks'].items() if c['closed']}})
            on = dict(self.kept.get('on', {}), **{day(got['made']): got['commit'] if got['frozen'] else ''})
            kept = {'now': got, 'days': {d: days[d] for d in sorted(days)[-30:]}, 'on': {d: on[d] for d in sorted(on)[-30:]}}
            os.makedirs(os.path.dirname(self.path), exist_ok=True)
            with open(self.path + '.new', 'w', encoding='utf-8') as f:
                json.dump(kept, f)
            os.replace(self.path + '.new', self.path)
            self.kept, self.error = kept, None
        except Exception as e:
            self.error = f'{type(e).__name__}: {e}'[:200]
        finally:
            self.busy = False

    def fresh(self, commit, now, main=None):
        """commit: the build in question, main: main's newest."""
        if self.paused:
            return
        with self.lock:
            had = self.kept['now'] or {}
            if self.busy or now - self.tried < AGAIN or (
                    'builds' in had and had.get('commit') == commit and (had.get('main') or {}).get('commit') == (main or commit) and had.get('inputs') == self.inputs()):
                return
            self.busy, self.tried = True, now
        threading.Thread(target=self.make, daemon=True).start()

    def changes(self):
        """[(day, the checks closed)] at every commit of main that changed the tables, oldest first."""
        out = []
        for line in run(['git', 'log', MAIN, '--first-parent', '--reverse', '--format=%H %ct', '--', records.PATH], self.config.repo).splitlines():
            commit, at = line.split()
            if commit not in self.tables:
                try:
                    rows = records.parse(run(['git', 'show', f'{commit}:{records.PATH}'], self.config.repo))
                    self.tables[commit] = {r['id'] for r in rows if r['status'] in records.CLOSED}
                except (subprocess.CalledProcessError, KeyError):
                    continue
            out.append((day(int(at)), self.tables[commit]))
        return out

    def look(self):
        now = time.time()
        commit = run(['git', 'rev-parse', MAIN], self.config.repo).strip()
        rows = records.parse(run(['git', 'show', f'{MAIN}:{records.PATH}'], self.config.repo))
        frozen, wrong = self.frozen()
        self.fresh(frozen or commit, now, commit)
        at, s, stood, on = self.kept['now'], split(rows), self.kept['days'], self.kept.get('on', {})
        if at and at['commit'] == (frozen or commit) and stood: # the build is the same one still: so it stands today too
            on = {**on, day(now): on.get(max(stood))}
            stood = {**stood, day(now): stood[max(stood)]}
        out = {'checks': len(rows), 'commit': commit[:8], 'frozen': frozen and frozen[:8], 'wrong': wrong, 'making': self.busy, 'paused': self.paused, 'failed': self.error,
               **{k: len(v) for k, v in s.items()}, 'days': by_day(self.changes(), stood, day(now), on=on), 'on': None}
        if at:
            got = at['checks']
            old = [k for k in s['closed'] if k in got and not got[k]['stands']]
            if at.get('main'):
                newest = at['main']['checks']
                out['newest'] = {'commit': at['main']['commit'][:8], 'backed': sum(bool(newest.get(k)) for k in s['closed'])}
            out['builds'] = builds(at, s['closed'], frozen, commit, self.merges())
            out['on'] = {'commit': at['commit'][:8], 'made': at['made'], 'backed': sum(k in got and got[k]['stands'] for k in s['closed']),
                         'waiting': len(old), 'unsaid': sum(k not in got for k in s['closed']), 'old': old,
                         'itself': sum(k in got and got[k]['way'] == 'itself' for k in s['closed']),
                         **{w: sorted(k for k in old if got[k]['way'] == w) for w in ('alone', 'screen', 'proof')}}
        return out
