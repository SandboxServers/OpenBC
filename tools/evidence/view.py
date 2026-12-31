"""Mission control's "Still true?" tab: which results hold on main and on the next batch.

The sums are made by a process of their own, at low priority, and kept in a file; the
page only reads it. They are made again when a branch has moved, or after an hour."""
import functools
import json
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
STATE = os.path.join(os.path.expanduser('~'), '.openbc', 'evidence')
MADE = os.path.join(STATE, 'view.json')
SPREAD = os.path.join(STATE, 'scatter.json')    # how much the original varies
TRIED = os.path.join(STATE, 'tried.json')       # what was tried, and the machines
ID = 'holds'
LABEL = 'Still true?'
STATIC = {'/holds.js': 'static/holds.js'}
LOW = getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0) | getattr(subprocess, 'CREATE_NO_WINDOW', 0)

_lock = threading.Lock()
_state = {'running': False, 'asked': 0.0, 'failed': None, 'read': {}}


def _git(*args):
    return subprocess.run(['git', '-C', ROOT, *args], capture_output=True, check=True, text=True,
                          creationflags=LOW).stdout


def branches():
    """(the refs' commits, the ref of the next batch: the pull-request branch last committed
    to). Not the highest number: a branch named after a pull request (work/pr-261) beat
    the batch branch with it."""
    lines = [line.split() for line in _git(
        'for-each-ref', '--format=%(refname:short) %(objectname) %(committerdate:unix)',
        'refs/remotes/origin/main', 'refs/remotes/origin/work/pr-*').splitlines()]
    def later(a, b):
        # A commit's time is in whole seconds: of two in the same one, the branch that
        # holds the other is the later, else the higher number.
        if a[0] != b[0]:
            return a[0] - b[0]
        for one, other, sign in ((a, b, -1), (b, a, 1)):
            try:
                _git('merge-base', '--is-ancestor', one[2], other[2])
                return sign
            except subprocess.CalledProcessError:
                pass
        return int(a[1].rsplit('-', 1)[1]) - int(b[1].rsplit('-', 1)[1])

    batches = sorted(((int(when), name, at) for name, at, when in lines
                      if "work/pr-" in name and name.rsplit("-", 1)[1].isdigit()),
                     key=functools.cmp_to_key(later))
    return tuple((name, at) for name, at, _ in lines), batches[-1][1] if batches else 'origin/main'


def _make(next_ref):
    command = [sys.executable, '-B', HERE, 'holds', '--target', 'origin/main', '--also', 'next batch=' + next_ref,
               '--records', next_ref, '--json', MADE]
    try:
        os.makedirs(STATE, exist_ok=True)
        done = subprocess.run(command, capture_output=True, text=True, timeout=1800, creationflags=LOW, cwd=ROOT)
        _state['failed'] = None if done.returncode == 0 else (done.stderr.strip().splitlines() or ['failed'])[-1]
        # thousands of recordings are read for these: not as often
        for what, path, hours in (('tried', TRIED, 1), ('scatter', SPREAD, 6)):
            if _age(path) < hours * 3600:
                continue
            done = subprocess.run([sys.executable, '-B', HERE, what, '--records', next_ref, '--target', next_ref,
                                   '--json', path], capture_output=True, text=True, timeout=3600,
                                  creationflags=LOW, cwd=ROOT)
            if done.returncode:
                _state['failed'] = (done.stderr.strip().splitlines() or ['failed'])[-1]
    except (OSError, subprocess.SubprocessError) as error:
        _state['failed'] = str(error)
    finally:
        _state['running'] = False


def _age(path):
    try:
        return time.time() - os.path.getmtime(path)
    except OSError:
        return float('inf')


def _read(path):
    """A kept report, read again when it has changed."""
    try:
        changed = os.path.getmtime(path)
        if _state['read'].get(path, (0,))[0] != changed:
            with open(path, encoding='utf-8') as f:
                _state['read'][path] = (changed, json.load(f))
    except (OSError, ValueError):
        pass
    return _state['read'].get(path, (0, None))[1]


def _stale(refs, next_ref):
    """Whether the kept report is old, or was made of other commits than the branches
    name now."""
    if _age(MADE) > 3600 or _age(SPREAD) > 6 * 3600 or _age(TRIED) > 3600:
        return True
    try:
        with open(MADE, encoding='utf-8') as f:
            made = {t['ref']: t['target'] for t in json.load(f)['targets']}
    except (OSError, ValueError, KeyError):
        return True
    commits = dict(refs)
    return made != {ref: commits.get(ref) for ref in ('origin/main', next_ref)}


def _keep_fresh():
    with _lock:
        if _state['running'] or time.time() - _state['asked'] < 60:
            return
        _state['asked'] = time.time()
        try:
            refs, next_ref = branches()
        except (OSError, subprocess.SubprocessError) as error:
            _state['failed'] = str(error)
            return
        if _stale(refs, next_ref):
            _state['running'] = True
            threading.Thread(target=_make, args=(next_ref,), daemon=True).start()


def answer(query, signed):
    _keep_fresh()
    return {'report': _read(MADE), 'spread': _read(SPREAD), 'tried': _read(TRIED), 'making': _state['running'],
            'failed': _state['failed'] if signed else bool(_state['failed'])}


ROUTES = {'/api/holds': answer}
