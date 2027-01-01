"""Builds: main's results, the checks run on this PC, and which build each machine
and test flight used."""
import json
import os
import re
import subprocess
import time

from .flights import ending, landed, read_json, read_text, server_of
from .repo import run

KEPT = 14 * 86400
VERDICT = re.compile(r'(?m)^(?:\s*\d+\t)?CHECK (NOT )?GOOD\b.*$')


def check_result(text, command=''):
    """What a tool result says of a run of the check script, or None."""
    found = VERDICT.findall(text)
    if not found or ('check.sh' not in command and not re.search(r'(?m)^(?:\s*\d+\t)?suites: ', text)):
        return None
    lines = [re.sub(r'^\s*\d+\t', '', x).strip() for x in text.splitlines()]
    say = lambda start: next((x for x in reversed(lines) if x.startswith(start)), '')
    ok = not found[-1]
    # Not every "error": the tests of bad input print theirs when all is well.
    bad = list(dict.fromkeys(x for x in lines if re.search(r'\bFAIL|build rc=[1-9]|broke off|: (fatal )?error:|^make.*\*\*\*', x)))
    copy = re.search(r'check\.sh\s+(\S+)', command)
    copy = os.path.basename(copy[1].strip('"\'').rstrip('/\\')) if copy else ''
    if copy[:1] in ('<', '$'):              # a variable or the usage line, not a name
        copy = ''
    return {'ok': ok, 'suites': say('suites: '), 'windows': say('on Windows: '),
            'what': copy[7:] if copy.lower().startswith('obc-wt-') else copy,
            'lines': [] if ok else [x[:200] for x in bad[:8]]}


def recorded_checks(text):
    """The lines the check script writes, one a run: end, copy, commit (+ when the tree had
    changes), verdict, suites, Windows suites, seconds, which suites."""
    out = []
    for line in text.splitlines():
        f = line.split('\t')
        try:
            at, seconds = float(f[0]), float(f[6])
        except (ValueError, IndexError):
            continue
        if len(f) < 8 or f[3] not in ('good', 'not good'):
            continue
        copy = f[1].rstrip('/\\').replace('\\', '/').rsplit('/', 1)[-1]
        out.append({'at': at, 'ok': f[3] == 'good', 'what': copy[7:] if copy.lower().startswith('obc-wt-') else copy,
                    'commit': f[2], 'suites': f[4], 'windows': f[5], 'seconds': seconds, 'which': f[7],
                    'full': f[7] == 'all' and not f[2].endswith('+'), 'session': '', 'lines': []})
    return out


def joined(written, seen):
    """The script's record is the list; what a session saw of the same run adds whose it
    was and the lines that failed. A run seen before the record began stays as seen."""
    out, left = [dict(c) for c in written], []
    first = min((c['at'] for c in written), default=float('inf'))
    for c in seen:
        near = [w for w in out if not w['session'] and w['ok'] == c['ok'] and abs(w['at'] - c['at']) < 900
                and (not c['suites'] or c['suites'].endswith(w['suites']))]
        if near:
            best = min(near, key=lambda w: abs(w['at'] - c['at']))
            best.update(session=c['session'], lines=c['lines'])
        elif c['at'] < first:
            left.append(c)
    return sorted(out + left, key=lambda c: -c['at'])


def label(build):
    """One name for one build: the hash of the program file that some records add is left off."""
    words = str(build or '').split()
    if len(words) > 1 and re.fullmatch(r'[0-9a-f]{12}', words[-1]):
        words = words[:-1]
    return ' '.join(words)


def main_branch(config, count=6):
    """The newest commits of main, and what GitHub's builds said of the newest three."""
    out = []
    log = run(['git', 'log', f'-{count}', '--format=%H%x09%ct%x09%s', 'origin/main'], config.repo)
    for i, row in enumerate(log.strip().splitlines()):
        sha, at, title = row.split('\t', 2)
        checks = None
        if i < 3:
            answer = json.loads(run(['gh', 'api', 'repos/{owner}/{repo}/commits/' + sha + '/check-runs'], config.repo))
            checks = [{'name': c['name'], 'state': (c.get('conclusion') or c.get('status') or '?')}
                      for c in answer.get('check_runs', [])]
        out.append({'sha': sha[:7], 'at': int(at), 'title': title, 'checks': checks})
    return {'commits': out, 'at': time.time()}


def behind(config, name):
    """How far a build is behind main by its name, main-<commit> with or without a word after it: {missing: merges into
    main since then that changed the server, since: when the first of them came in, beside: whether the commit is none
    of main's, so that it may hold some of these already}. missing is None where the name tells no commit known here."""
    out, commit = {'missing': None, 'since': 0, 'beside': False}, re.fullmatch(r'(?:main-)?([0-9a-f]{7,40})(?:-[\w.-]+)?', name or '')
    if commit:
        try:
            # Of main's own line only: each is one merge, and counts where it changed what the server is made of.
            at = run(['git', 'log', '--first-parent', '--format=%ct', f'{commit[1]}..origin/main', '--', 'src', 'data'], config.repo).split()
            base = run(['git', 'merge-base', commit[1], 'origin/main'], config.repo).strip()
            out.update(missing=len(at), since=min(map(int, at), default=0), beside=not base.startswith(commit[1][:40]))
        except subprocess.CalledProcessError:
            pass                                    # no such commit here
    return out


