#!/usr/bin/env python3
"""A page for every check, one for every category and one over all of them.

    python tools/validation.py report                        writes them, with STATUS.md
    python tools/validation.py standing                      asks what still holds, then writes them
    python tools/validation_pages.py release NAME            once for a release

The pages in docs/validation/pages are made from checks.csv, runs.csv, closures.csv,
releases.csv and standing.csv; nothing on them is written by hand. standing.csv is what
`tools/evidence holds` said about each closed check when `standing` was last run: by whoever
joins a pull request, and at a release. A check is

    Final      closed, and this same claim was confirmed on the last release (releases.csv)
    Prefinal   closed, and it still holds: ready for the next release
    To renew   closed, but code it rests on has changed since it was shown
    otherwise  not final: the proof so far is shown and marked so

`release` asks `holds` again about the commit that is released and writes the Prefinal
checks into releases.csv, which makes them Final. It refuses when a check that was final on
the last release is not confirmed any more, unless each such check is named with --drop.
"""
import argparse
import collections
import csv
import datetime
import glob
import hashlib
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import validation_screen

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RECORDS = os.path.join(ROOT, 'docs', 'validation')
RELEASES = os.path.join(RECORDS, 'releases.csv')
COLUMNS = ['release', 'date', 'commit', 'check', 'status', 'claim', 'standing', 'recorded_proof']
STANDING = ['check', 'state', 'commit', 'changes', 'date']
PAGES = 'pages'
CLOSED = ('Matched', 'Proven', 'Excluded', 'Deviation')
ORDER = ['Final', 'Prefinal', 'To renew', 'Different', 'Inconclusive', 'In progress', 'Open']
MEANING = {
    'Final': 'Confirmed on the release named on its page.',
    'Prefinal': 'Closed, and still holds. Ready for the next release.',
    'To renew': 'Closed, but code it rests on has changed. It has to be shown again before a release.',
    'Different': 'openbc-server differs here, or a later flight disagreed with the result.',
    'Inconclusive': 'Tried, and the evidence does not settle it.',
    'In progress': 'Part of it is shown. Not final.',
    'Open': 'Not looked at yet.',
}
HOW = {'Matched': 'matches the original in paired games', 'Proven': 'is shown another way',
       'Excluded': 'is out of reach in dedicated multiplayer', 'Deviation': 'differs on purpose'}
WAYS = {'packets': 'Measured: the messages of both servers compared', 'test': 'By test',
        'hand': 'By hand', 'statistics': 'Measured: counted over many runs', 'audit': 'By audit of sources or records'}


def table(name):
    path = os.path.join(RECORDS, name)
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))


def as_csv(columns, rows):
    text = io.StringIO()
    w = csv.DictWriter(text, columns, lineterminator='\n')
    w.writeheader()
    w.writerows(rows)
    return text.getvalue()


def save(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


def standing(target='HEAD'):
    """The rows of standing.csv: what `tools/evidence holds` says of the closed checks."""
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, 'holds.json')
        subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'tools', 'evidence'), 'holds',
                        '--target', target, '--json', out], check=True, stdout=subprocess.DEVNULL, cwd=ROOT)
        with open(out, encoding='utf-8') as f:
            found = json.load(f)['targets'][0]
    date = subprocess.run(['git', 'show', '-s', '--format=%cs', found['target']], check=True, cwd=ROOT,
                          capture_output=True, text=True).stdout.strip()
    return [standing_row(c, found['target'][:12], date) for c in sorted(found['checks'], key=lambda c: c['id'])]


