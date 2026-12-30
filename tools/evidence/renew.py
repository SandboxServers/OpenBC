"""The standing round after a merge: what to fly, and what came of it.

plan() names, for a target build, the smallest set of scenes that renews what has become
old there, each with the runs of the original on disk that ours are to be held against.
judge() holds the runs that came back against them, pair by pair, and writes each pair to
renewals.tsv, from which the verdicts read what holds again."""
import collections
import csv
import functools
import json
import os
import re
import subprocess
import sys
import time

import group_judge
import history
import scatter
import scenes
import stock_controls

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..')
PAIRS = 3
MOST = 30       # originals named for a job: a command line holds no endless list
TABLE = ['time', 'build', 'scene', 'verdict', 'stock', 'ours', 'note']
# The judges' one rule for a difference across machines is stock_controls.on_same_machine.
ELSEWHERE = stock_controls.ELSEWHERE
SUPERSEDED = 'superseded'       # how the note of a row begins that a later judging replaces
# shared/proven-scenes names the scenes whose undrawn results count in full.
UNPROVEN = 'undrawn, not proven the same as drawn'
# The proof is of undrawn against drawn: undrawn flights of an unproven scene wait for it.
# Drawn ones are the baseline and close a check by themselves; they wait only for this PC,
# until a file shared/drawn-flies says it has been restarted.
WAITS = "waits for the scene's proof"
LATER = 'drawn, after the restart'
LIFT = 'drawn-flies'
MANY = 12       # originals to say where ours lie among them; runs a side for the set judge
# Of what the grader wants alike (stock_controls.ALIKE_RUNS): what a job names for the farm to
# fly with, and what else parts the originals on disk into sets.
ALIKE = ('pilot', 'helper', 'client_scripts', 'speed', 'capture')
ALSO = ('reference_build', 'client_build', 'menus')


# What is grouped, held against whom, by which marks. A run is compared, confirmed, noted and
# set-judged only beside runs that the grader takes for alike with it (marks_of), and in an
# alert scene beside those of its kind of machine (kind_of).
def marks_of(about):
    """A run's marks, as the grader holds them against another's."""
    return tuple(stock_controls.said(about, k) for k in stock_controls.ALIKE_RUNS)


