"""How much the original varies by itself, and whether ours differs by more than that.

For every scene with enough recordings, every value the grader reads of a run is one
column over the runs. A value of a run is 'new' when it lies outside what the reference
runs showed, beyond the scene's tolerance (a reference run is held against the others).
How many new values a run of the original has, held against its own kind, is what the
original does by itself; the same count for ours, or for the original under another
condition, is read against that. It describes; verdicts are group_judge.py's."""
import collections
import hashlib
import math
import os
import pickle
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import group_judge                  # noqa: E402
import scenes                       # noqa: E402
import stock_controls as grader     # noqa: E402

LEAST_REFERENCE = 12    # runs of the original a scene is read from
LEAST = 6               # runs of anything held against them
ALPHA = 0.01
NAMES = 'machines.txt'      # in the state folder, never in the repository: one machine a line
UNKNOWN = 'not recorded'


def p_more(k, n, j, m):
    """Fisher's one-sided p: that k of n new in one group against j of m in the other
    comes about when both are alike."""
    new = k + j
    return sum(math.comb(new, i) * math.comb(n + m - new, n - i) for i in range(k, min(n, new) + 1)) \
        / math.comb(n + m, n)


def speed_of(about):
    return float(about.get('speed') or 1)


def machine_names(state):
    try:
        with open(os.path.join(state, NAMES), encoding='utf-8') as f:
            return [line.strip() for line in f if line.strip() and not line.startswith('#')]
    except (OSError, TypeError):
        return []


def machine_of(name, about, names):
    """The machine a run was flown on: as its own record says, else by a known machine's
    name in its path, else not recorded."""
    if about.get('machine'):
        return str(about['machine'])
    found = [m for m in names if re.search(r'(?<![\w])%s(?![\w])' % re.escape(m), name)]
    return max(found, key=len) if found else UNKNOWN


def conditions(name, about, names=()):
    """What may differ between runs without the scene being another."""
    return {'speed': f'{speed_of(about):g}x', 'drawing': 'not drawn' if about.get('no_draw') else 'drawn',
            'other player': 'bot' if about.get('other') == 'bot' else 'game',
            'machine': machine_of(name, about, names)}


class Values:
    """values_of for every run, kept: reading a run does not change."""

    def __init__(self, state=None):
        self.path = os.path.join(state, 'values.pickle') if state else None
        self.kept, self.changed = {}, False
        mark = hashlib.sha1()
        for module in (grader, group_judge, sys.modules[__name__]):
            with open(module.__file__, 'rb') as f:
                mark.update(f.read())
        self.mark = mark.hexdigest()
        if self.path:
            try:
                with open(self.path, 'rb') as f:
                    mark, kept = pickle.load(f)
                if mark == self.mark:
                    self.kept = kept
            except (OSError, ValueError, EOFError, pickle.UnpicklingError):
                pass

    def of(self, folder, mtime, version):
        """(values, run.json) or None for a run that counts neither way."""
        key = (folder, mtime, version)
        if key not in self.kept:
            try:
                steps, about = grader.load(folder)
                found = None
                if steps and about and kept_up(about) and not grader.outside_limit(about):
                    values = group_judge.values_of(steps, about, scenes.find(version), folder)
                    if values['the run is valid'][1] == 'yes':
                        found = values, about
            except (ValueError, KeyError, IndexError, TypeError, OSError):
                found = None
            self.kept[key], self.changed = found, True
        return self.kept[key]

    def keep(self):
        if self.path and self.changed:
            os.makedirs(os.path.dirname(self.path), exist_ok=True)
            with open(self.path + '.new', 'wb') as f:
                pickle.dump((self.mark, self.kept), f)
            os.replace(self.path + '.new', self.path)


def kept_up(about):
    """The grader's rule of pace: a run at speed has to say that it kept up."""
    return about.get('kept up') is not False and (not about.get('speed') or str(about['speed']) == '1'
                                                 or about.get('kept up') is True)


def held(reference, judged, tolerance):
    """(per name of a value: (new among judged, judged that have it, new among reference,
    reference that have it, varies among reference)), new values per judged run, new
    values per reference run."""
    runs = [*reference, *judged]
    mask = ((1 << len(judged)) - 1) << len(reference)
    table = {}
    per_run = [0] * len(runs)
    for name in dict.fromkeys(k for r in runs for k in r):
        kind = next(r[name][0] for r in runs if name in r)
        column = [r[name][1] if name in r else None for r in runs]
        numeric = bool(kind)
        room = group_judge.room(kind, tolerance) if numeric else 0
        out = group_judge.unseen(column, numeric, room, mask)
        for i in out:
            per_run[i] += 1
        n = sum(x is not None for x in column[len(reference):])
        m = sum(x is not None for x in column[:len(reference)])
        if numeric:
            seen = [x for x in column[:len(reference)] if x is not None]
            varies = bool(seen) and max(seen) - min(seen) > room + 1e-9
        else:
            varies = len({x for x in column[:len(reference)] if x is not None}) > 1
        table[name] = (sum(i >= len(reference) for i in out), n, sum(i < len(reference) for i in out), m, varies)
    return table, per_run[len(reference):], per_run[:len(reference)]


