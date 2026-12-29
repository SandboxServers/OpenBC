"""Why each check stands as it does, one doll inside the other: the goal, a milestone, an
area, a check, one run of it, one step of that run. Every level says what it is.

The words come from docs/validation at the newest records; only the areas, which have no
description there, are described here. Recordings are looked up on this PC's disk."""
import csv
import glob
import io
import json
import os
import re
import subprocess
import threading

from .flights import read_json
from .repo import run

FOLDER = 'docs/validation/'
GOAL = ('OpenBC\'s server should play like the original dedicated server of 2002, so that nobody at an original '
        'client can tell the two apart. Each way in which they could differ is written down as one check. A check '
        'is closed once it is shown to match, shown to be out of reach, or different on purpose.')
AREAS = {
    'Evidence and instrumentation': 'Whether the test tools can be believed: they must notice a difference, and must not pass when something is missing.',
    'Coverage reconciliation': 'Whether the list of checks is complete: the original\'s functions, messages and menus held against it.',
    'Headless launch and discovery': 'Starting the server with nobody at it, and being found by players in the game\'s own server list.',
    'Admission and identity': 'Getting in: seats, names, passwords, changed files, leaving, and coming back.',
    'World, lifecycle and recovery': 'Ships and objects appearing and going, and what somebody who joins late is told of them.',
    'Helm and host simulation': 'How ships fly: speed, turning, damaged engines, and what the server makes of it.',
    'What each observer receives': 'How often and how exactly each player is told about every other ship.',
    'Reference dispatcher': 'Every kind of message the original server accepts, and whether ours does the same with it.',
    'OpenBC wire inventory': 'Every kind of message our server sends, held against what the original sends.',
    'Sensors, tactical selection and automation': 'Finding, identifying and targeting ships, and what the crew does by itself.',
    'Engineering and resource accounting': 'Power: what is made, what each system uses, and what happens when it runs out.',
    'Damage control': 'The repair queue: what is mended first, how fast, and with how many crews.',
    'Shields': 'Six shield facings: how they take hits, let damage through, recharge and are balanced.',
    'Cloaking and visibility': 'Hiding a ship and coming back, and what others can see and do meanwhile.',
    'Shared weapon controls': 'Firing in general: tapping, holding, stopping, grouping, and firing without a lock.',
    'Phasers and bank behavior': 'Beam weapons: arcs, range, power levels, charge and damage.',
    'Torpedoes, pulse weapons and tracking': 'Everything that flies: loading, launching, homing and running out.',
    'Tractor beams': 'Holding, towing, pulling and pushing other ships.',
    'Hit resolution and destructive geometry': 'Where a hit lands, which systems it hurts, and the holes it leaves.',
    'Ramming and environments': 'Collisions between ships, and with the things around them.',
    'Ship roster': 'Every ship a player can choose, flown and fought once with all it has.',
    'Projectile inventory': 'Every kind of torpedo and pulse bolt, fired once from each launcher that has it.',
    'Rules, social play and mission scripts': 'The game modes: free for all, teams, factions, limits and chat.',
    'Death, scoring and next round': 'Dying, who gets the points, the end of a round and the start of the next.',
    'System inventory': 'Every map, in every mode that offers it.',
    'Transport and endurance': 'Bad networks and long sessions: loss, delay, and hours without a fault.',
    'Dedicated policies and deployment': 'What a server\'s owner sets, and what the server does when left alone.',
    'Full match acceptance': 'Whole matches from the first start to the last kill, with everything at once.',
    'Interactions': 'Systems acting on each other, where each alone may be right and the two together not.',
}
WAYS = {
    'packets': 'the messages of both servers were recorded and compared',
    'test': 'a test of our own fails when this is broken',
    'audit': 'everything it covers was gone through and accounted for',
    'statistics': 'what varies was compared over many runs',
    'hand': 'a person looked at it',
}
# What can be read of a recording that has no steps, or beside them.
FILES = ('console.txt', 'steps.json', 'run.json', 'compared.txt', 'compared-all.txt', 'server.out', 'result.txt')
OF_A_RUN = {
    'Matched': 'This run came out as on the original, within what the original varies by itself.',
    'Different': 'This run did not come out as on the original.',
    'Inconclusive': 'This run does not count for or against: the comparison could not settle it.',
    'In progress': 'This run covers a part of the check.',
    'Deviation': 'This run shows a difference that is wanted.',
}