def about_of(folder):
    try:
        with open(os.path.join(folder, 'run.json'), encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def superseded(row):
    return str(row.get('note') or '').startswith(SUPERSEDED)


def proven_scenes(shared):
    """The scenes of shared/proven-scenes; None where there is no such list."""
    try:
        with open(os.path.join(shared, 'proven-scenes'), encoding='utf-8') as f:
            return {line.split()[0] for line in f if line.split() and not line.startswith('#')}
    except OSError:
        return None


def unproven(row, proven):
    """Whether a row's result was seen undrawn on a scene that is not proven: it is
    recorded, but closes no check."""
    if proven is None or row['scene'].partition(' ')[0] in proven:
        return False
    return any((about_of(row[k]) or {}).get('no_draw') is not None for k in ('stock', 'ours') if row.get(k))


def counting(rows, shared):
    """The rows that may close a check."""
    proven = proven_scenes(shared)
    return [r for r in rows if not unproven(r, proven)]


def kind_of(about, version):
    return stock_controls.silent_at_alert_0(about) if alerts(version) else None


def as_planned(marks, job):
    """Whether these marks are the ones the job says to fly with."""
    have = dict(zip(stock_controls.ALIKE_RUNS, marks))
    return all(have.get(k) == v for k, v in (job.get('fly with') or {}).items())


def fitting(job, lab_of, marks, kind):
    """The job's references that may stand beside a run of these marks and this kind. One
    whose record cannot be read is taken to be what the job says."""
    out = []
    for folder in map(lab_of, job['references']):
        about = about_of(folder)
        if about is None:
            if as_planned(marks, job):
                out.append(folder)
        elif marks_of(about) == marks and kind in (None, kind_of(about, job['version'])):
            out.append(folder)
    return out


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


def gradable(folder):
    """Whether the grader will take this run: at speed it has to have kept up and stayed
    inside its scene's limit, as that limit stands today."""
    about = history.recording(folder) if folder else None
    if about and (stock_controls.modded(about) or stock_controls.untrusted(about, folder)):
        return False
    if not about or str(about.get('speed') or 1) == '1':
        return about is not None and not stock_controls.spoiled(about)
    return scatter.kept_up(about) and stock_controls.outside_limit(about) is None


def alerts(current):
    """Whether the scene gives an alert order, where the machine's kind shows."""
    scene = scenes.SCENES.get(current.partition(' ')[0])
    return bool(scene) and any('alert' in step['do'].split() for step in scene[-1]['steps'])


def switches(current):
    """Whether the scene switches shields or cloaks. What the original does then goes by
    where the games' clocks start, and players' games start theirs apart: its references
    are runs with drawn starts, and it is flown with them."""
    scene = scenes.SCENES.get(current.partition(' ')[0])
    return bool(scene) and any({'alert', 'cloak', 'decloak'} & set(step['do'].split())
                               for step in scene[-1]['steps'])


def references(recorded, current, speed, takes=gradable, drawn=True):
    """The runs of the original of this scene at this speed that are alike among
    themselves, the largest such set, and what they share. Those flown without the packet
    capture go first while there are enough of them: the grader holds only like against
    like, so a set flown with it needs ours flown with it too ('capture' in what they share)."""
    groups = collections.defaultdict(list)
    for name, run in sorted(recorded.runs.items(), key=lambda x: -x[1]['mtime']):
        # ours are flown against a client and on no slowed link: only such originals compare
        if run['server'] == 'stock' and run['scene'] == current and (run['speed'] or 1) == speed \
                and run.get('other') in (None, 'client') and run.get('link') in (None, [0, 0]) \
                and (stock_controls.starts_drawn(run) or not switches(current)) and takes(recorded.path(name)):
            # the grader holds drawn game-clock starts apart from fixed ones in every scene
            groups[tuple(str(run.get(k)) for k in ALIKE + ALSO)
                   + (stock_controls.said(run, 'game start ms'),)].append(name)
    if not groups:
        return [], {}
    plain = [g for g in groups.items() if g[0][ALIKE.index('capture')] == 'None' and len(g[1]) >= PAIRS]

    def worth(group):   # enough flown as ours will be, drawn or not, goes before a larger set
        alike = sum(bool(recorded.runs[n].get('no_draw')) != drawn for n in group[1])
        return alike >= PAIRS, len(group[1])
    key, names = max(plain or groups.items(), key=worth)
    # those flown as ours will be, drawn or not, go first, and alone where there are enough:
    # a drawn original that is silent at a join makes an otherwise equal pair inconclusive
    names = sorted(names, key=lambda n: bool(recorded.runs[n].get('no_draw')) == drawn)
    same = [n for n in names if bool(recorded.runs[n].get('no_draw')) != drawn]
    if len(same) >= PAIRS:
        names = same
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
            found, same = references(judge.recorded, current, speed, drawn=drawn)
            # an alert order: on Windows 10 the client told every time with drawn starts
            # (24 of 24), on the others there is next to nothing to say yet. Not where the
            # screen is drawn: no machine on that Windows is judged for such flights
            system = 'Windows-10-' if alerts(current) and not drawn else None
            job = jobs[name] = {'scene': name, 'version': current, 'speed': speed, 'drawn': drawn,
                                'ours': PAIRS, 'originals': max(0, PAIRS - len(found)),
                                'references': found[:MOST], 'fly with': same, 'checks': [], 'ships': set(),
                                'also needs': set(), 'on disk': 0}
            if system:
                job['system'] = system
            # ours is flown as its references started their clocks
            if switches(current) or (found and stock_controls.starts_drawn(judge.recorded.runs[found[0]])):
                job['starts'] = True
        job['on disk'] = max(job['on disk'], entry.get('on disk', 0))
        job['checks'] += [c for c in entry['checks'] if c not in job['checks']]
        job['ships'].update(entry.get('ships', ()))
        for check in entry['checks']:
            job['also needs'].update(tools_of(check, judge.records))
    return [dict(j, ships=sorted(j['ships']), **{'also needs': sorted(j['also needs'])})
            for j in sorted(jobs.values(), key=lambda j: (-len(j['checks']), j['scene']))]


def waiting(jobs, shared):
    """Marks the planned jobs that are not flown now. One asked for by name (extra) is
    flown all the same."""
    proven = proven_scenes(shared)
    drawn_flies = os.path.exists(os.path.join(shared, LIFT))
    for job in jobs:
        if proven is None:
            continue
        if job['drawn']:
            if not drawn_flies:
                job['waits'] = LATER
        elif job['scene'] not in proven:
            job['waits'] = WAITS
    return jobs


def extra(judge, jobs, words, shared):
    """Adds scenes asked for by name to the jobs: NAME[:OURS[:ORIGINALS]]. With ORIGINALS
    that many are flown anew and none on disk is relied on."""
    by = {job['scene']: job for job in jobs}
    for word in words:
        name, ours, fresh = (word.split(':') + ['', ''])[:3]
        if name not in scenes.SCENES:
            raise ValueError(f'no scene {name!r}')
        job = by.get(name)
        if not job:
            job = plan(judge, [{'scene': scenes.name_of(name, scenes.SCENES[name][-1]), 'checks': []}], shared)[0]
            jobs.append(job)
            by[name] = job
        job.pop('waits', None)
        job['ours'] = max(job['ours'], int(ours or 0))
        if fresh:
            job.update(originals=int(fresh), references=[], **{'fly with': {}})
    return jobs


def read_table(path):
    try:
        with open(path, encoding='utf-8', newline='') as f:
            return list(csv.DictReader(f, delimiter='\t'))
    except OSError:
        return []


def standing(rows):
    """The rows that still say something: a machine may be judged untrusted, or a run found
    modded, after its row was written. A recording that is not here is taken as it was."""
    def refused(folder):
        about = about_of(folder)
        return bool(about) and bool(stock_controls.untrusted(about, folder)
                                    or getattr(stock_controls, 'modded', lambda a: None)(about))
    return [r for r in rows if not superseded(r)
            and not any(r.get(k) and refused(r[k]) for k in ('stock', 'ours'))]


def canon(path):
    """One name for one recording, however its folder was written."""
    return os.path.normcase(os.path.realpath(path))


def verdict_of(text):
    return next((w for w in ('NO COMPARISON', 'TO BE CONFIRMED', 'MATCHED', 'DIFFERENT', 'INCONCLUSIVE')
                 if any(line.startswith(w) for line in reversed(text.splitlines()))), 'NO VERDICT')


def compare(stock, ours, scatter, again=()):
    done = subprocess.run([sys.executable, '-B', os.path.join(TOOLS, 'stock_controls.py'), '--compare', stock, ours,
                           *(['--scatter', *scatter] if scatter else []),     # none: an empty list is no option
                           *(['--again', *again] if again else [])],
                          capture_output=True, text=True, errors='replace', check=False,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    with open(os.path.join(ours, 'compared-renewal.txt'), 'w', encoding='utf-8') as f:
        f.write(done.stdout + done.stderr)
    return verdict_of(done.stdout)


def build_of(label):
    """The commit a run's own record names, "" where it names none or two."""
    repo = history.Git(os.path.join(TOOLS, '..'))
    found = {c for c in (repo.commit(w) for w in re.findall(r'\b[0-9a-f]{7,40}\b', label or '')) if c}
    return found.pop() if len(found) == 1 else ''


def values_in(folders, version, originals=()):
    """The grader's readings of each of those runs that counts. originals: what these runs of
    ours are held against, for a returning player's kept score (JOIN-22) is read past, as
    the grader does between two runs."""
    read = scatter.Values()
    theirs = [stock_controls.load(f)[0] for f in originals]
    scene = scenes.find(version)
    out = []
    for folder in folders:
        got = read.of(folder, 0, version)
        if not got:
            continue
        if theirs:
            steps, about = stock_controls.load(folder)
            if stock_controls.past_returns(steps, theirs, scene['setup'].get('limits')):
                out.append(group_judge.values_of(steps, about, scene, folder))
                continue
        out.append(got[0])
    return out


def one_end(theirs, ours, tolerance):
    """The numbers in which every run of ours lies at one end of the originals: at or beyond
    what a quarter of them reach, where that is further from their middle than the scene's
    tolerance. Each run of ours passes there on its own; together they may not."""
    found = []
    for name in dict.fromkeys(k for run in theirs for k in run):
        kind = next(run[name][0] for run in theirs if name in run)
        seen = sorted(run[name][1] for run in theirs if name in run)
        mine = [run[name][1] for run in ours if name in run]
        if not kind or len(seen) < MANY or len(mine) < len(ours):
            continue
        room = group_judge.room(kind, tolerance)
        quarter = len(seen) // 4
        low, middle, high = seen[quarter], seen[len(seen) // 2], seen[-1 - quarter]
        if high - middle > room and min(mine) >= high or middle - low > room and max(mine) <= low:
            found.append(name)
    return found


def place(originals, ours, version, read=values_in):
    """What the table says of where ours lie among many originals; a note, no verdict."""
    if len(originals) < MANY or len(ours) < PAIRS:
        return ''
    theirs, mine = read(originals, version), read(ours, version, originals)
    scene = scenes.find(version)
    if len(theirs) < MANY or len(mine) < PAIRS or not scene:
        return ''
    found = one_end(theirs, mine, scene.get('tolerance', {}))
    if not found:
        return ''
    return (f'all {len(mine)} of ours at one end of {len(theirs)} originals in {len(found)} readings, '
            f'such as {found[0]}').replace('\t', ' ')


def set_of(job, build, round_, others, like, lab_of, takes=gradable):
    """(originals, ours) that the set judge can hold against each other, all alike: of the
    marks and kind of machine most of this round's runs of ours (round_, its folders) really
    had, else of the planned ones. To the round's runs come those of others that are alike,
    ours of builds that like() says are as good as the one renewed."""
    ours, theirs, seen = [], [], set()
    for folder, fresh in [(f, True) for f in round_] + [(f, False) for f in others]:
        about = about_of(folder)
        if about is None or canon(folder) in seen or about.get('scene') != job['version'] \
                or about.get('rc') not in (None, 0):
            continue
        seen.add(canon(folder))
        group = marks_of(about), kind_of(about, job['version'])
        if about.get('server') == 'ours' and like(about.get('openbc_build'), build) and takes(folder):
            ours.append((folder, group, fresh))
        # originals that are not this round's come through the job's references
        elif about.get('server') == 'stock' and fresh and takes(folder):
            theirs.append((folder, group))
    flown = collections.Counter(group for _, group, fresh in ours if fresh).most_common(1)
    group = flown[0][0] if flown else next((g for _, g, _ in ours if as_planned(g[0], job)), None)
    if group is None:
        return [], []
    originals = [f for f, g in theirs if g == group]
    have = {canon(f) for f in originals}
    originals += [f for f in fitting(job, lab_of, *group) if canon(f) not in have and takes(f)]
    return originals[:MOST], [f for f, g, _ in ours if g == group][:MOST]


def judge_set(originals, ours, out):
    """set_judge.py's word on the two sets, all it said kept in the file out."""
    done = subprocess.run([sys.executable, '-B', os.path.join(TOOLS, 'set_judge.py'), *originals,
                           '--against', *ours], capture_output=True, text=True, errors='replace', check=False,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    with open(out, 'w', encoding='utf-8') as f:
        f.write(done.stdout + done.stderr)
    said = done.stdout.strip().splitlines()
    return said[-1] if done.returncode == 0 and said else f'the set judge failed, see {out}'


def said_of(row):
    """What a line of the table says, when apart."""
    return tuple(str(row.get(k) or '') if k not in ('stock', 'ours') else canon(row.get(k) or '.')
                 for k in TABLE if k != 'time')


def judge_runs(job_file, folder, table, lab_of, compared=compare, takes=gradable, built=build_of, placed=place,
               proven=None):
    """Judges the runs of ours in folder against the job file's references. A run of ours
    is one whose run.json says ours and the job's scene. Returns the lines written."""
    with open(job_file, encoding='utf-8') as f:
        plan_ = json.load(f)
    # a run that could not be judged is looked at again: more originals may have been flown since.
    # Its old line stays; only MATCHED and DIFFERENT count.
    had = read_table(table)
    done = {canon(row['ours']) for row in had
            if row['verdict'] in ('MATCHED', 'DIFFERENT') and not superseded(row)}
    runs, flown = collections.defaultdict(list), collections.defaultdict(list)
    ours = collections.defaultdict(list)    # (scene, build) -> every run of ours, judged or not
    labels, marks, machines = {}, {}, {}
    for top, _, files in os.walk(folder):
        if 'run.json' in files:
            with open(os.path.join(top, 'run.json'), encoding='utf-8') as f:
                about = json.load(f)
            path = os.path.realpath(top).replace(os.sep, '/')
            if about.get('rc') not in (None, 0):
                continue    # it did not finish: nothing to judge, nor to confirm another with
            if stock_controls.modded(about):
                print(f"left out: {path}: flown with a mod, {stock_controls.modded(about)}")
                continue
            marks[path] = marks_of(about)
            machines[path] = stock_controls.silent_at_alert_0(about)
            if about.get('server') == 'stock':
                flown[about.get('scene')].append(path)
            else:
                labels[path] = about.get('openbc_build')
                ours[about.get('scene'), labels[path]].append(path)
                if canon(path) not in done:
                    runs[about.get('scene')].append(path)
    def sort_of(path, version):
        """What runs of ours compared with the same originals share: build, marks and, in an
        alert scene, the kind of machine."""
        return labels[path], marks[path], machines[path] if alerts(version) else None
    lines = []
    takes = functools.lru_cache(maxsize=None)(takes)
    for job in plan_['jobs']:
        among, at = {}, {}      # one kind of run of ours -> its originals, the lines of its runs
        for i, path in enumerate(sorted(runs.get(job['version'], []))):
            # the originals of this round that are alike with it, and the job's references
            # that are: where a helper or pilot is not to be had the farm flies others than
            # planned, and an earlier round in the same folder may have flown yet others
            kind = machines[path] if alerts(job['version']) else None
            like = [s for s in sorted(flown.get(job['version'], []))
                    if marks[s] == marks[path] and kind in (None, machines[s])]
            older = fitting(job, lab_of, marks[path], kind)
            kin = [s for s in like if takes(s)]         # outside its limit it judges nothing
            kin += [o for o in older if o not in kin and takes(o)]
            none = 'REFERENCE INVALID' if flown.get(job['version']) or job['references'] else 'NO COMPARISON'
            first = kin[i % len(kin)] if kin else None
            # the grader confirms a difference only with another run of ours alike with this one
            again = sorted(p for p in ours[job['version'], labels[path]]
                           if sort_of(p, job['version']) == sort_of(path, job['version']) and takes(p))
            # all of them: a figure the original has two values of (the mates score) can show
            # only one of them in three runs, and ours with the other then reads as different
            verdict = compared(first, path, [s for s in kin if s != first],
                               [p for p in again if p != path]) if first else none
            mine = about_of(path) or {}
            # our server stopping needs no original to be a difference (stock_controls.broke)
            if verdict == 'DIFFERENT' and not mine.get('server stopped'):
                def beside(here, _):
                    if not here:
                        return None
                    one = here[i % len(here)]
                    return one, compared(one, path, [s for s in here if s != one],
                                         [p for p in again if p != path])
                settled = stock_controls.on_same_machine([(s, about_of(s) or {}) for s in kin], [(path, mine)], beside)
                if settled:
                    machine, judged = settled[0]
                    first, verdict = judged if judged else (first, ELSEWHERE)
                    if not judged:      # the run's own file must not go on saying DIFFERENT
                        with open(os.path.join(path, 'compared-renewal.txt'), 'a', encoding='utf-8') as f:
                            f.write(f'{ELSEWHERE}: {machine}\n')
            lines.append({'time': int(time.time()), 'build': built(labels[path]), 'scene': job['version'],
                          'verdict': verdict, 'stock': first or '', 'ours': path, 'note': ''})
            group = sort_of(path, job['version'])
            among.setdefault(group, kin)
            at.setdefault(group, []).append(lines[-1])
        for group, some in at.items():
            mine = [p for p in ours[job['version'], group[0]]
                    if sort_of(p, job['version']) == group and takes(p)]
            note = placed(among[group], mine, job['version'])
            for line in some:
                line['note'] = note
    for line in lines:
        if unproven(line, proven):
            line['note'] = f"{UNPROVEN}; {line['note']}".rstrip('; ')
    if lines:
        new = not os.path.exists(table)
        if not new:     # a table from before the notes: its heading gets the new column
            with open(table, encoding='utf-8', newline='') as f:
                head, rest = f.readline(), f.read()
            if head.rstrip('\r\n').split('\t') == TABLE[:-1]:
                with open(table, 'w', encoding='utf-8', newline='') as f:
                    f.write('\t'.join(TABLE) + '\n' + rest)
        with open(table, 'a', encoding='utf-8', newline='') as f:
            out = csv.DictWriter(f, TABLE, delimiter='\t', lineterminator='\n')
            if new:
                out.writeheader()
            # a run nothing new can be said of gets no second line saying the same
            said = {said_of(row) for row in had if not superseded(row)}
            out.writerows(line for line in lines if said_of(line) not in said)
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
        good, counted = [], set()
        for row in rows:
            if row['scene'] != current or row['verdict'] not in ('MATCHED', 'DIFFERENT'):
                continue
            flight = canon(row['ours']) if row.get('ours') else None
            if flight and flight in counted:
                continue        # one flight judged twice is one pair
            commit = judge.git.commit(row['build'])
            if commit and judge.against(commit, result['judged'], result['ships'])[0] != 'old':
                good.append(row)
                counted.add(flight)
        if len(good) < PAIRS:
            return None, []
        said.update(row['verdict'] for row in good)
        flown.append({'scene': current, 'pairs': len(good), 'builds': sorted({r['build'][:7] for r in good})})
    if result['status'] == 'Matched':
        return ('holds' if said == {'MATCHED'} else 'differs'), flown
    return ('holds' if said == {'DIFFERENT'} else None), flown