def standing_row(check, commit, date):
    """One check of `holds` as a row of standing.csv. A renewal flown with a newer version
    of a scene is another experiment than the recorded runs: the pages would cite runs that
    are not what holds, so the check stays to renew until the new ones are in runs.csv."""
    state = check['state']
    changes = [f"{x['commit'][:8]} {x['subject']}" for x in (check.get('own') or check.get('ground') or [])[:4]]
    newer = [f['scene'] for v, f in zip(check.get('variants', []), check.get('renewed', []))
             if f['scene'] != v['scene']]
    if state == 'holds' and newer:
        state = 'old'
        changes = [f"shown again only with a newer scene ({', '.join(sorted(set(newer)))}), "
                   'and those runs are not in runs.csv yet']
    return {'check': check['id'], 'state': state, 'commit': commit, 'date': date, 'changes': '; '.join(changes)}


def kept_commit(old, new):
    """The rows to write: the old ones while nothing but the commit differs, so that a commit
    that changes no result changes no file."""
    def said(rows):
        return [(r.get('check'), r.get('state'), r.get('changes')) for r in rows]
    return old if said(old) == said(new) and all(r.get('commit') and r.get('date') for r in old) else new


def missing(root=ROOT):
    """What `evidence holds` reads besides git and the records, and is not here: the lab's
    recordings and its table of renewals. Without them it knows less."""
    lab = os.path.join(root, '..', 'OBC-wt-lab', 'build-win')
    absent = []
    if not any(glob.glob(os.path.join(top, 'fights-*')) for top in (lab, 'B:/openbc')):
        absent.append("the lab's recordings")
    if not os.path.exists(os.path.join(lab, 'shared', 'renewals.tsv')):
        absent.append('renewals.tsv')
    return absent


def refresh(target='HEAD'):
    absent = missing()
    if absent:
        print(f"standing.csv kept as it is: not on this machine: {', '.join(absent)}")
        return False
    rows = kept_commit(table('standing.csv'), standing(target))
    save(os.path.join(RECORDS, 'standing.csv'), as_csv(STANDING, rows))
    return True


def experiment(run):
    """What makes a run the experiment it is, not when or by whom it was flown."""
    keys = ['variant', 'tolerance', 'scene', 'mission', 'system', 'ships', 'peers', 'network']
    if not run.get('scene'):        # a scene says its own inputs and what is expected
        keys += ['inputs', 'expected']
    return tuple((k, ' '.join(run.get(k, '').split())) for k in keys)


def counted(check, runs):
    """The matching runs that may close a check: what was seen undrawn on a scene not
    proven to read the same so is on record, and is no part of a proof or a claim."""
    proven = validation_screen.proven_undrawn()
    return [r for r in runs if r['case_id'] == check and r['status'] == 'Matched'
            and not validation_screen.seen_undrawn_only(r, proven)]


def claim(check, runs, closure=None):
    """What a release confirmed, as 12 hex: the check's status, lane, action, grade and source,
    the experiments its matching runs were and what they may differ by, and the way it was
    closed. A check that keeps its number and changes any of these has not been confirmed. Its
    summary, its evidence and which runs they were may change without the claim changing."""
    def plain(text):
        return ' '.join(str(text).split())
    flown = sorted({experiment(r) for r in counted(check['id'], runs)})
    said = [plain(check.get(k, '')) for k in ('status', 'lane', 'action', 'grade', 'source')]
    said += [plain(closure['way']) if closure else '', json.dumps(flown)]
    return hashlib.sha256('\n'.join(said).encode('utf-8')).hexdigest()[:12]


def confirmed(releases, checks, runs, closures):
    """Check id to its row of the last release, for the claims that are still the same: what
    state_of takes as released. closures: the rows of closures.csv."""
    if not releases:
        return {}
    latest = releases[-1]['release']
    closures = {r['id']: r for r in closures}
    now = {c['id']: claim(c, runs, closures.get(c['id'])) for c in checks}
    return {r['check']: r for r in releases if r['release'] == latest and now.get(r['check']) == r.get('claim')}


