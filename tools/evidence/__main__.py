"""Which evidence holds for which build.

    python tools/evidence holds [--target REF] [--records REF] [--json FILE] [CHECK...]
    python tools/evidence renew --target REF --json JOBS       what to fly after a merge
    python tools/evidence judge --json JOBS FOLDER             judge the runs that came back
    python tools/evidence scatter [--json FILE]                how much the original varies by itself
    python tools/evidence tried [--json FILE]                  what was tried, useful work, machines' trust
"""
import argparse
import collections
import contextlib
import json
import os
import sys
import time

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')]

import atlas        # noqa: E402
import history      # noqa: E402
import limits       # noqa: E402
import recordings   # noqa: E402
import renew as rounds      # noqa: E402
import scatter      # noqa: E402
import verdicts     # noqa: E402
import work         # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')


def short(check):
    """A result as the page needs it: the lists of changes cut, their lengths kept."""
    out = dict(check)
    for key in ('own', 'ground'):
        out[key] = [dict(c, changes=c['changes'][:4], count=len(c['changes'])) for c in check.get(key, [])]
    if out['own']:
        out['ground'] = []
    return out


def on_disk(entry):
    return f"; {entry['on disk']} runs of ours on disk would hold" if entry['on disk'] else ''


def like_builds(judge, areas_, ships):
    """like(label, build): whether a run of ours so labelled is as good as one of build. The
    build itself always is; another only where the job's checks say which code they judge
    (a scene added by hand has none)."""
    def like(label, build):
        commit = judge.builds.resolve(label)[0]
        if commit and commit == judge.git.commit(build):
            return True
        return bool(commit and areas_) and judge.against(commit, areas_, ships)[0] != 'old'
    return like


def sets(git, records, recorded, job_file, lines, rows, lab_of, folder):
    """Where MANY runs of ours of builds as good as the one just renewed are on file, the
    set judge is asked too, about how often each thing comes (group_judge.py's runs hold
    each of ours alone)."""
    with open(job_file, encoding='utf-8') as f:
        jobs = json.load(f)['jobs']
    for job in jobs:
        built = [x['build'] for x in lines if x['scene'] == job['version'] and x['build']]
        if not built:
            continue
        judge = verdicts.Judge(git, records, built[-1], recorded)
        areas_ = sorted({a for c in records.checks if c['id'] in job.get('checks', ()) for a in verdicts.judged_areas(c)})

        like = like_builds(judge, areas_, job.get('ships'))
        fresh = [top for top, _, files in os.walk(folder) if 'run.json' in files]
        older = [recorded.path(n) for n, r in recorded.runs.items()
                 if r['server'] == 'ours' and r['scene'] == job['version']]
        older += [r['ours'] for r in rows if r['scene'] == job['version'] and r.get('ours')]
        # a round that asked for a set of its own is judged by its own runs alone: older ones
        # are not pooled with it, or they would be tested a second time
        alone = job.get('ours', 0) >= rounds.MANY
        originals, ours = rounds.set_of(job, built[-1], fresh, [] if alone else [f for f in older if f], like, lab_of)
        if alone and len(ours) < rounds.MANY:
            yield (f"set {job['version']}: not asked, {len(ours)} runs of this round count "
                   f"and {rounds.MANY} are needed")
        if len(originals) >= rounds.PAIRS and len(ours) >= rounds.MANY:
            name = job['version'].partition(' ')[0]
            yield f"set {job['version']}: {rounds.judge_set(originals, ours, os.path.join(folder, f'set-{name}.txt'))}"


def main(argv=None):
    a = arguments(argv)
    if not limits.cap(a.max_gb):
        print('no memory limit on this system', file=sys.stderr)
    # these read every record and recording: two at once would take twice the memory
    with limits.alone() if a.what in ('holds', 'scatter', 'tried') else contextlib.nullcontext():
        run(a)