def rows_of(text):
    return list(csv.DictReader(io.StringIO(text)))


def plain(text):
    """Markdown links as their words."""
    return re.sub(r'\[([^\]]*)\]\([^)]*\)', r'\1', text).replace('(see below)', '').strip()


def words_of(readme):
    """The README's own tables: what each status and finding means, when a milestone is done."""
    out = {}
    for line in readme.splitlines():
        cells = [plain(c).strip('`') for c in line.strip().strip('|').split('|')] if line.startswith('|') else []
        if len(cells) >= 2 and cells[0] and not set(cells[0]) <= set('-: '):
            out.setdefault(cells[0], cells[1:])
    return out


def many(n, one, more=None):
    return f'{n} {one if n == 1 else more or one + "s"}'


def ungraded(r):
    """A run somebody read from its logs: it tells something, but closes nothing."""
    return r['status'] == 'Inconclusive' and 'not by the grader' in (r.get('evidence') or '')


def why(row, runs, closure):
    """One sentence: what puts this check into its state. Said from the records, not judged."""
    status, finding, build = row['status'], (row.get('finding') or '').strip(), row.get('build') or 'a build'
    n = {}
    for r in runs:
        n[r['status']] = n.get(r['status'], 0) + 1
    count = ', '.join(f'{n[k]} {w}' for k, w in (('Matched', 'as the original'), ('Different', 'different'),
                                                ('Deviation', 'different on purpose'), ('In progress', 'covering a part'),
                                                ('Inconclusive', 'inconclusive')) if n.get(k))
    ran = f'{many(len(runs), "run")} on record: {count}.' if runs else ''
    by_hand = sum(ungraded(r) for r in runs)
    if by_hand:
        ran += f' {by_hand} of them {"was" if by_hand == 1 else "were"} read from the logs and not judged by the grader, so {"it does" if by_hand == 1 else "they do"} not count towards closing it, whatever came out.'
    if status == 'Open':
        return ' '.join(x for x in ('Nobody has worked on it yet.', 'There is a first note.' if row.get('evidence') else '', ran) if x)
    if status == 'Matched':
        return f'It came out as on the original often enough to count. {ran}'.strip()
    if status == 'Proven':
        way = WAYS.get((closure or {}).get('way'), '')
        return f'Shown without paired games: {way}.' if way else 'Shown another way than by paired games.'
    if status == 'Excluded':
        return 'It cannot come up in a game on a dedicated server.'
    if status == 'Deviation':
        return f'Ours does this differently on purpose. {ran}'.strip()
    if status == 'Inconclusive':
        return f'It was tried, and what came out does not settle it. {ran}'.strip()
    said = {'seen': f'A difference was seen with {build} and is not fixed yet.',
            'fixed': f'A difference is fixed since {build}, but the fix has not been held against the original yet.',
            'checked': f'A difference was fixed and, with {build}, held against the original; the rest of the check is still to do.',
            }.get(finding, 'A difference is confirmed.' if status == 'Different' else
                  'Its runs match so far, but the records do not call the whole check done.' if n.get('Matched', 0) == len(runs) > 0 else
                  'A part of it is known; that is not enough to close it.')
    return f'{said} {ran or "No run of it is on record."}'


def server_of(folder):
    name = os.path.basename(folder)
    for word in ('stock', 'ours'):
        if re.search(rf'(^|-){word}(-|$)', name):
            return word
    said = (read_json(os.path.join(folder, 'run.json')) or {})
    return said.get('server', '') if isinstance(said, dict) else ''


