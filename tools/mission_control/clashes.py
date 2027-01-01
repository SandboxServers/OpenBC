"""Which branches change the same function, before anybody merges them. git is only read.

Taken from each branch's own commits: those neither in main nor in the newest collecting
branch (work/pr-N). A change that both have word for word is no clash, nor is white space or
a line end. Not seen: what is not
committed yet, and changes in different functions that need each other.

What a commit changes, and what a trial merge of two of them gives, never changes again: both are kept in the state folder
and reckoned for new ones only, a limited time each turn."""
import hashlib
import itertools
import json
import os
import re
import subprocess
import tempfile
import time

from . import repo

CODE = ('.py', '.c', '.h', '.js', '.sh')
ONLY = ['--', *('*' + kind for kind in CODE)]            # what is read at all: most of a branch is records and pages
DAYS = 3
IN_WORK = 86400         # a branch counts as in work when it is open and has changed within this time
ATTRIBUTES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'diff.attributes')
HUNK = re.compile(r'@@ -\S+ \+\S+ @@ ?(.*)')
NAMES = {'.py': re.compile(r'\s*(?:async\s+)?(?:def|class)\s+(\w+)'),
         '.js': re.compile(r'(?:export\s+)?(?:async\s+)?(?:function\s*\*?\s*(\w+)|(?:const|let|class)\s+(\w+)\b(?=.*(?:=>|function|\{\s*$)))'),
         '.sh': re.compile(r'(?:function\s+)?(\w+)\s*\(\)')}
NAMES['.c'] = NAMES['.h'] = re.compile(r'(?!return\b|else\b)[A-Za-z_][\w\s*]*?\b(\w+)\s*\([^;]*$')


def named(line, kind):
    m = NAMES[kind].match(line)
    return next((g for g in m.groups() if g), None) if m else None


def class_at(lines, n):
    """The classes that line n of a Python file stands in, outermost first, each with a dot."""
    out, depth = '', None
    for line in reversed(lines[:n]):
        if not line.strip() or line.lstrip().startswith('#'):        # neither ends a function, wherever it stands
            continue
        here = len(line) - len(line.lstrip())
        if depth is None:
            depth = here
        elif here < depth:
            depth = here
            m = re.match(r'\s*class\s+(\w+)', line)
            out = f'{m[1]}.{out}' if m else out
        if not depth:
            break
    return out


def changes(patch, text=None):
    """A patch's changes: (file, function) -> the marks of what was changed there. What
    stands outside every function (imports, lists) is left out. text(commit, file) gives a Python
    file's lines, so that methods of the same name in two classes are two functions; what is
    taken out is looked up in the file before, text(commit + '^', file)."""
    out, path, kind, where, texts, commit, lines, at, old, was = {}, None, None, None, {}, None, [], 0, [], 0

    def full(name, lines, at):
        inside = class_at(lines, at) if name and lines else ''
        return name if not name or inside.endswith(f'{name}.') else inside + name

    def close():
        for name, lines in texts.items():
            if name and path:
                text = '\n'.join(lines).encode('utf-8', 'replace')
                out.setdefault((path, name), set()).add(hashlib.sha1(text).hexdigest()[:16])
        texts.clear()
    for line in patch.splitlines():
        if line.startswith('commit ') and re.fullmatch(r'commit [0-9a-f]{40,64}', line):
            commit = line[7:]
        elif line.startswith('diff --git '):
            close()
            path = line.rsplit(' b/', 1)[-1]
            kind = os.path.splitext(path)[1]
            path, where, inside = path if kind in CODE else None, None, False
            lines, old = [text(c, path) if text and commit and kind == '.py' else [] for c in (commit, f'{commit}^')]
        elif path and line.startswith('@@ '):
            close()
            m, inside = HUNK.match(line), True
            was, at = (int(n) for n in re.match(r'@@ -(\d+)\S* \+(\d+)', line).groups())
            where = full(named(m[1], kind), *((old, was) if old else (lines, at))) if m else None      # git names it from the file before
            was, at = was - 1, at - 1
        elif path and inside and line[:1] in ('+', '-'):
            if line[0] == '+':
                at += 1
            else:
                was += 1
            where = full(named(line[1:], kind), *((old, was) if line[0] == '-' and old else (lines, at))) or where       # a function that is new or renamed
            if line[1:].strip():
                texts.setdefault(where, []).append(line)
    close()
    return out