def state_of(check, held, released):
    """The word a page leads with. held: check id to its row of standing.csv."""
    status = check['status']
    if status not in CLOSED:
        return status
    # an excluded check rests on no code; code every game runs through differing
    # ('ground') is not enough to call a check ready without a flight
    now = held.get(check['id'], {}).get('state', 'holds' if status == 'Excluded' else 'unknown')
    if now == 'differs':        # a renewal flight disagreed
        return 'Different'
    if now != 'holds':
        return 'To renew'
    return 'Final' if check['id'] in released else 'Prefinal'


def of_original(run):
    """runs.csv names the original by the digest of its program, by words ("original 1.1
    dedicated server") or by both; anything else ("none: ours only", a recorded game) is not it."""
    return bool(re.match(r'original\b|[0-9a-f]{8}', run.get('reference_build', '')))


def of_ours(run):
    """"none, original only" and "not applicable" say openbc-server was not in the run."""
    return bool(re.match(r'(?!none\b|not applicable\b)\S', run.get('openbc_build', '')))


def paired(run):
    """Whether the run holds openbc-server against the original: both sides are there."""
    return of_original(run) and of_ours(run)


def original_alone(run):
    return of_original(run) and not of_ours(run)


def known(check, runs, closure):
    """How what a page says is known."""
    if closure:
        return WAYS.get(closure['way'], closure['way'])
    if any(paired(r) for r in runs):
        return 'Measured in paired games' + ('' if check['status'] in CLOSED else ', not complete')
    if any(original_alone(r) for r in runs):
        return 'Seen in the original alone'
    if runs:
        return 'Seen without a run of the original to compare with'
    if check['evidence']:
        return 'Recorded notes, no paired runs'
    return 'Not looked at' if check['status'] == 'Open' else 'No proof recorded'


def lost_since(checks, held, before):
    """The checks of the last release that the target no longer confirms."""
    ready = {c['id'] for c in checks if state_of(c, held, {}) == 'Prefinal'}
    return sorted(before - ready)


def slug(text):
    return re.sub(r'[^a-z0-9]+', '-', text.lower()).strip('-')


def cell(text):
    # where recordings lie on somebody's disk is not for a page
    text = re.sub(r'(?<![A-Za-z])[A-Za-z]:[\\/](?:[\w.-]+[\\/])*', '', str(text))
    return ' '.join(text.split()).replace('|', '\\|').replace('<', '&lt;')


def run_table(runs):
    """One line for each thing seen, with every run that saw it, each with an address."""
    keys = ('date', 'variant', 'scene', 'reference_build', 'openbc_build', 'status', 'actual')
    groups = collections.OrderedDict()
    for r in sorted(runs, key=lambda r: (r['date'], r['run_id']), reverse=True):
        groups.setdefault(tuple(r.get(k, '') for k in keys), []).append(r['run_id'])
    lines = ['| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |',
             '|---|---|---|---|---|---|---|---|']
    used = collections.Counter()
    for seen, ids in groups.items():
        names = []
        for run in sorted(ids):
            anchor = 'run-' + re.sub(r'[^\w.+-]+', '-', run)
            used[anchor] += 1
            if used[anchor] > 1:
                anchor += f'-{used[anchor]}'
            names.append(f'<a id="{anchor}"></a>{cell(run)}')
        lines.append('| ' + '<br>'.join(names) + ' | ' + ' | '.join(cell(v) for v in seen) + ' |')
    return lines


def undrawn_note(runs):
    """What a page says of its runs that show nothing about a drawn screen, so that no
    text of a record has to remember it."""
    proven = validation_screen.proven_undrawn()
    unproven = [r for r in runs if validation_screen.seen_undrawn_only(r, proven)]
    if not unproven:
        return []
    names = sorted({(r.get('scene') or '').partition(' ')[0] for r in unproven} - {''})
    if len(names) > 4:          # the runs' table names every one
        names = names[:3] + [f'{len(names) - 3} more']
    on = f' (scene {", ".join(names)})' if names else ''
    share = 'Every run' if len(unproven) == len(runs) else f'{len(unproven)} of the {len(runs)} runs'
    return [f'**Undrawn, not proven the same as drawn:** {share} listed here{on} flew without a '
            'drawn screen, where that is not shown to read the same as a drawn one. '
            f'{"It says" if len(runs) == 1 else "These say"} nothing yet about players who see the '
            'game.', '']


