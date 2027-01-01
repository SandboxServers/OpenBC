"""Which verdicts still hold on a given build, which are old and by what change, and what
would renew them.

A verdict is 'holds' when nothing it rests on differs between the build it was flown with
and the target; 'ground' when only code that every game runs through, or that every flight
needs, differs; 'old' when code of the areas the check judges differs; 'unknown' when the
build of its evidence cannot be told."""
import collections
import csv
import io
import os
import subprocess

import areas
import history
import renew
import scenes

FOLDER = 'docs/validation/'
ORDER = ['holds', 'ground', 'unknown', 'old', 'differs']
CLOSING = ('Matched', 'Different', 'Deviation')
PAIRS = 3


class Records:
    """The check register and the runs, from a commit or from the files of this checkout."""

    def __init__(self, git, ref=None):
        self.git, self.ref = git, ref
        self.checks, self.runs = self.table('checks.csv'), self.table('runs.csv')
        self.closures = {r['id']: r for r in self.table('closures.csv')}
        self.by_case = collections.defaultdict(list)
        for row in self.runs:
            self.by_case[row['case_id']].append(row)

    def table(self, name):
        if self.ref:
            text = self.git.run('show', f'{self.ref}:{FOLDER}{name}').decode('utf-8-sig')
        else:
            with open(os.path.join(self.git.repo, FOLDER, name), encoding='utf-8-sig', newline='') as f:
                text = f.read()
        return list(csv.DictReader(io.StringIO(text)))

    def entered(self, case):
        """The commit that last wrote a check's line in closures.csv."""
        try:
            out = self.git.run('log', '-1', '--format=%H', f'-G^{case},', self.ref or 'HEAD', '--',
                               FOLDER + 'closures.csv')
        except subprocess.CalledProcessError:
            return None
        return out.decode().strip() or None


SURE = 0.8      # how often a difference has to be noticed to count as one that would be


def fineness(pairs):
    """The smallest share of games a difference has to show in for so many pairs of runs
    to include one of them SURE of the time: each pair is one draw. It says nothing of
    what the grader does not read, nor of a difference smaller than its tolerances."""
    return 1 - (1 - SURE) ** (1 / pairs) if pairs else None


def judged_areas(check):
    group = areas.GROUPS.get(check['group'], ['*'])
    return group + [a for a in areas.CHECKS.get(check.get('id'), []) if a not in group]


def brief(changes, subjects):
    """The changed names and the commits that changed them, for reading."""
    commits = collections.OrderedDict()
    for c in changes:
        for h in c['commits'] or ['?']:
            commits.setdefault((h, c['direction']), []).append(c['name'])
    return [{'commit': h, 'subject': subjects.get(h, 'not found in the log'), 'missing': d == 'missing',
             'changes': sorted(set(n))} for (h, d), n in commits.items()]