TEXT = re.compile(r'("(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')')


def bare(line, path):
    """A line as it is compared: without white space that means nothing. What stands in quotes
    keeps its own, two words stay two, and Python keeps how far a line is set in."""
    parts = TEXT.split(line.strip())
    parts[::2] = [re.sub(r'(?<=\w) (?=\w)|( )', lambda m: '' if m[1] else ' ', re.sub(r'\s+', ' ', p)) for p in parts[::2]]
    text = ''.join(parts)
    return re.match(r'\s*', line)[0].expandtabs(8) + text if text and path.endswith('.py') else text


def blocks(patch):
    """A patch's hunks: (file, the lines as they were, the lines as they became), with those around."""
    out, path, inside = [], None, False
    for line in patch.splitlines():
        if line.startswith('diff --git '):
            path, inside = line.rsplit(' b/', 1)[-1], False
        elif line.startswith('@@ '):
            inside = True
            out.append((path, [], []))
        elif inside and line[:1] in ('+', '-', ' '):
            text = bare(line[1:], path)
            if text:
                for side in {'-': (1,), '+': (2,)}.get(line[0], (1, 2)):
                    out[-1][side].append(text)
    return [b for b in out if os.path.splitext(b[0])[1] in CODE and b[1] != b[2]]


def taken(text, before, after):
    """Whether a hunk is in this text: its lines stand there as they became, among the same
    neighbours, and nowhere as they were. In doubt no: then a clash is told once too often."""
    was, now = ('\n' + '\n'.join(x) + '\n' if x else '' for x in (before, after))
    if not now:
        return not text.strip()             # the whole file went
    if now not in text:
        return False
    return not was or (text.count(was) <= text.count(now) if was in now else was not in text)


def newest_collector(branches):
    """The branch the next pull request is put together on."""
    found = [(int(m[1]), b['name']) for b in branches for m in [re.fullmatch(r'work/pr-(\d+)', b['name'])] if m]
    return max(found)[1] if found else None