def check_page(check, state, runs, closure, row, release, history=()):
    cid, status = check['id'], check['status']
    lines = [f'# {cid}: {cell(check["summary"] or check["action"])}', '',
             f'[All checks](../README.md) > [{cell(check["group"])}](../categories/{slug(check["group"])}.md) > {cid}', '']
    if state == 'Final':
        lines += ['> [!NOTE]', f'> **Final proof**, confirmed on release {release["release"]} '
                  f'(commit {release["commit"][:8]}). This check {HOW[status]}.']
    elif state == 'Prefinal':
        lines += ['> [!NOTE]', f'> **Prefinal**: this check {HOW[status]}, and the result still holds. '
                  'It is ready for the next release, which makes it final.']
    elif state == 'Different' and status in CLOSED:
        lines += ['> [!WARNING]', f'> **Different. This is not final.** This check was closed as one that '
                  f'{HOW[status]}, but a later flight disagreed.']
    elif state == 'To renew':
        why = {'old': 'code it rests on has changed since',
               'ground': 'code every game runs through has changed since'}.get(row.get('state'))
        lines += ['> [!WARNING]', f'> **To renew, not final.** This check {HOW[status]}, but '
                  + (f'{why}. It is not known to be wrong; it is not confirmed on the current code.' if why else
                     "we can't confirm it on the current build.")]
    else:
        lines += ['> [!WARNING]', f'> **{state}. This is not final.** {MEANING[state]} '
                  'What follows is the proof so far.']
    lines += ['', f'**How it is known:** {known(check, runs, closure)}.', '', '## What is checked', '', f'**Do:** {cell(check["action"])}', '',
              f'**It passes when:** {cell(check["grade"])}', '', '## Proof', '']
    lines += undrawn_note(runs)
    if closure:
        lines += [f'Shown by `{closure["way"]}`: {cell(closure["proof"])}', '']
    lines += [cell(check['evidence']) if check['evidence'] else 'None yet.', '']
    for name, key in (('Finding', 'finding'), ('Note', 'note'), ('Test or tool', 'hook'),
                      ('Issue', 'issue'), ('Fixed or seen in', 'build')):
        if check.get(key):
            lines += [f'**{name}:** {cell(check[key])}', '']
    both, theirs = [r for r in runs if paired(r)], [r for r in runs if original_alone(r)]
    alone = [r for r in runs if not of_original(r)]
    if both:
        lines += ['## Paired runs', ''] + run_table(both) + ['']
    if theirs:
        lines += ['## Runs of the original alone', '', 'openbc-server was not in these. They show what the original '
                  'does, not that ours does the same.', ''] + run_table(theirs) + ['']
    if alone:
        lines += ['## Runs with no comparison', '', 'These have no run of the original beside them. They show what '
                  'was seen, not that it is the same.', ''] + run_table(alone) + ['']
    if history:
        lines += ['## Releases', ''] + [f'- {cell(r["release"])} ({r["date"]}, commit {r["commit"][:8]}): confirmed as '
                                        f'{r["status"]}' for r in reversed(history)] + ['']
    if row.get('changes') and state in ('To renew', 'Different'):
        lines += ['## What changed since', ''] + [f'- {cell(c)}' for c in row['changes'].split('; ')] + ['']
    return lines


def counts(items):
    return collections.Counter(state for _, state in items)


def summary_table(rows, first):
    """rows: (name, link, [(check, state)])."""
    lines = [f'| {first} | ' + ' | '.join(ORDER) + ' | All |', '|---' * (len(ORDER) + 2) + '|']
    for name, link, items in rows:
        n = counts(items)
        label = f'[{name}]({link})' if link else name
        lines.append(f'| {label} | ' + ' | '.join(str(n[s] or '') for s in ORDER) + f' | {len(items)} |')
    return lines


