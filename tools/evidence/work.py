"""Useful work, per machine, and what each machine is trusted for. From the farm's queue
and trust files, and the recordings it brought home. Reads only."""
import collections
import glob
import json
import os
import sys
import time

import recordings

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'farm'))
import wire                 # noqa: E402

# A change here can change what a machine was found to play alike.
PLAYS = ('tools/stock_pilot', 'tools/steady_clock', 'tools/game_clock.py', 'tools/stock_controls.py')


def load(path, or_else):
    try:
        with open(path, encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return or_else


def compared(folder):
    """MATCHED, DIFFERENT, ... of the comparison of a run of ours against several runs of the
    original, else None. One pair alone settles nothing and is not counted."""
    for name in ('compared-all.txt', 'compared-renewal.txt'):
        try:
            with open(os.path.join(folder, name), encoding='utf-8', errors='replace') as f:
                lines = f.read().splitlines()
        except OSError:
            continue
        return next((w for line in reversed(lines)
                     for w in ('NO COMPARISON', 'TO BE CONFIRMED', 'MATCHED', 'DIFFERENT', 'INCONCLUSIVE',
                               'NEEDS AN ORIGINAL FROM THE SAME MACHINE')
                     if line.startswith(w)), None)
    return None


def cited(records_runs, renewals):
    """The recording names the record and the renewals rest on."""
    named = [n for r in records_runs for n in recordings.names_in(r.get('evidence', ''))]
    named += [(r.get('ours') or '').replace('\\', '/').rstrip('/') for r in renewals]
    return {n.rsplit('/', 1)[-1] for n in named if n}


def per_machine(queue, names, since):
    """[{machine, ...}] of the jobs that ended after since."""
    found = collections.defaultdict(lambda: collections.Counter())
    hours = collections.defaultdict(set)
    for job in queue.values():
        ended = job.get('ended')
        if not ended or ended < since:
            continue
        machine = job.get('worker') or job.get('pin') or 'not known'
        n, folders = found[machine], job.get('folders') or []
        hours[machine].add(int(ended // 3600))
        n['flights'] += 1
        if job.get('state') != 'done' or job.get('rc') != 0:
            n['failed'] += 1
            continue
        if len(folders) > 1:
            n['needed another try'] += 1
        folder = folders[-1].replace('\\', '/') if folders else ''
        verdict = compared(folder)
        if verdict in ('MATCHED', 'DIFFERENT'):
            n['pairs settled'] += 1
            n['pairs different'] += verdict == 'DIFFERENT'
        elif verdict:
            n['pairs not settled'] += 1
        n['in the records'] += os.path.basename(folder) in names
    keys = ('flights', 'failed', 'needed another try', 'pairs settled', 'pairs different', 'pairs not settled',
            'in the records')
    return [{'machine': m, 'hours': len(hours[m]), **{k: found[m][k] for k in keys}}
            for m in sorted(found, key=lambda m: -found[m]['flights'])]


def passports(git, ref, farm, queue):
    """[{machine, kind, when, at once, by, changes since, first tries since, failed since}]."""
    out = []
    for path in sorted(glob.glob(os.path.join(farm, 'trust', '*.json'))):
        machine, kind = os.path.basename(path)[:-5].rsplit('.', 1)
        said = load(path, None)
        if not said:
            continue
        since = said.get('when') or 0
        changes = git.run('log', '--no-merges', '--format=%h %s', f'--since={int(since)}', ref, '--', *PLAYS)
        tries = failed = 0
        for job in queue.values():
            flown = job.get('job', {})
            same = ('drawn' if flown.get('draw') else str(flown.get('speed'))) == kind
            if job.get('worker') == machine and same and (job.get('ended') or 0) > since:
                tries += 1
                failed += job.get('rc') != 0 or len(job.get('folders') or []) > 1
        out.append({'machine': machine, 'kind': kind, 'good': bool(said.get('good')), 'when': since,
                    'at once': said.get('at once'), 'by': said.get('by', 'the farm itself'),
                    'changes since': changes.decode('utf-8', 'replace').splitlines(),
                    'flights since': tries, 'first tries failed since': failed})
    return out


def orphans(runs):
    """Runs of ours no run of the original can stand beside, and what differs from the
    nearest: {'runs': n, 'orphans': n, 'why': {what: n}, 'scenes': {scene: n}}. What has
    to be alike is what the grader asks (stock_controls.ALIKE_RUNS), as far as the index
    of recordings keeps it."""
    keys = ('pilot', 'helper', 'client_scripts', 'speed', 'link', 'other')
    of = lambda run: tuple(str(run.get(k) or '') for k in keys)
    originals = collections.defaultdict(set)
    for run in runs:
        if run['server'] == 'stock':
            originals[run['scene']].add(of(run))
    total, why, by_scene = 0, collections.Counter(), collections.Counter()
    for run in runs:
        if run['server'] != 'ours' or not run['scene']:
            continue
        total += 1
        mine, have = of(run), originals.get(run['scene'])
        if have and mine in have:
            continue
        by_scene[run['scene'].split(' ')[0]] += 1
        if not have:
            why['no run of the original of this scene'] += 1
            continue
        nearest = min(have, key=lambda other: sum(a != b for a, b in zip(mine, other)))
        why[' and '.join(k.replace('_', ' ') for k, a, b in zip(keys, mine, nearest) if a != b)] += 1
    return {'runs': total, 'orphans': sum(by_scene.values()), 'why': dict(why.most_common(8)),
            'scenes': dict(by_scene.most_common(8))}


def report(git, ref, farm, records_runs, renewals, now=None):
    now = now or time.time()
    queue = wire.read_queue(farm)
    names = cited(records_runs, renewals)
    jobs = [j for j in queue.values() if isinstance(j, dict) and 'job' in j]
    queue = {j['job']['id']: j for j in jobs}
    first = min((j.get('submitted') or now for j in jobs), default=now)
    return {'day': per_machine(queue, names, now - 24 * 3600), 'since': first,
            'all': per_machine(queue, names, 0), 'passports': passports(git, ref, farm, queue)}