def arguments(argv):
    p = argparse.ArgumentParser(prog='evidence', description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('what', choices=['holds', 'renew', 'judge', 'scatter', 'tried'])
    p.add_argument('checks', nargs='*', help='holds: only these; judge: the folder of the runs that came back')
    p.add_argument('--target', default='origin/main')
    p.add_argument('--records', help='the commit whose records are read; else the files here')
    p.add_argument('--repo', default=ROOT)
    p.add_argument('--lab', action='append',
                   help='a folder that holds recordings (fights-*), more than once for more; by default\n'
                        'build-win of OBC-wt-lab beside this tree and B:/openbc')
    p.add_argument('--state', default=os.path.join(os.path.expanduser('~'), '.openbc', 'evidence'))
    p.add_argument('--add', action='append', default=[], metavar='SCENE[:OURS[:ORIGINALS]]',
                   help='renew: fly this scene too')
    p.add_argument('--farm', default='B:/openbc/farm/scheduler', help="the scheduler's folder")
    p.add_argument('--json', help='holds: the report; renew: the job file; judge: the job file to judge')
    p.add_argument('--shared', default=os.path.join(ROOT, '..', 'OBC-wt-lab', 'build-win', 'shared'),
                   help="the sessions' shared folder: scene lists and renewals.tsv")
    p.add_argument('--also', action='append', default=[], help='more targets for --json, as name=REF')
    p.add_argument('--max-gb', type=float, default=2.0,
                   help='the memory the system lets this run take; past it the run ends with MemoryError')
    return p.parse_intermixed_args(argv)        # check names may follow the options


def run(a):
    git = history.Git(a.repo)
    labs = a.lab or [os.path.join(ROOT, '..', 'OBC-wt-lab', 'build-win'), 'B:/openbc']
    table = os.path.join(a.shared, 'renewals.tsv')
    records, recorded = verdicts.Records(git, a.records), recordings.Recordings(labs, a.state)
    if a.what == 'judge':
        def lab_of(name):
            return next((os.path.join(x, name) for x in labs if os.path.isdir(os.path.join(x, name))), name)
        lines = rounds.judge_runs(a.json, a.checks[0], table, lab_of,
                                  proven=rounds.proven_scenes(a.shared))
        for line in lines:
            print(line['verdict'], line['scene'], line['ours'], line['note'])
        for word in sets(git, records, recorded, a.json, lines, rounds.read_table(table), lab_of, a.checks[0]):
            print(word)
        return
    if a.what == 'tried':
        ref = git.commit(a.target)
        out = {'made': time.time(), 'atlas': atlas.atlas(git, ref, recorded),
               'work': work.report(git, ref, a.farm, records.runs, rounds.read_table(table)),
               'orphans': work.orphans(recorded.runs.values())}
        print('runs of ours with no original to hold them against:', out['orphans'])
        if a.json:
            with open(a.json + '.new', 'w', encoding='utf-8') as f:
                json.dump(out, f)
            os.replace(a.json + '.new', a.json)
        for d in out['atlas']['dimensions']:
            never = [r['value'] for r in d['rows'] if not r['stock'] and not r['ours']]
            alone = [f"{r['value']} ({'original' if r['stock'] else 'ours'} only)" for r in d['rows']
                     if bool(r['stock']) != bool(r['ours'])]
            print(f"{d['dimension']}: {d['both']} on both, {d['one']} on one, {d['never']} never. "
                  f"Never: {', '.join(never)[:300]}. One: {', '.join(alone)[:300]}")
        for item in out['atlas']['blind']:
            print('not seen:', item['what'])
        for m in out['work']['day']:
            print(m)
        for p_ in out['work']['passports']:
            print(p_['machine'], p_['kind'], 'good' if p_['good'] else 'NOT', p_['at once'], len(p_['changes since']),
                  'changes since;', p_['first tries failed since'], 'of', p_['flights since'], 'failed first')
        return
    if a.what == 'scatter':
        builds = history.Builds(git, [r['openbc_build'] for r in records.runs] + recorded.all_labels())
        found = scatter.report(git, builds, recorded, git.commit(a.target), a.state,
                               log=lambda text: print(text, flush=True))
        if a.json:
            with open(a.json + '.new', 'w', encoding='utf-8') as f:
                json.dump({'made': time.time(), 'target': git.commit(a.target), 'scenes': found}, f)
            os.replace(a.json + '.new', a.json)
        for s_ in found:
            ours = s_.get('ours')
            said = (f"ours {ours['runs with new']}/{ours['runs']} runs with something new against the original's "
                    f"{ours['original runs with new']}/{ours['original runs']}{', MORE OFTEN' if ours['more often'] else ''}"
                    f", {ours['behind']} changes behind") if ours else 'too few runs of ours'
            print(f"{s_['scene']:14}{s_['original runs']:4} originals: {said}")
            for c in s_['conditions']:
                if c['more often']:
                    print(f"    {c['kind']}: {c['other']} shows new things more often than {c['base']}: "
                          f"{c['runs with new']}/{c['runs']} against {c['original runs with new']}/{c['original runs']}")
        return
    checks = a.checks if a.what == 'holds' else []
    targets = [('', a.target)] + [tuple(x.split('=', 1)) for x in a.also]
    reports = []
    changes = history.Changes(git, a.state)     # one for all targets, read once
    for name, ref in targets:
        judge = verdicts.Judge(git, records, ref, recorded, state=a.state, changes=changes, renewals=rounds.counting(rounds.standing(rounds.read_table(table)), a.shared))
        found = [v for v in judge.all() if not checks or v['id'] in checks]
        renew = judge.on_disk(verdicts.renewals(found))
        judge.changes.keep()
        if a.what == 'renew':
            jobs = rounds.extra(judge, rounds.waiting(rounds.plan(judge, renew, a.shared), a.shared),
                                    a.add, a.shared)
            with open(a.json, 'w', encoding='utf-8') as f:
                json.dump({'target': judge.target, 'made': time.time(), 'jobs': jobs}, f, indent=1)
            for job in jobs:
                print(f"{job['scene']:12}{job['ours']} of ours, {job['originals']} of the original, speed "
                      f"{job['speed']}{', drawn' if job['drawn'] else ''}: {', '.join(job['checks'])}"
                      f"{'; also needs ' + ', '.join(job['also needs']) if job['also needs'] else ''}"
                      f"{'; ' + job['waits'] if job.get('waits') else ''}")
            return
        reports.append({'name': name or ref, 'ref': ref, 'target': judge.target, 'checks': found,
                        'jobs': rounds.waiting(rounds.plan(judge, renew, a.shared), a.shared),
                        'renew': [dict(e, groups=sorted(e['groups']), ships=sorted(e['ships'])) for e in renew]})
    if a.json:
        with open(a.json + '.new', 'w', encoding='utf-8') as f:
            json.dump({'made': time.time(), 'records': a.records or 'the files of this checkout',
                       'targets': [dict(r, checks=[short(v) for v in r['checks']]) for r in reports]}, f)
        os.replace(a.json + '.new', a.json)
    judge_target, found, renew = reports[0]['target'], reports[0]['checks'], reports[0]['renew']
    print(f'on {a.target} ({judge_target[:7]}):', dict(collections.Counter(v['state'] for v in found)))
    for v in found:
        if a.checks:
            print(json.dumps(v, indent=1))
        elif v['state'] != 'holds':
            what = v['own'] or v['ground']
            said = '; '.join(f"{c['commit']} {'(missing) ' if c['missing'] else ''}{','.join(c['changes'][:3])}" for c in what[:3])
            print(f"  {v['state']:8}{v['id']:26}{v['status']:12}{said or ' '.join(v['why'])}"[:220])
    fine = [v for v in found if v.get('fineness')]
    for pairs in sorted({v['pairs'] for v in fine}):
        which = [v['id'] for v in fine if v['pairs'] == pairs]
        print(f'matched on {pairs} pairs, a difference in under {verdicts.fineness(pairs):.0%} of games may well '
              f"have been missed: {', '.join(which)}")
    print(f'{len(renew)} flights or tools would renew them:')
    for e in renew[:25]:
        print(f"  {e['scene'] or e['variant'] or 'its own procedure'}: {len(e['checks'])} checks ({', '.join(e['checks'][:6])})"
              f"{' — originals too' if e['originals too'] and e['scene'] else ''}"
              f"{on_disk(e)}")


if __name__ == '__main__':
    main()