class Judge:
    def __init__(self, git, records, target, recorded, builds=None, state=None, renewals=(),
                 changes=None):
        self.git, self.records, self.target = git, records, git.commit(target)
        if not self.target:
            raise ValueError(f'no such commit: {target}')
        self.changes = changes or history.Changes(git, state)
        self.recorded, self.flown = recorded, list(renewals)
        self.builds = builds or history.Builds(git, [r['openbc_build'] for r in records.runs] + recorded.all_labels())

    def against(self, commit, judged, ships=None):
        """(state, changes of its own, changes of the ground) of evidence flown with commit."""
        own, shared = self.changes.on(commit, self.target, judged, ships)
        every = [] if '*' in judged else [c for c in self.changes.on(commit, self.target, areas.IN_EVERY_FLIGHT, ships)[0]
                                           if c not in own]
        ground = shared + [c for c in every if c not in shared]
        return ('old' if own else 'ground' if ground else 'holds'), own, ground

    def row(self, row, judged):
        commit, how = self.builds.resolve(row['openbc_build'])
        if not commit:
            found = {self.builds.resolve(label)[0] for label in self.recorded.labels(row)} - {None}
            if len(found) == 1:
                commit, how = found.pop(), 'from the run.json of its recording'
        if not commit:
            return {'state': 'unknown', 'build': None, 'how': how, 'own': [], 'ground': []}
        ships = self.recorded.ships(row)
        if self.recorded.bot(row):      # the bot's own code then made what was seen
            judged = [*judged, 'bot']
        state, own, ground = self.against(commit, judged, ships)
        return {'ships': sorted(ships or ()), 'state': state, 'build': commit, 'how': how, 'own': own, 'ground': ground}

    def version_changed(self, scene):
        """True when the scene of a run is no longer the current version: the original's runs
        of it are then no reference for a new flight."""
        name = scene.partition(' ')[0]
        return bool(scene) and (name not in scenes.SCENES or scenes.name_of(name, scenes.SCENES[name][-1]) != scene)

    def check(self, check):
        rows = self.records.by_case.get(check['id'], [])
        closure = self.records.closures.get(check['id'])
        result = {'id': check['id'], 'group': check['group'], 'milestone': check['milestone'],
                  'status': check['status'], 'action': check.get('summary') or check['action'],
                  'finding': check.get('finding', ''),
                  'by': 'pairs', 'variants': [], 'why': [], 'renew': []}
        if check['status'] == 'Excluded':
            result.update(state='holds', by='source', why=[])
            return result
        judged = judged_areas(check)
        if check['status'] == 'In progress' and check.get('finding') == 'fixed':
            # by the meaning of 'fixed': a test of our own holds it, and every full check runs it
            result.update(state='holds', by='our test', own=[], ground=[])
            return result
        if check['status'] == 'Proven' and closure:
            way = closure['way']
            result['by'] = way
            if way in ('test', 'audit'):
                # a test renews itself with every full check; an audit has its own rules
                result['state'] = 'holds'
                return result
        support = [r for r in rows if r['status'] == check['status']] \
            or [r for r in rows if r['status'] in CLOSING]
        if not support and check.get('build'):
            support = [{'openbc_build': check['build'], 'variant': '', 'scene': '', 'run_id': ''}]
        if not support:
            commit = self.records.entered(check['id']) if closure else None
            if commit:
                state, own, ground = self.against(commit, judged)
                result.update(state='old' if state == 'old' else 'unknown',
                              why=['the build of its proof is not recorded; changes are counted since the proof was '
                                   'written down, ' + commit[:7]] , own=own, ground=ground)
            else:
                result.update(state='unknown', why=['no run and no build on record'], own=[], ground=[])
            return self.told(result)

        variants = collections.defaultdict(list)
        for row in support:
            variants[row['variant']].append(row)
        own_all, ground_all, states = [], [], []
        for variant, group in variants.items():
            judged_rows = [(r, self.row(r, judged)) for r in group]
            # enough pairs that still hold close the variant again; else its best few
            judged_rows.sort(key=lambda x: (ORDER.index(x[1]['state']), x[0]['run_id']))
            best = judged_rows[:min(PAIRS, len(judged_rows))]
            worst = max((x[1] for x in best), key=lambda v: ORDER.index(v['state']))
            scene = best[0][0]['scene']
            ships = sorted({s for x in best for s in x[1].get('ships', ())})
            state = worst['state']
            states.append(state)
            own_all += [c for c in worst['own'] if c not in own_all]
            ground_all += [c for c in worst['ground'] if c not in ground_all]
            entry = {'variant': variant, 'scene': scene, 'state': state, 'pairs': len(best),
                     'builds': sorted({x[1]['build'][:7] for x in best if x[1]['build']}),
                     'how': worst['how']}
            result['variants'].append(entry)
            if state in ('old', 'unknown'):
                result['renew'].append({'scene': scene, 'variant': variant, 'ships': ships,
                                        'originals too': self.version_changed(scene)})
        result.update(state=max(states, key=ORDER.index), own=own_all, ground=ground_all)
        if result['by'] == 'pairs' and check['status'] == 'Matched':
            # the weakest variant speaks for the check; one line of the table is one pair
            result['pairs'] = min(len({r.get('pair') or r['run_id'] for r in group}) for group in variants.values())
            result['fineness'] = fineness(result['pairs'])
        if any(self.recorded.bot(r) for r in support):     # renewing it has to look at the bot too
            judged = [*judged, 'bot']
        result['judged'] = judged
        result['ships'] = sorted({s for r in support for s in (self.recorded.ships(r) or ())})
        state, flown = renew.renewed(self, result, self.flown)
        if state:
            result.update(state=state, renewed=flown)
            if state == 'holds':
                result['renew'] = []
                if 'pairs' in result:       # what stands is what was flown again, not the old pairs
                    result['pairs'] = min(f['pairs'] for f in flown)
                    result['fineness'] = fineness(result['pairs'])
        return self.told(result)

    def told(self, result):
        """Puts the changes into words: which commits, what they changed."""
        for key in ('own', 'ground'):
            result[key] = brief(result.get(key, []), self.changes.subjects)
        return result

    def all(self):
        """Every check that says something a change can undo."""
        return [self.check(c) for c in self.records.checks
                if c['status'] in ('Matched', 'Different', 'Deviation', 'Proven', 'Excluded')
                or c.get('finding') in ('fixed', 'checked')]


    def on_disk(self, renew):
        """Fills in, for each flight that would be needed, the runs of ours of that scene
        that are recorded already on a build whose verdict would hold on the target: those
        are to be graded, not flown."""
        for entry in renew:
            entry['on disk'], entry['on disk builds'], entry['originals on disk'] = 0, [], 0
            name = entry['scene'].partition(' ')[0]
            if name not in scenes.SCENES:
                continue
            current = scenes.name_of(name, scenes.SCENES[name][-1])
            judged = {a for g in entry['groups'] for a in areas.GROUPS.get(g, ['*'])}
            holding = {}
            for run in self.recorded.runs.values():
                if run['scene'] != current:
                    continue
                if run['server'] != 'ours':
                    entry['originals on disk'] += 1
                    continue
                label = run['openbc_build']
                bot = run.get('other') == 'bot'
                key = (label, tuple(entry['ships']), bot)
                if key not in holding:
                    commit, _ = self.builds.resolve(label)
                    holding[key] = commit if commit and self.against(commit, judged | {'bot'} if bot else judged, entry['ships'])[0] != 'old' else None
                label = key
                if holding[label]:
                    entry['on disk'] += 1
                    if holding[label][:7] not in entry['on disk builds']:
                        entry['on disk builds'].append(holding[label][:7])
        return renew


def renewals(verdicts):
    """The flights that would renew the old and unknown verdicts, the most useful first."""
    wanted = {}
    for v in verdicts:
        for r in v['renew']:
            key = (r['scene'], '' if r['scene'] else r['variant'] or v['id'])
            entry = wanted.setdefault(key, {'scene': r['scene'], 'variant': r['variant'], 'checks': [], 'ships': set(),
                                            'originals too': r['originals too'], 'groups': set()})
            entry['ships'].update(r.get('ships', ()))
            if v['id'] not in entry['checks']:
                entry['checks'].append(v['id'])
                entry['groups'].add(v['group'])
    return sorted(wanted.values(), key=lambda e: (-len(e['checks']), e['scene'] or e['variant'] or e['checks'][0]))