def against(reference, judged, tolerance):
    """What holding one group against the reference found, in a few numbers."""
    table, theirs, own = held(reference, judged, tolerance)
    asked = sum(1 for k, n, j, m, _ in table.values() if k)
    bigger = []
    for name, (k, n, j, m, _) in table.items():
        if k and n and m:
            p = p_more(k, n, j, m)
            if p * asked <= ALPHA:      # asked of every value that had something new
                bigger.append((p, name, k, n, j, m))
    bigger.sort()
    k, j = sum(x > 0 for x in theirs), sum(x > 0 for x in own)
    return {'runs': len(judged), 'runs with new': k, 'original runs': len(reference), 'original runs with new': j,
            'more often': bool(judged) and p_more(k, len(judged), j, len(reference)) <= ALPHA,
            'bigger': [{'value': name, 'new': k, 'of': n, 'original new': j, 'original of': m}
                       for _, name, k, n, j, m in bigger[:12]],
            'bigger count': len(bigger), 'values': len(table),
            'original varies in': sum(v[4] for v in table.values())}


def nearest(behind, runs):
    """Of runs of ours [(commit, ...)], those of the builds closest to the target, no more
    builds than it takes to have enough to read."""
    by = collections.defaultdict(list)
    for run in runs:
        by[run[0]].append(run)
    found = []
    for commit in sorted(by, key=behind):
        found += by[commit]
        if len(found) >= LEAST:
            break
    return found


def scene_report(name, version, reference, ours, behind, names=()):
    """reference and ours: [(run name, commit or None, values, run.json)]; behind(commit)
    says how many changes of the game's code the target has that the commit had not."""
    tolerance = scenes.find(version).get('tolerance', {})
    out = {'scene': name, 'version': version, 'original runs': len(reference),
           'sittings': group_judge.sittings([r[3] for r in reference]), 'conditions': []}
    if ours:
        out['ours'] = against([r[2] for r in reference], [r[2] for r in ours], tolerance)
        out['ours']['builds'] = sorted({r[1][:7] for r in ours})
        out['ours']['behind'] = min(behind(r[1]) for r in ours)
    for kind in ('speed', 'drawing', 'other player', 'machine'):
        groups = collections.defaultdict(list)
        for run in reference:
            group = conditions(run[0], run[3], names)[kind]
            if group != UNKNOWN:        # what is not known is no condition to compare
                groups[group].append(run[2])
        if len(groups) < 2:
            continue
        base = max(groups, key=lambda g: len(groups[g]))
        for other, runs in sorted(groups.items()):
            if other != base and len(runs) >= LEAST and len(groups[base]) >= LEAST_REFERENCE:
                found = against(groups[base], runs, tolerance)
                out['conditions'].append(dict(found, kind=kind, base=base, other=other))
    return out


def report(git, builds, recorded, target, state=None, log=lambda text: None):
    """[scene_report] of every scene with enough runs of the original."""
    values, counted, names = Values(state), {}, machine_names(state)

    def behind(commit):
        if commit not in counted:
            counted[commit] = len(git.commits(commit, target))
        return counted[commit]
    wanted = {scenes.name_of(n, scenes.SCENES[n][-1]): n for n in scenes.SCENES}
    by = collections.defaultdict(list)
    for name, run in recorded.runs.items():
        if run['scene'] in wanted:
            by[run['scene']].append((name, run))
    found = []
    for version, runs in sorted(by.items()):
        if sum(r['server'] == 'stock' for _, r in runs) < LEAST_REFERENCE:
            continue
        log(f'{wanted[version]}: {len(runs)} recordings')
        sides = {'stock': [], 'ours': []}
        for name, run in runs:
            path = recorded.path(name)
            got = path and values.of(path, run['mtime'], version)
            if got:
                commit = builds.resolve(run['openbc_build'])[0] if run['server'] == 'ours' else None
                sides[run['server']].append((name, commit, *got))
        reference = sides['stock']
        if not reference:
            continue
        # one pilot and one set of the game's scripts, the ones most were flown with
        key = collections.Counter((r[3].get('pilot'), r[3].get('client_scripts')) for r in reference).most_common(1)[0][0]
        reference = [r for r in reference if (r[3].get('pilot'), r[3].get('client_scripts')) == key]
        ours = [(c, n, v, a) for n, c, v, a in sides['ours']
                if c and (a.get('pilot'), a.get('client_scripts')) == key]
        ours = [(n, c, v, a) for c, n, v, a in nearest(behind, ours)]
        if len(reference) >= LEAST_REFERENCE:
            found.append(scene_report(wanted[version], version, reference, ours if len(ours) >= LEAST else [], behind, names))
    values.keep()
    return found