def ready_as(everything):
    """What "ready" is made of: an exclusion or another way of showing is not a game played."""
    n = collections.Counter(c['status'] for c, state in everything if state == 'Prefinal')
    return (f'Of those ready, **{n["Matched"]} match the original in paired games**, {n["Proven"]} are shown another '
            f'way, {n["Deviation"]} differ on purpose and {n["Excluded"]} are out of reach in multiplayer.')


def build(checks, runs, closures, releases, held_rows):
    """The pages: path below docs/validation/pages to its text."""
    held = {r['check']: r for r in held_rows}
    released = confirmed(releases, checks, runs, closures)
    closures = {r['id']: r for r in closures}
    by_check = collections.defaultdict(list)
    for row in runs:
        by_check[row['case_id']].append(row)
    latest = releases[-1]['release'] if releases else None
    pages = {}

    def page(path, lines):
        pages[path] = '\n'.join(lines).rstrip() + '\n'

    groups = collections.OrderedDict()
    for check in checks:
        cid = check['id']
        state = state_of(check, held, released)
        groups.setdefault(check['group'], []).append((check, state))
        page(f'checks/{cid}.md', check_page(check, state, by_check[cid], closures.get(cid),
                                             held.get(cid, {}), released.get(cid),
                                             [r for r in releases if r['check'] == cid]))
    for group, items in groups.items():
        lines = [f'# {cell(group)}', '', f'[All checks](../README.md) > {cell(group)}', '']
        lines += summary_table([(group, None, items)], 'Category')
        lines += ['', '| Check | State | How it is known | What it says |', '|---|---|---|---|']
        for check, state in sorted(items, key=lambda i: (ORDER.index(i[1]), i[0]['id'])):
            lines.append(f'| [{check["id"]}](../checks/{check["id"]}.md) | {state} | '
                         f'{known(check, by_check[check["id"]], closures.get(check["id"]))} | '
                         f'{cell(check["summary"] or check["action"])} |')
        page(f'categories/{slug(group)}.md', lines)

    everything = [i for items in groups.values() for i in items]
    total = counts(everything)
    unclosed = sum(1 for c, _ in everything if c['status'] not in CLOSED)
    lines = ['# Every check, and its proof', '',
             f'**This is not an all-clear:** {unclosed} of {len(everything)} checks are not closed.', '',
             f'{total["Final"]} are final and {total["Prefinal"]} are ready for the next release.', '',
             *([ready_as(everything), ''] if total['Prefinal'] else []),
             *([f'Whether a result still holds is a **snapshot** of commit {held_rows[0]["commit"][:8]} of {held_rows[0].get("date")}, not of today. '
                'Code changed since then is not in it until `tools/validation.py standing` runs again.', '']
               if held_rows else []),
             f'The last release with confirmed checks is {latest}.' if latest else
             'There is no release yet, so nothing is final.', '',
             'A result seen without a drawn screen closes no check unless its scene is proven to read '
             'the same drawn; until then it is recorded as "undrawn, not proven the same as drawn".', '',
             '| State | Meaning |', '|---|---|']
    lines += [f'| {s} | {MEANING[s]} |' for s in ORDER]
    lines += ['', '## By category', '']
    lines += summary_table([(g, f'categories/{slug(g)}.md', items) for g, items in groups.items()]
                           + [('**All**', None, everything)], 'Category')
    page('README.md', lines)
    return pages


def current():
    return build(*(table(n) for n in ('checks.csv', 'runs.csv', 'closures.csv', 'releases.csv', 'standing.csv')))