def campaign_build(config):
    """What main's server has gained since the build the campaigns fly was made: {name, on: whether any machine is to
    fly it, missing: merges that changed the server, since: when the first of them came in}. `missing` is None where
    the build's name tells no commit of main."""
    said = read_json(os.path.join(config.farm, 'campaign.json'), {}) or {}
    name = str((said.get('build') or {}).get('name') or '')
    return dict(behind(config, name), name=name, on=any(h.get('on') for h in (said.get('hosts') or {}).values()))


RECORDS = ['docs/validation/' + n for n in ('checks.csv', 'runs.csv', 'closures.csv')]


def ages(config, farm):
    """What may be older than it looks: {flying: [{name, machines, and what behind() says}], the long matches in the air;
    pages: {made: when main's written-out pages of the checks were last made, newer: merges since then that changed
    the records they are made from}}."""
    flying = {}
    for m in (farm or {}).get('machines', []):
        live = (m.get('campaign') or {}).get('live') or {}
        if live.get('build') and live.get('server') != 'original':
            flying[live['build']] = flying.get(live['build'], 0) + 1
    last = run(['git', 'log', '-1', '--first-parent', '--format=%H %ct', 'origin/main', '--', 'docs/validation/STATUS.md'], config.repo).split()
    newer = run(['git', 'log', '--first-parent', '--format=%H', last[0] + '..origin/main', '--', *RECORDS], config.repo).split() if last else []
    return {'flying': [dict(behind(config, name), name=name, machines=n) for name, n in sorted(flying.items())],
            'pages': {'made': int(last[1]), 'newer': len(newer)} if last else None}


class Builds:
    """Put together from the other sources; the checks seen are kept, sessions end."""

    def __init__(self, config):
        self.config = config
        self.path = os.path.join(config.state, 'checks.json')
        self.checks = read_json(self.path) or []
        self.of_folder = {}                 # recording -> (end, build of ours)

    def add_checks(self, sessions):
        have = {(c['session'], round(c['at'])) for c in self.checks}
        new = [dict(c, session=s['name']) for s in sessions for c in s.get('checks', ())
               if (s['name'], round(c['at'])) not in have]
        keep = sorted((c for c in self.checks + new if c['at'] > time.time() - KEPT), key=lambda c: -c['at'])[:400]
        if keep != self.checks:
            self.checks = keep
            tmp = self.path + '.tmp'
            os.makedirs(self.config.state, exist_ok=True)
            with open(tmp, 'w', encoding='utf-8') as f:
                json.dump(keep, f)
            os.replace(tmp, self.path)

    def recorded(self, ends):
        """folder -> the build of ours it flew, read once."""
        out = {}
        for d, (end, *_) in ends.items():
            old = self.of_folder.get(d)
            if old and old[0] == end:
                out[d] = old
                continue
            said = read_json(os.path.join(d, 'run.json')) or {}
            out[d] = (end, label(said.get('openbc_build')) if said.get('server') == 'ours' else '')
        self.of_folder = out
        return out

    def look(self, sessions, ends, farm, campaign_live):
        self.add_checks(sessions or [])
        builds, machines = {}, {}

        def of(name):
            return builds.setdefault(name, {'build': name, 'flying': 0, 'home': 0, 'waiting': 0, 'done': 0, 'broke': 0,
                                            'recorded': 0, 'recorded_broke': 0, 'machines': set(),
                                            'first': 0, 'last': 0})

        def seen(b, at):
            if at:
                b['first'] = min(b['first'] or at, at)
                b['last'] = max(b['last'], at)

        for d, (end, name) in self.recorded(ends or {}).items():
            if name:
                b = of(name)
                b['recorded'] += 1
                b['recorded_broke'] += bool(ends[d][2])
                seen(b, end)
        for j in (farm or {}).get('jobs', []):
            name = label(j.get('build'))
            # The original server's flights carry the label too, but do not fly our build.
            if not name or server_of(j) != 'ours':
                continue
            # one called off, refused or interrupted says nothing about the build
            state = {'done': 'done', 'bad': 'broke'}.get(end[0]) if (end := ending(j)) else {'leased': 'flying', 'queued': 'waiting'}.get(j.get('state'))
            if landed(j):
                state = 'home'
            m = machines.setdefault(j.get('machine'), {'now': set(), 'last': '', 'at': 0}) if j.get('machine') else None
            if state == 'flying' and m:
                m['now'].add(name)
                of(name)['machines'].add(j['machine'])
            if m and (j.get('ended') or 0) > m['at']:
                m['at'], m['last'] = j['ended'], name
            if not state:
                continue
            b = of(name)
            b[state] += 1
            seen(b, j.get('ended') or j.get('started'))
        for name, live in (campaign_live or {}).items():
            if live:
                build = label(live)
                machines.setdefault(name, {'now': set(), 'last': '', 'at': 0})['now'].add(build)
                of(build)['machines'].add(name)
        rows = sorted((dict(b, machines=sorted(b['machines'])) for b in builds.values()),
                      key=lambda b: (not (b['flying'] or b['waiting'] or b['machines']), -b['last']))
        written = recorded_checks(read_text(os.path.join(self.config.shared, 'checks.tsv')))
        return {'checks': joined(written, self.checks)[:60], 'used': rows[:30],
                'machines': {k: {'now': sorted(v['now']), 'last': v['last']} for k, v in machines.items()},
                'at': time.time()}