def number(text):
    return '100' if text == '*' else text       # the pilot writes a whole hull as a star


def seen_by(screen):
    """What one player's screen had at the end of a step, as {what: value}."""
    out = {}
    if not isinstance(screen, dict):
        return out
    for name, ship in (screen.get('ships') or {}).items():
        if not isinstance(ship, dict):
            continue
        at = ship.get('at')
        out[f'{name}: destroyed'] = {'0': 'no', '1': 'yes'}.get(str(ship.get('dead')), str(ship.get('dead', '')))
        out[f'{name}: hull'] = number(str(ship.get('hull', '')))
        out[f'{name}: shields'] = str(ship.get('shields', '')).replace(',', ', ')
        out[f'{name}: place'] = ', '.join(f'{x:.1f}' for x in at) if isinstance(at, list) and \
            all(isinstance(x, (int, float)) for x in at) else ''
        out[f'{name}: settings'] = str(ship.get('gear', ''))
    out['scores'] = str(screen.get('scores', ''))
    out['screen shows'] = str(screen.get('state', ''))
    if screen.get('errors'):
        out['script errors'] = '; '.join(str(e) for e in screen['errors'])[:500]
    return out


class Evidence:
    def __init__(self, config):
        self.config, self.lock = config, threading.Lock()
        self.commit = None
        self.data = None
        self.versions = {}                  # commit -> {check: (status, finding)}

    def text(self, commit, name):
        try:
            return run(['git', 'show', f'{commit}:{FOLDER}{name}'], self.config.repo)
        except subprocess.CalledProcessError:
            return ''                       # older records lack some of these

    def load(self, ref, rows, main_rows):
        """Read what belongs to these records, once for each commit of them."""
        commit = run(['git', 'rev-parse', ref], self.config.repo).strip()
        main = run(['git', 'rev-parse', 'origin/main'], self.config.repo).strip()
        if (commit, main) == self.commit:
            return self.data
        runs, keys = {}, set()
        for r in rows_of(self.text(commit, 'runs.csv')):
            key, i = r['run_id'], 2
            while (r['case_id'], key) in keys:
                key, i = f'{r["run_id"]} ({i})', i + 1
            keys.add((r['case_id'], key))
            runs.setdefault(r['case_id'], []).append(dict(r, key=key))
        rules = {}
        listed = run(['git', 'ls-tree', '--name-only', commit, FOLDER + 'rules/'], self.config.repo).split()
        for f in listed:
            for r in rows_of(self.text(commit, f[len(FOLDER):]).partition('\n')[2]):
                for case in re.split(r'[;,\s]+', r.get('check') or ''):
                    if case:
                        rules.setdefault(case, []).append(r)
        try:
            scenes = json.loads(self.text(commit, 'scenes.json') or '{}')
        except ValueError:
            scenes = {}
        reference = re.search(r'https://github\.com/[^)\s]+/blob/[0-9a-f]{40}/src/game/', self.text(commit, 'CHECKLIST.md'))
        data = {'commit': commit, 'rows': {r['id']: r for r in rows}, 'runs': runs, 'rules': rules, 'scenes': scenes,
                'closures': {r['id']: r for r in rows_of(self.text(commit, 'closures.csv'))},
                'main': {r['id']: r['status'] for r in main_rows}, 'words': words_of(self.text(commit, 'README.md')),
                'reference': reference[0] if reference else '', 'changes': self.changes(commit)}
        with self.lock:
            self.data, self.commit = data, (commit, main)
        return data

    def changes(self, commit):
        """check -> [(time, commit, what the commit says, status, finding)], when its state changed."""
        path, out, last = FOLDER + 'checks.csv', {}, {}
        log = run(['git', 'log', commit, '--first-parent', '--reverse', '--format=%H%x09%ct%x09%s', '--', path], self.config.repo)
        for line in log.splitlines():
            sha, at, said = line.split('\t', 2)
            if sha not in self.versions:
                try:
                    self.versions[sha] = {r['id']: (r['status'], (r.get('finding') or '').strip())
                                          for r in rows_of(self.text(sha, 'checks.csv'))}
                except KeyError:
                    self.versions[sha] = {}
            for case, now in self.versions[sha].items():
                if last.get(case) != now:
                    last[case] = now
                    out.setdefault(case, []).append({'at': int(at), 'commit': sha[:7], 'why': said,
                                                     'status': now[0], 'finding': now[1]})
        return out

    def outline(self):
        """What the upper levels show; the page asks for it when the records have moved."""
        data = self.data
        if not data:
            return None
        words = data['words']
        first = lambda key: (words.get(key) or [''])[0]
        return {
            'commit': data['commit'][:7], 'goal': GOAL,
            'areas': {r['group']: AREAS.get(r['group'], '') for r in data['rows'].values()},
            'done_when': {k: v[1] for k, v in words.items() if re.fullmatch(r'M\d', k) and len(v) > 1},
            'meaning': {k: first(k) for k in {r['status'] for r in data['rows'].values()}},
            'cells': [[r['id'], r['milestone'], r['status'], (r.get('finding') or '').strip(), r['action'], r['group'],
                       why(r, data['runs'].get(r['id'], []), data['closures'].get(r['id'])),
                       len(data['runs'].get(r['id'], []))] for r in data['rows'].values()]}

    # ---- the inner levels, asked for one at a time

    def check(self, case):
        d = self.data
        row = d and d['rows'].get(case)
        if not row:
            return None
        runs, words = d['runs'].get(case, []), d['words']
        finding = (row.get('finding') or '').strip()
        return {
            'id': case, 'milestone': row['milestone'], 'group': row['group'], 'status': row['status'],
            'meaning': (words.get(row['status']) or [''])[0], 'why': why(row, runs, d['closures'].get(case)),
            'finding': finding, 'finding_means': (words.get(finding) or [''])[0] if finding else '',
            'build': row.get('build', ''), 'main': d['main'].get(case, ''), 'do': row['action'], 'expect': row['grade'],
            'known': row.get('evidence', ''), 'remark': row.get('note', ''), 'issue': row.get('issue', ''),
            'proof': d['closures'].get(case), 'way': WAYS.get((d['closures'].get(case) or {}).get('way'), ''),
            'runs': [{k: r[k] for k in ('key', 'variant', 'date', 'status', 'openbc_build', 'actual', 'first_difference')} for r in runs],
            'rules': [{'rule': r['rule'], 'source': r['source'], 'decides': r['decides'], 'there': r['there'],
                       'ours': r['ours'], 'proof': r['proof'], 'flown': r['flown'], 'remark': r['note']}
                      for r in d['rules'].get(case, [])],
            'changes': d['changes'].get(case, []), 'source': row.get('source', ''), 'ref': row.get('ref', ''),
            'reference': d['reference'], 'hook': row.get('hook', ''), 'commit': d['commit'][:7]}

    def folders(self, evidence):
        """The recordings a run names ("fights-x/a-stock and a-ours", "fights-x, a-*") that are on this PC."""
        out, parts = [], re.split(r'(fights-[\w-]+)', evidence or '')
        for name, rest in zip(parts[1::2], parts[2::2]):
            for base in glob.glob(os.path.join(glob.escape(self.config.trees), 'OBC-wt-*', 'build-win', name)):
                before = ''
                for token in re.findall(r'[\w.*-]+', rest):
                    token = token.rstrip('.')
                    if token.startswith('-') and before:            # "a-stock-client and -ours-client"
                        token = re.sub(r'-(stock|ours)(-client)?$', '', before) + token
                    if not token.strip('.*-') or '..' in token:
                        continue
                    for d in sorted(glob.glob(os.path.join(glob.escape(base), token)))[:8]:
                        if os.path.isdir(d) and d not in out:
                            out.append(d)
                            before = os.path.basename(d)
        return out[:16]

    def a_run(self, case, key):
        d = self.data
        r = next((r for r in (d or {'runs': {}})['runs'].get(case, []) if r['key'] == key), None)
        return r, (self.folders(r['evidence']) if r else [])

    def steps(self, folders):
        """[(server, folder, its steps)] of the recordings that have any."""
        out = []
        for f in folders:
            steps = read_json(os.path.join(f, 'steps.json'))
            if isinstance(steps, list) and all(isinstance(s, dict) for s in steps):
                out.append((server_of(f), os.path.basename(f), steps))
        return sorted(out, key=lambda x: x[0] != 'stock')

    def run(self, case, key, signed):
        r, folders = self.a_run(case, key)
        if not r:
            return None
        scene = (r.get('scene') or '').split()
        about = next((s.get('about', '') for s in self.data['scenes'].get(scene[0], [])
                      if len(scene) > 1 and str(s.get('version')) == scene[1]), '') if scene else ''
        out = dict({k: v for k, v in r.items() if k not in ('evidence', 'key')}, key=key, meaning='This run was read from its logs and not judged by the grader, so it does not count '
                   'towards closing the check, whatever came out.' if ungraded(r) else OF_A_RUN.get(r['status'], ''),
                   named=r['evidence'], scene_about=about, recordings=len(folders))
        if signed:
            steps = self.steps(folders)
            out['folders'] = [{'server': server_of(f), 'name': os.path.basename(f),
                               'files': [n for n in FILES if os.path.isfile(os.path.join(f, n))]} for f in folders]
            out['steps'] = [{'what': next((s[i].get('what', '') for _, _, s in steps if i < len(s)), ''),
                             'answers': [str(s[i].get('answer', '')) if i < len(s) else None for _, _, s in steps]}
                            for i in range(max((len(s) for _, _, s in steps), default=0))]
            out['of'] = [{'server': server, 'name': name} for server, name, _ in steps]
        return out

    def file(self, case, key, n, name, most=40000):
        """A recording's own file, its beginning. Only of the run's folders, only files of the list."""
        r, folders = self.a_run(case, key)
        if not r or name not in FILES or not 0 <= n < len(folders):
            return None
        try:
            with open(os.path.join(folders[n], name), encoding='utf-8', errors='replace') as f:
                text = f.read(most + 1)
        except OSError:
            return None
        return {'name': name, 'folder': os.path.basename(folders[n]), 'server': server_of(folders[n]),
                'text': text[:most], 'cut': len(text) > most}

    def step(self, case, key, n):
        """One step: what each player's screen had, a column for each recording."""
        r, folders = self.a_run(case, key)
        steps = self.steps(folders) if r else []
        if not 0 <= n < max((len(s) for _, _, s in steps), default=0):
            return None
        mine = [s[n] if n < len(s) else {} for _, _, s in steps]
        screens = []
        for who in sorted({k for s in mine for k, v in s.items() if isinstance(v, dict) and 'ships' in v}):
            seen = [seen_by(s.get(who)) for s in mine]
            names = list(dict.fromkeys(k for one in seen for k in one))
            screens.append({'who': who, 'rows': [[k] + [one.get(k, '') for one in seen] for k in names]})
        took = [round(s['ended'] - s['began'], 1) if isinstance(s.get('ended'), float) and isinstance(s.get('began'), float)
                else None for s in mine]
        return {'n': n, 'count': max(len(s) for _, _, s in steps), 'what': next((s['what'] for s in mine if s.get('what')), ''),
                'of': [{'server': server, 'name': name} for server, name, _ in steps],
                'answers': [str(s.get('answer', '')) for s in mine], 'seconds': took, 'screens': screens}