def on_disk():
    found = {}
    top = os.path.join(RECORDS, PAGES)
    for folder, _, names in os.walk(top):
        for name in names:
            path = os.path.join(folder, name)
            with open(path, encoding='utf-8') as f:
                found[os.path.relpath(path, top).replace(os.sep, '/')] = f.read()
    return found


def write_pages():
    pages = current()
    for path in set(on_disk()) - set(pages):
        os.remove(os.path.join(RECORDS, PAGES, path))
    for path, text in pages.items():
        save(os.path.join(RECORDS, PAGES, path), text)


def out_of_date():
    """For validation.py check: the pages that differ from what the records make."""
    pages, found = current(), on_disk()
    return sorted(p for p in set(pages) | set(found) if pages.get(p) != found.get(p))


def release_rows(name, commit, date, checks, runs, closures, held):
    """The rows a release adds to releases.csv: one for each check that is ready."""
    closures = {r['id']: r for r in closures}
    rows = []
    for c in checks:
        if state_of(c, held, {}) != 'Prefinal':
            continue
        proof = closures[c['id']]['way'] if c['id'] in closures else \
            ' '.join(r['run_id'] for r in counted(c['id'], runs))
        rows.append({'release': name, 'date': date, 'commit': commit, 'check': c['id'], 'status': c['status'],
                     'claim': claim(c, runs, closures.get(c['id'])), 'standing': 'holds', 'recorded_proof': proof})
    return rows


# everything a verdict rests on: a release refuses uncommitted changes to any of it
RESTS_ON = ['src', 'include', 'data', 'manifests', 'tools', 'tests', 'Makefile'] + \
    [f'docs/validation/{n}' for n in ('checks.csv', 'runs.csv', 'closures.csv', 'scenes.json', 'scenes', 'proven-undrawn.txt')]


def sound():
    """The ordinary check of the records, as everybody runs it."""
    return subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'tools', 'validation.py'), 'check'],
                          cwd=ROOT).returncode == 0


def release(name, drop=()):
    releases = table('releases.csv')
    if any(r['release'] == name for r in releases):
        raise SystemExit(f'release {name} is already recorded')
    if not sound():
        raise SystemExit('the records do not pass `tools/validation.py check`: no release from them')
    changed = subprocess.run(['git', 'status', '--porcelain', '--', *RESTS_ON], check=True, cwd=ROOT,
                             capture_output=True, text=True).stdout
    if changed:
        raise SystemExit('uncommitted changes: a release names the commit it was checked at\n'
                         + changed)
    # the commit asked about, fixed once: standing.csv may name an older one that said the same
    commit = subprocess.run(['git', 'rev-parse', '--short=12', 'HEAD'], check=True, cwd=ROOT,
                            capture_output=True, text=True).stdout.strip()
    if not refresh(commit):
        raise SystemExit('a release needs what holds reads: run it on the lab PC')
    checks, held_rows = table('checks.csv'), table('standing.csv')
    held = {r['check']: r for r in held_rows}
    before = {r['check'] for r in releases if r['release'] == releases[-1]['release']} if releases else set()
    lost = lost_since(checks, held, before)
    unnamed = sorted(set(lost) - set(drop))
    if unnamed:
        raise SystemExit('final on the last release and not confirmed now: ' + ', '.join(unnamed)
                         + '\nShow them again, or name each one with --drop.')
    rows = release_rows(name, commit, datetime.date.today().isoformat(), checks, table('runs.csv'),
                        table('closures.csv'), held)
    if not rows:
        raise SystemExit(f'no check is ready, so release {name} would name none: nothing recorded')
    releases += rows
    save(os.path.join(RECORDS, 'releases.csv'), as_csv(COLUMNS, releases))
    write_pages()


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('what', choices=['release'])
    p.add_argument('name')
    p.add_argument('--drop', action='append', default=[], metavar='CHECK',
                   help='leave out a check that was final on the last release')
    a = p.parse_args(argv)
    release(a.name, a.drop)


if __name__ == '__main__':
    main()
