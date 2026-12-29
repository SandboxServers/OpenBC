"""Which branches change the same function, before anybody merges them. git is only read.

Taken from each branch's own commits: those neither in main nor in the newest collecting
branch (work/pr-N). A change that both have word for word is no clash, nor is white space or
a line end. Not seen: what is not
committed yet, and changes in different functions that need each other."""
import hashlib
import itertools
import os
import re
import subprocess
import tempfile
import time

from . import repo

CODE = ('.py', '.c', '.h', '.js', '.sh')
DAYS = 3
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
    def __init__(self, config):
        self.config, self.own, self.pairs, self.done = config, {}, {}, {}

    def of(self, branch, base):
        """A branch's own commits and what they change, kept until it or the base moves."""
        key = (branch['commit'], base)
        if key not in self.own:
            patch = repo.run(
                ['git', '-c', 'core.attributesFile=' + ATTRIBUTES, 'log', '--no-merges', '-p', '-U0', '-w', '--format=commit %H',
                 '--no-color', '--no-ext-diff', '--no-renames', branch['commit'], '--not', *base], self.config.repo)
            files = self.files(patch)
            self.own[key] = (frozenset(re.findall(r'^commit ([0-9a-f]{40,64})$', patch, re.M)),
                             changes(patch, lambda *of: files.get(of, [])))
        return key, self.own[key]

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

    def superseded(self, commit, base):
        """Whether all the code a branch puts in stands in main or the collecting branch already,
        and all it only takes out is gone there: then nothing in it is missing."""
        key = (commit, base)
        if key not in self.done:
            git = lambda *a: repo.run(['git', *a], self.config.repo)
            self.done[key] = False
            for b in base:
                texts, whole = {}, True
                for path, before, after in blocks(git('diff', '-U3', '--no-color', '--no-ext-diff', '--no-renames',
                                                      f'{b}...{commit}')):
                    if path not in texts:
                        try:
                            text = git('show', f'{b}:{path}')
                        except subprocess.CalledProcessError:       # not there
                            text = ''
                        lines = [bare(x, path) for x in text.splitlines()]
                        texts[path] = '\n' + '\n'.join(x for x in lines if x) + '\n'
                    if not taken(texts[path], before, after):
                        whole = False
                        break
                if whole:
                    self.done[key] = True
                    break
        return self.done[key]

    def merges(self, a, b):
        """The files git cannot merge by itself; None where it could not be tried."""
        key = tuple(sorted((a, b)))
        if key not in self.pairs:
            objects = os.path.join(self.config.repo, repo.run(
                ['git', 'rev-parse', '--git-path', 'objects'], self.config.repo).strip())
            with tempfile.TemporaryDirectory() as aside:    # the trial's files stay out of the repository
                done = subprocess.run(['git', 'merge-tree', '--write-tree', '--name-only', '--no-messages', *key],
                                      cwd=self.config.repo, capture_output=True, text=True, encoding='utf-8',
                                      errors='replace', timeout=60, creationflags=repo.NO_WINDOW,
                                      env={**os.environ, 'GIT_OBJECT_DIRECTORY': aside,
                                           'GIT_ALTERNATE_OBJECT_DIRECTORIES': os.path.abspath(objects)})
            self.pairs[key] = (done.stdout.split('\n')[1:] if done.returncode == 1 else
                               [] if done.returncode == 0 else None)
        found = self.pairs[key]
        return None if found is None else [f for f in found if f]

    def look(self, branches):
        now, collector = time.time(), newest_collector(branches)
        base = ['origin/main'] + ([collector] if collector else [])
        base = tuple(repo.run(['git', 'rev-parse', *base], self.config.repo).split())
        mine, keys = [], set()
        for b in branches:
            if (not b['ahead'] or b['name'] == 'main' or b['name'].startswith(('scratch/', 'merge/', 'work/pr-'))
                    or now - b['at'] > DAYS * 86400):
                continue
            try:
                key, (ids, found) = self.of(b, base)
            except subprocess.CalledProcessError:       # deleted since it was listed
                continue
            keys.add(key)
            if found:
                mine.append((b, ids, found))
        self.own = {k: v for k, v in self.own.items() if k in keys}
        out, asked = [], set()
        # A branch that another holds whole speaks through that one, which is in work if either is.
        mine = [(dict(b, tree=any(o.get('tree') for o, other, _ in mine if other <= ids)), found)
                for i, (b, ids, found) in enumerate(mine) if not any(
                    ids < other or ids == other and j < i for j, (_, other, _) in enumerate(mine) if j != i)]
        for (a, x), (b, y) in itertools.combinations(mine, 2):
            both = [w for w in x.keys() & y.keys() if x[w] - y[w] and y[w] - x[w]]
            if not both:
                continue
            asked.add(tuple(sorted((a['commit'], b['commit']))))
            stuck = self.merges(a['commit'], b['commit'])
            old = [z['name'] for z in (a, b) if self.superseded(z['commit'], base)]
            out.append({'branches': [a['name'], b['name']], 'at': max(a['at'], b['at']),
                        'stuck': stuck and [f for f in stuck if f in {w[0] for w in both}],
                        'tried': stuck is not None, 'live': a['tree'] and b['tree'] and not old,
                        'superseded': old,
                        'functions': [{'file': f, 'name': n} for f, n in sorted(both)]})
        self.done = {k: v for k, v in self.done.items() if k in keys}
        self.pairs = {k: v for k, v in self.pairs.items() if k in asked}
        out.sort(key=lambda c: (not c['live'], not c['stuck'], -c['at']))
        return {'pairs': out, 'looked': len(mine), 'since': collector or 'main', 'at': now}
