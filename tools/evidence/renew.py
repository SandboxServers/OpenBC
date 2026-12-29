"""The standing round after a merge: what to fly, and what came of it.

plan() names, for a target build, the smallest set of scenes that renews what has become
old there, each with the runs of the original on disk that ours are to be held against.
judge() holds the runs that came back against them, pair by pair, and writes each pair to
renewals.tsv, from which the verdicts read what holds again."""
import collections
import csv
import json
import os
import re
import subprocess
import sys
import time

import scenes

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..')
PAIRS = 3
TABLE = ['time', 'build', 'scene', 'verdict', 'stock', 'ours']
ALIKE = ('pilot', 'helper', 'client_scripts', 'speed')


def listed(path):
    try:
        with open(path, encoding='utf-8') as f:
            return [line.split() for line in f if line.split() and not line.startswith('#')]
    except OSError:
        return []


def how_to_fly(name, shared):
    """(speed, drawn) the fleet's lists allow a scene, see RULES.md."""
    with open(os.path.join(TOOLS, '..', 'docs', 'validation', 'speed-limits.json'), encoding='utf-8') as f:
        limits = json.load(f)
    speed = 1
    for words in listed(os.path.join(shared, 'speed-scenes')):
        if len(words) == 2 and words[0] == name and name in limits:
            speed = min(int(words[1]), limits[name]['speed'])
    drawn = [name] not in listed(os.path.join(shared, 'undrawn-scenes'))
    return speed, drawn


def references(recorded, current, speed):
    """The runs of the original of this scene at this speed that are alike among
    themselves, the largest such set, and what they share."""
    groups = collections.defaultdict(list)
    for name, run in sorted(recorded.runs.items(), key=lambda x: -x[1]['mtime']):
        if run['server'] == 'stock' and run['scene'] == current and (run['speed'] or 1) == speed \
                and run['within limit'] is not False:
            groups[tuple(str(run[k]) for k in ALIKE)].append(name)
    if not groups:
        return [], {}
    key, names = max(groups.items(), key=lambda g: len(g[1]))
    return names, dict(zip(ALIKE, key))


def tools_of(check, records):
    """The other tools a check's lines name: what they measured, the grader does not renew."""
    said = ' '.join(r.get('evidence', '') + ' ' + r.get('actual', '') for r in records.by_case.get(check, []))
    return sorted(set(re.findall(r'tools/(\w+\.py)', said)) - {'stock_controls.py', 'validation.py'})


def plan(judge, renew, shared):
    """[job] for the entries of verdicts.renewals() that a scene renews."""
    jobs = {}
    for entry in renew:
        name = entry['scene'].partition(' ')[0]
        if name not in scenes.SCENES:
            continue
        job = jobs.get(name)
        if not job:
            current = scenes.name_of(name, scenes.SCENES[name][-1])
            speed, drawn = how_to_fly(name, shared)
            found, same = references(judge.recorded, current, speed)
            job = jobs[name] = {'scene': name, 'version': current, 'speed': speed, 'drawn': drawn,
                                'ours': PAIRS, 'originals': max(0, PAIRS - len(found)),
                                'references': found[:PAIRS], 'fly with': same, 'checks': [], 'ships': set(),
                                'also needs': set(), 'on disk': 0}
        job['on disk'] = max(job['on disk'], entry.get('on disk', 0))
        job['checks'] += [c for c in entry['checks'] if c not in job['checks']]
        job['ships'].update(entry.get('ships', ()))
        for check in entry['checks']:
            job['also needs'].update(tools_of(check, judge.records))
    return [dict(j, ships=sorted(j['ships']), **{'also needs': sorted(j['also needs'])})
            for j in sorted(jobs.values(), key=lambda j: (-len(j['checks']), j['scene']))]


def read_table(path):
    try:
        with open(path, encoding='utf-8', newline='') as f:
            return list(csv.DictReader(f, delimiter='\t'))
    except OSError:
        return []


def verdict_of(text):
    return next((w for w in ('NO COMPARISON', 'MATCHED', 'DIFFERENT', 'INCONCLUSIVE')
                 if any(line.startswith(w) for line in reversed(text.splitlines()))), 'NO VERDICT')


def compare(stock, ours, scatter):
    done = subprocess.run([sys.executable, '-B', os.path.join(TOOLS, 'stock_controls.py'), '--compare', stock, ours,
                           '--scatter', *scatter], capture_output=True, text=True, errors='replace', check=False,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    with open(os.path.join(ours, 'compared-renewal.txt'), 'w', encoding='utf-8') as f:
        f.write(done.stdout + done.stderr)
    return verdict_of(done.stdout)


def judge_runs(job_file, folder, table, lab_of, compared=compare):
    """Judges the runs of ours in folder against the job file's references. A run of ours
    is one whose run.json says ours and the job's scene. Returns the lines written."""
    with open(job_file, encoding='utf-8') as f:
        plan_ = json.load(f)
    done = {row['ours'] for row in read_table(table)}
    runs = collections.defaultdict(list)
    for top, _, files in os.walk(folder):
        if 'run.json' in files and top.replace(os.sep, '/') not in done:
            with open(os.path.join(top, 'run.json'), encoding='utf-8') as f:
                about = json.load(f)
            if about.get('server') == 'ours':
                runs[about.get('scene')].append((top.replace(os.sep, '/'), about))
    lines = []
    for job in plan_['jobs']:
        stock = [lab_of(name) for name in job['references']]
        if len(stock) < PAIRS:          # flown with this round
            stock += [top.replace(os.sep, '/') for top, _, files in os.walk(folder)
                      if 'run.json' in files and top.endswith('-client') and '-stock-' in top
                      and os.path.basename(top).split('-')[-3] == job['scene']]
        for i, (path, about) in enumerate(sorted(runs.get(job['version'], []))):
            first = stock[i % len(stock)] if stock else None
            verdict = compared(first, path, [s for s in stock if s != first]) if first else 'NO COMPARISON'
            lines.append({'time': int(time.time()), 'build': plan_['target'], 'scene': job['version'],
                          'verdict': verdict, 'stock': first or '', 'ours': path})
    if lines:
        new = not os.path.exists(table)
        with open(table, 'a', encoding='utf-8', newline='') as f:
            out = csv.DictWriter(f, TABLE, delimiter='\t', lineterminator='\n')
            if new:
                out.writeheader()
            out.writerows(lines)
    return lines


def renewed(judge, result, rows):
    """Whether the flights in rows (renewals.tsv) say an old result holds again, or no
    longer does: ('holds' | 'differs' | None, what was flown). Only a check whose every
    variant is a scene can be renewed by flying scenes."""
    if result['state'] != 'old' or result['status'] not in ('Matched', 'Different') or not result['variants']:
        return None, []
    said, flown = set(), []
    for variant in result['variants']:
        name = variant['scene'].partition(' ')[0]
        if name not in scenes.SCENES:
            return None, []
        current = scenes.name_of(name, scenes.SCENES[name][-1])
        good = []
        for row in rows:
            if row['scene'] != current or row['verdict'] not in ('MATCHED', 'DIFFERENT'):
                continue
            commit = judge.git.commit(row['build'])
            if commit and judge.against(commit, result['judged'], result['ships'])[0] != 'old':
                good.append(row)
        if len(good) < PAIRS:
            return None, []
        said.update(row['verdict'] for row in good)
        flown.append({'scene': current, 'pairs': len(good), 'builds': sorted({r['build'][:7] for r in good})})
    if result['status'] == 'Matched':
        return ('holds' if said == {'MATCHED'} else 'differs'), flown
    return ('holds' if said == {'DIFFERENT'} else None), flown