class Clashes:
    AT_ONCE = 200           # commits read by one call of git
    TRIALS = 10             # merges tried by one call: each takes up to a second
    SPARE = 20              # seconds a turn goes on starting trial merges; the rest is tried in the next
    MOST = 100              # only so many pairs are tried, the newest of those in work on both sides
    TOLD = 60               # and so many of each kind are told one by one; the others are counted

    def __init__(self, config):
        self.config, self.changed = config, False
        self.hunks, self.texts = {}, {}
        # Kept across a restart: {commit: {(file, function): marks}}, {(commit, commit): files git cannot merge, or None},
        # {(commit, bases): whether they have all of it}.
        self.commits, self.pairs, self.done = {}, {}, {}
        state = getattr(config, 'state', None)
        self.path = state and os.path.join(state, 'clashes.json')
        mark = hashlib.sha1()                           # of what reads the changes: another reader finds other things
        for name in (__file__, ATTRIBUTES):
            with open(name, 'rb') as f:
                mark.update(f.read())
        self.mark = mark.hexdigest()
        try:
            with open(self.path or '', encoding='utf-8') as f:
                kept = json.load(f)
            if kept['mark'] == self.mark:
                self.commits = {c: {(p, n): frozenset(m) for p, n, m in found} for c, found in kept['commits'].items()}
                self.pairs = {(a, b): files for a, b, files in kept['pairs']}
                self.done = {(c, tuple(base)): whole for c, base, whole in kept['done']}
        except (OSError, ValueError, KeyError, TypeError):
            pass

    def keep(self):
        if self.path and self.changed:
            with open(self.path + '.new', 'w', encoding='utf-8') as f:
                json.dump({'mark': self.mark, 'commits': {c: [[p, n, sorted(m)] for (p, n), m in found.items()] for c, found in self.commits.items()},
                           'pairs': [[*k, files] for k, files in self.pairs.items()],
                           'done': [[c, base, whole] for (c, base), whole in self.done.items()]}, f)
            os.replace(self.path + '.new', self.path)
        self.changed = False

    def git(self, *args, **more):
        return repo.run(['git', *args], self.config.repo, timeout=180, **more)

    def read(self, commits):
        """What each of these commits changes, where it is not known yet."""
        new = [c for c in commits if c not in self.commits]
        for i in range(0, len(new), self.AT_ONCE):
            patch = self.git('-c', 'core.attributesFile=' + ATTRIBUTES, 'log', '--no-walk', '--stdin', '-p', '-U0', '-w', '--format=commit %H',
                             '--no-color', '--no-ext-diff', '--no-renames', *ONLY, input=''.join(f'{c}\n' for c in new[i:i + self.AT_ONCE]))
            files = self.files(patch)
            for one in re.split(r'(?m)^(?=commit [0-9a-f]{40,64}$)', patch)[1:]:
                self.commits[one[7:one.index('\n')].strip()] = changes(one, lambda *of: files.get(of, []))
            for c in new[i:i + self.AT_ONCE]:
                self.commits.setdefault(c, {})              # no code in it
            self.changed = True

    def files(self, patch):
        """The Python files a log's commits changed, as each commit left them: {(commit, file): lines}."""
        want, commit = [], None
        for line in patch.splitlines():
            if re.fullmatch(r'commit [0-9a-f]{40,64}', line):
                commit = line[7:]
            elif line.startswith('diff --git ') and line.endswith('.py'):
                want += [(c, line.rsplit(' b/', 1)[-1]) for c in (commit, f'{commit}^')]
        if not want:
            return {}
        done = subprocess.run(['git', 'cat-file', '--batch'], cwd=self.config.repo, capture_output=True, timeout=60, check=True,
                              input=''.join(f'{c}:{f}\n' for c, f in want).encode(), creationflags=repo.NO_WINDOW).stdout
        out, at = {}, 0
        for of in want:                     # each: "id kind size", then so many bytes; or "... missing"
            end = done.index(b'\n', at)
            head, at = done[at:end].split(b' '), end + 1
            if head[-1] != b'missing':
                size = int(head[-1])
                out[of] = done[at:at + size].decode('utf-8', 'replace').splitlines()
                at += size + 1
        return out

    def text(self, base, path):
        """A file of a base as it is compared, '' where there is none."""
        if (base, path) not in self.texts:
            try:
                text = self.git('show', f'{base}:{path}')
            except subprocess.CalledProcessError:       # not there
                text = ''
            lines = [bare(x, path) for x in text.splitlines()]
            self.texts[base, path] = '\n' + '\n'.join(x for x in lines if x) + '\n'
        return self.texts[base, path]

    def superseded(self, commit, base):
        """Whether all the code a branch puts in stands in main or the collecting branch already,
        and all it only takes out is gone there: then nothing in it is missing."""
        if (commit, base) not in self.done:
            self.changed = True
            self.done[commit, base] = any(all(taken(self.text(b, path), before, after) for path, before, after in self.since(b, commit)) for b in base)
        return self.done[commit, base]

    def since(self, base, commit):
        """What a branch changes since it left a base. That point seldom moves when the base does."""
        try:
            left = self.git('merge-base', base, commit).strip()
        except subprocess.CalledProcessError:           # they have nothing in common
            return [('', [], [''])]
        if (left, commit) not in self.hunks:
            self.hunks[left, commit] = blocks(self.git('diff', '-U3', '--no-color', '--no-ext-diff', '--no-renames', left, commit, *ONLY))
        return self.hunks[left, commit]

    def merge(self, pairs):
        """Tries each pair that was not tried yet, as far as the time goes."""
        until, new = time.time() + self.SPARE, [p for p in pairs if p not in self.pairs]
        objects = os.path.join(self.config.repo, self.git('rev-parse', '--git-path', 'objects').strip()) if new else ''
        for i in range(0, len(new), self.TRIALS):
            if i and time.time() > until:
                break
            self.pairs.update(self.tried(new[i:i + self.TRIALS], objects))
            self.changed = True

    def tried(self, part, objects):
        """{pair: the files git cannot merge by itself, None where it could not be tried}."""
        try:
            with tempfile.TemporaryDirectory() as aside:    # the trial's files stay out of the repository
                return dict(zip(part, trials(self.git(
                    'merge-tree', '--write-tree', '--name-only', '--no-messages', '--stdin', input=''.join(f'{a} {b}\n' for a, b in part),
                    env={**os.environ, 'GIT_OBJECT_DIRECTORY': aside, 'GIT_ALTERNATE_OBJECT_DIRECTORIES': os.path.abspath(objects)}))))
        except subprocess.CalledProcessError as e:
            if e.returncode == 129 or len(part) == 1:       # an older git, or two without a common past
                return dict.fromkeys(part)
            half = len(part) // 2                           # one of them spoils it for the others
            return {**self.tried(part[:half], objects), **self.tried(part[half:], objects)}

    def look(self, branches):
        now, collector = time.time(), newest_collector(branches)
        base = ['origin/main'] + ([collector] if collector else [])
        base = tuple(self.git('rev-parse', *base).split())
        asked = [b for b in branches if b['ahead'] and b['name'] != 'main' and not b['name'].startswith(('scratch/', 'merge/', 'work/pr-'))
                 and now - b['at'] <= DAYS * 86400]
        ids, held = repo.own([b['head'] for b in asked], base, self.config.repo)
        self.read(ids)
        mine = [(b, held[b['head']]) for b in asked if held.get(b['head'])]
        # A branch that another holds whole speaks through that one, which is in work if either is.
        tops = [(dict(b, tree=any(o.get('tree') and now - o['at'] < IN_WORK for o, other in mine if not other & ~has)), has)
                for i, (b, has) in enumerate(mine) if not any(
                    not has & ~other and (has != other or j < i) for j, (_, other) in enumerate(mine) if j != i)]
        mine = []
        for b, has in tops:
            found = {}
            for n, commit in enumerate(ids):
                if has >> n & 1:
                    for at, marks in self.commits.get(commit, {}).items():
                        found.setdefault(at, set()).update(marks)
            if found:
                mine.append((b, found))
        met = []
        for (a, x), (b, y) in itertools.combinations(mine, 2):
            both = [w for w in x.keys() & y.keys() if x[w] - y[w] and y[w] - x[w]]
            if both:
                met.append((a, b, both, tuple(sorted((a['head'], b['head'])))))
        old = {b['head']: self.superseded(b['head'], base) for a, b_, *_ in met for b in (a, b_)}
        # First those in work on both sides: a merge of them is what somebody will meet.
        live = lambda a, b: bool(a['tree'] and b['tree'] and not old[a['head']] and not old[b['head']])
        met.sort(key=lambda m: (not live(*m[:2]), -max(m[0]['at'], m[1]['at'])))
        asked = list(dict.fromkeys(m[3] for m in met if live(*m[:2])))[:self.MOST]
        self.merge(asked)
        out = []
        for a, b, both, pair in met:
            stuck = self.pairs.get(pair)
            out.append({'branches': [a['name'], b['name']], 'at': max(a['at'], b['at']),
                        'stuck': stuck and [f for f in stuck if f in {w[0] for w in both}],
                        'tried': stuck is not None, 'waits': pair in asked and pair not in self.pairs, 'live': live(a, b), 'superseded': [z['name'] for z in (a, b) if old[z['head']]],
                        'functions': [{'file': f, 'name': n} for f, n in sorted(both)]})
        self.forget(set(ids), {m[3] for m in met}, set(old), base)
        self.keep()
        out.sort(key=lambda c: (not c['live'], not c['stuck'], -c['at']))
        kinds = [[c for c in out if c['superseded']], [c for c in out if c['live']], [c for c in out if not c['live'] and not c['superseded']]]
        return {'pairs': [c for of in kinds[1:] + kinds[:1] for c in of[:self.TOLD]], 'count': dict(zip(('superseded', 'live', 'quiet'), map(len, kinds))),
                'old': sorted(name for name in {n for c in kinds[0] for n in c['superseded']}), 'looked': len(mine), 'since': collector or 'main', 'at': now}

    def forget(self, commits, pairs, heads, base):
        """What no branch asks for any more."""
        self.commits = {k: v for k, v in self.commits.items() if k in commits}
        self.pairs = {k: v for k, v in self.pairs.items() if k in pairs}
        self.hunks = {k: v for k, v in self.hunks.items() if k[1] in heads}
        self.done = {k: v for k, v in self.done.items() if k[0] in heads and k[1] == base}
        self.texts = {k: v for k, v in self.texts.items() if k[0] in base}


def trials(said):
    """What "git merge-tree --stdin" answers, one entry a pair: the files it could not merge."""
    out, parts = [], said.split('\0')
    while len(parts) > 2:                               # merged or not, the tree, the files, an empty one
        end = parts.index('', 2)
        out.append([] if parts[0].strip() == '1' else parts[2:end])
        parts = parts[end + 1:]
    return out
