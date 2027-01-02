"""How far we are: the validation tables, the differences from the original with where each
one stands, how the closed checks grew over time, and the decisions waiting."""
import csv
import io
import os
import re
import subprocess
import time

from .flights import read_text
from .repo import run

CLOSED = {'Matched', 'Proven', 'Excluded', 'Deviation'}
PATH = 'docs/validation/checks.csv'
TITLES = {'M0': 'Trust the laboratory', 'M1': 'Host compatibility', 'M2': 'World consistency',
          'M3': 'Ship simulation', 'M4': 'Combat simulation', 'M5': 'Multiplayer completeness',
          'M6': 'Release qualification'}


def parse(text):
    return list(csv.DictReader(io.StringIO(text)))


def number_of(ref):
    """The N of a work/pr-N, 0 for any other branch."""
    m = re.search(r'(?:^|/)work/pr-(\d+)$', ref)
    return int(m[1]) if m else 0


def newest_ref(config):
    """The branch the next version comes from: the highest work/pr-N that has main's newest records,
    whichever was written to last. One left behind, or named after a pull request's number, is passed over."""
    refs = run(['git', 'for-each-ref', '--sort=-committerdate', '--format=%(refname:short)']
               + ['refs/remotes/' + r for r in config.records_refs], config.repo).split()
    best = sorted((r for r in refs if number_of(r)), key=number_of, reverse=True)       # of equals the first, the newest
    return next((r for r in best[:8] if leading(config, r) == r), best[0] if best else refs[0] if refs else 'origin/main')


def leading(config, ref):
    """That branch, or main where the branch lacks the newest records of main: once merged it is left behind."""
    last = run(['git', 'log', '-1', '--format=%H', 'origin/main', '--', PATH], config.repo).strip()
    try:
        run(['git', 'merge-base', '--is-ancestor', last, ref], config.repo)
        return ref
    except subprocess.CalledProcessError:
        return 'origin/main'


def not_uploaded(config, ref):
    """A work/pr-N on this PC that is newer than the one shown and was not pushed yet."""
    refs = run(['git', 'for-each-ref', '--format=%(refname:short)', 'refs/heads/work/', 'refs/remotes/origin/work/'], config.repo).split()
    best = max((r for r in refs if not r.startswith('origin/') and 'origin/' + r not in refs), key=number_of, default='')
    return best if number_of(best) > number_of(ref) else ''


def count(rows):
    out = {}
    for r in rows:
        m = out.setdefault(r['milestone'], {'checks': 0, 'closed': 0, 'different': 0, 'doing': 0})
        m['checks'] += 1
        m['closed'] += r['status'] in CLOSED
        m['different'] += r['status'] == 'Different'
        m['doing'] += r['status'] not in CLOSED and r['status'] != 'Open'
    return out


def waiting(rows):
    """Closed checks whose own text says that the test pilot they were flown with is still to be proven,
    counted as tools/validation.py does for STATUS.md."""
    return sum(r['status'] in CLOSED and "waiting for the pilot's proof" in (r.get('evidence') or '') for r in rows)


def stage(row, main_findings):
    """Where a difference stands: seen, fixed (not flown), checked; and whether main has it."""
    finding = (row.get('finding') or '').strip()
    if not finding:
        return None
    main = main_findings.get(row['id'])
    return {'id': row['id'], 'title': row.get('action', ''), 'stage': finding,
            'in_main': finding != 'seen' and main == finding, 'build': row.get('build', ''),
            'what': row.get('evidence', ''), 'issue': row.get('issue', ''), 'status': row['status']}


_history = {}       # commit -> (time, closed, all)


def history(config, ref, days=14):
    """Closed checks at each commit of the records that changed them, the newest of each hour."""
    out = {}
    lines = run(['git', 'log', ref, '--first-parent', f'--since={days}.days', '--format=%H %ct', '--', PATH], config.repo).split('\n')
    for line in lines:
        if not line:
            continue
        commit, at = line.split()
        hour = int(at) // 3600
        if hour in out:
            continue
        if commit not in _history:
            try:
                rows = parse(run(['git', 'show', f'{commit}:{PATH}'], config.repo))
                _history[commit] = (int(at), sum(r['status'] in CLOSED for r in rows), len(rows))
            except (subprocess.CalledProcessError, KeyError):
                _history[commit] = None
        if _history[commit]:
            out[hour] = _history[commit]
    return sorted(out.values())


def look(config, evidence=None):
    newest = newest_ref(config)
    ref = leading(config, newest)
    rows = parse(run(['git', 'show', f'{ref}:{PATH}'], config.repo))
    main = {r['id']: (r.get('finding') or '').strip()
            for r in parse(run(['git', 'show', f'origin/main:{PATH}'], config.repo))}
    main_rows = parse(run(['git', 'show', f'origin/main:{PATH}'], config.repo))
    milestones = count(rows)
    differences = [d for d in (stage(r, main) for r in rows) if d]
    out = {'ref': ref, 'next': not_uploaded(config, newest), 'at': time.time(),
           'closed': sum(m['closed'] for m in milestones.values()), 'checks': len(rows),
           'waiting': waiting(rows),
           'closed_main': sum(r['status'] in CLOSED for r in main_rows),
           'milestones': [dict(m, id=k, title=TITLES.get(k, k)) for k, m in sorted(milestones.items())],
           'differences': differences, 'history': history(config, ref)}
    if evidence:
        out['commit'] = evidence.load(ref, rows, main_rows)['commit'][:7]     # the rest is asked for by itself
    return out


def tables(text):
    """shared/decisions.md: a heading, then a table. -> {heading: [rows]}"""
    out, rows, head = {}, None, None
    for line in text.splitlines():
        if line.startswith('## '):
            rows, head = out.setdefault(line[3:].strip().lower(), []), None
        elif rows is not None and line.startswith('|'):
            cells = [c.strip() for c in line.strip().strip('|').split('|')]
            if head is None:
                head = [c.lower() for c in cells]
            elif not set(''.join(cells)) <= set('-: '):
                rows.append(dict(zip(head, cells)))
    return out


def decisions(config):
    path = os.path.join(config.shared, 'decisions.md')
    t = tables(read_text(path))
    notes = {}
    for line in read_text(os.path.join(config.shared, 'decisions-from-page.tsv')).splitlines():
        cells = line.split('\t')
        if len(cells) >= 3:
            notes[cells[1]] = {'at': float(cells[0]), 'answer': cells[2]}
    open_ = [dict(r, note=notes.get(r.get('id'))) for r in t.get('open', [])]
    return {'open': open_, 'off': next((v for k, v in t.items() if k.startswith('put off')), []),
            'answered': t.get('answered', []), 'at': os.path.getmtime(path) if os.path.exists(path) else 0}
