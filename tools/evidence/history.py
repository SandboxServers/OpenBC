"""What the builds were and what changed between them, from git. Reads only."""
import hashlib
import json
import os
import pickle
import re
import subprocess

import areas
import csource
import telemetry_off

NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)


class Git:
    def __init__(self, repo):
        self.repo = repo
        self._trees, self._blobs, self._commits, self._resolved = {}, {}, {}, {}

    def run(self, *args, data=None):
        return subprocess.run(['git', '-C', self.repo, *args], capture_output=True, check=True,
                              input=data, creationflags=NO_WINDOW).stdout

    def commit(self, word):
        """The full hash of what word names, or None."""
        if word not in self._resolved:
            try:
                self._resolved[word] = self.run('rev-parse', '--verify', '-q', word + '^{commit}').decode().strip()
            except subprocess.CalledProcessError:
                self._resolved[word] = None
        return self._resolved[word]

    def tree(self, commit):
        """{path: blob} of the code and data a build is made of."""
        if commit not in self._trees:
            out = self.run('ls-tree', '-r', '-z', commit, '--', 'src', 'include', 'data', 'manifests').decode()
            self._trees[commit] = {line.split('\t', 1)[1]: line.split()[2] for line in out.split('\0') if line}
        return self._trees[commit]

    def read(self, blobs):
        """{blob: bytes}, all in one call."""
        blobs = sorted(set(blobs))
        if not blobs:
            return {}
        out = self.run('cat-file', '--batch', data='\n'.join(blobs).encode() + b'\n')
        found, at = {}, 0
        for blob in blobs:
            end = out.index(b'\n', at)
            size = int(out[at:end].split()[2])
            found[blob] = out[end + 1:end + 1 + size]
            at = end + 2 + size
        return found

    def items(self, files):
        """{(kind, name): {(path, digest)}} of [(path, blob)], data files by their path."""
        code = [(p, b) for p, b in files if p.endswith(('.c', '.h'))]
        new = [k for k in code if k not in self._blobs]
        text = self.read(b for _, b in new)
        for path, blob in new:
            self._blobs[path, blob] = [
                (kind, name, hashlib.sha1(body.encode()).hexdigest())
                for kind, name, body in csource.items(text[blob].decode('utf-8', 'replace'))]
        found = {}
        for path, blob in code:
            for kind, name, digest in self._blobs[path, blob]:
                found.setdefault((kind, name), set()).add((path, digest))
        for path, blob in files:
            if not path.endswith(('.c', '.h')):
                found[('data', path)] = {(path, blob)}
        return found

    def changed(self, a, b):
        """What differs between two builds: {(kind, name): [paths]}; files can have functions
        of the same name. A body that only moved to
        another file is not a change, nor is a changed comment or layout."""
        was_at, now_at = self.tree(a), self.tree(b)
        differ = [p for p in was_at.keys() | now_at.keys() if was_at.get(p) != now_at.get(p)]
        old = self.items([(p, was_at[p]) for p in differ if p in was_at])
        new = self.items([(p, now_at[p]) for p in differ if p in now_at])
        found = {}
        for key in old.keys() | new.keys():
            was, now = old.get(key, set()), new.get(key, set())
            if sorted(d for _, d in was) != sorted(d for _, d in now):
                gone = {d for _, d in was} ^ {d for _, d in now}
                found[key] = sorted({p for p, d in was | now if d in gone} or {p for p, _ in now or was})
        return found

    def commits(self, a, b):
        """The commits b has and a lacks that touch what a build is made of, oldest first."""
        out = self.run('log', '--reverse', '--no-merges', '--format=%H%x09%cI%x09%s', f'{a}..{b}',
                       '--', 'src', 'include', 'data', 'manifests').decode('utf-8', 'replace')
        return [dict(zip(('commit', 'date', 'subject'), line.split('\t', 2))) for line in out.split('\n') if line]

    def touched(self, commit):
        """What one commit changed, against its parent."""
        if commit not in self._commits:
            parent = self.commit(commit + '^')
            self._commits[commit] = set(self.changed(parent, commit)) if parent else set()
        return self._commits[commit]


def users(git, commit):
    """{name of a macro, declaration or type: the areas of the functions that use it, also
    through other macros, declarations and types}."""
    tree = git.tree(commit)
    code = {p: b for p, b in tree.items() if p.endswith(('.c', '.h'))}
    text = git.read(code.values())
    bodies, others = [], []
    for path, blob in code.items():
        for kind, name, body in csource.items(text[blob].decode('utf-8', 'replace')):
            if kind == 'func':
                bodies.append((areas.of_function(name, path), body))
            else:
                others.append((name, set(re.findall(r'\w+', body))))
    cache = {}

    def of(name):
        if name not in cache:
            names = {name}
            while True:
                more = {other for other, words in others if other not in names and words & names}
                if not more:
                    break
                names |= more
            word = re.compile(r'\b(?:%s)\b' % '|'.join(map(re.escape, sorted(names))))
            cache[name] = sorted({a for found, body in bodies if found and word.search(body) for a in found})
        return cache[name]
    return of


def _own_code():
    """A digest of the code that decides what a change is: what was worked out by another
    version of it is worked out again."""
    mark = hashlib.sha1()
    for module in (areas, csource, telemetry_off):
        with open(module.__file__, 'rb') as f:
            mark.update(f.read())
    with open(__file__, 'rb') as f:
        mark.update(f.read())
    return mark.hexdigest()


class Changes:
    """What changed from one build to another, by area."""

    def __init__(self, git, state=None):
        self.git, self._done, self._users = git, {}, {}
        self.subjects = {}
        # a part that changed alike between many pairs of builds is held once: a copy for
        # each pair took gigabytes
        self._rows, self._used = {}, set()
        self.cache = os.path.join(state, 'changes-2.pickle') if state else None
        self.mark = _own_code()
        if self.cache:          # our own file, in our own folder
            try:
                with open(self.cache, 'rb') as f:
                    mark, done, subjects, touched = pickle.load(f)
                if mark == self.mark:
                    self._done, self.subjects, git._commits = done, subjects, touched
                    for found in done.values():
                        for r in found:
                            self._rows.setdefault((r['kind'], r['name'], r['path'], tuple(r['areas']),
                                                   r['direction'], tuple(r['commits'])), r)
            except (OSError, ValueError, EOFError, pickle.UnpicklingError):
                pass

    def keep(self):
        """Writes what was worked out; commits do not change."""
        if self.cache:
            os.makedirs(os.path.dirname(self.cache), exist_ok=True)
            # only the pairs this run asked for: main moves on, and the old pairs are not
            # asked again
            done = {pair: self._done[pair] for pair in self._used}
            with open(self.cache + '.new', 'wb') as f:
                pickle.dump((self.mark, done, self.subjects, self.git._commits), f)
            os.replace(self.cache + '.new', self.cache)
            old = os.path.join(os.path.dirname(self.cache), 'changes.pickle')
            if os.path.exists(old):     # the former cache, which kept every pair
                os.remove(old)

    def _row(self, kind, name, path, areas_hit, direction, commits):
        key = (kind, name, path, areas_hit, direction, commits)
        if key not in self._rows:
            self._rows[key] = {'kind': kind, 'name': name, 'path': path, 'areas': list(areas_hit),
                               'direction': direction, 'commits': list(commits)}
        return self._rows[key]

    def areas_of(self, key, path, target):
        kind, name = key
        if kind == 'data':
            return areas.of_data(path)
        if kind == 'func':
            return areas.of_function(name, path) or [areas.SHARED]
        of_file = areas.of_function(name, path)
        if of_file == [areas.NOTHING]:
            return of_file
        if target not in self._users:
            self._users[target] = users(self.git, target)
        # a constant or a type: whoever uses it; unused, it changes nothing
        return self._users[target](name) or [areas.NOTHING]

    def between(self, build, target):
        """[{kind, name, path, areas, direction, commits}]: every part that differs.
        direction 'new' is a change the target has and the build had not, 'missing' one the
        build had and the target has not."""
        self._used.add((build, target))
        if (build, target) not in self._done:
            changed = self.git.changed(build, target)
            ahead = self.git.commits(build, target)
            behind = self.git.commits(target, build)
            found = []
            for key, paths in sorted(changed.items()):
                new = [c for c in ahead if key in self.git.touched(c['commit'])]
                gone = [] if new else [c for c in behind if key in self.git.touched(c['commit'])]
                areas_hit = {a for p in paths for a in self.areas_of(key, p, target)}
                if len(areas_hit) > 1:
                    areas_hit.discard(areas.NOTHING)
                found.append(self._row(key[0], key[1], paths[-1], tuple(sorted(areas_hit)),
                                       'missing' if gone else 'new',
                                       tuple(c['commit'][:7] for c in new or gone)))
            self.subjects.update({c['commit'][:7]: c['subject'] for c in ahead + behind})
            self._done[build, target] = found
        return self._done[build, target]

    def on(self, build, target, judged, ships=None):
        """The changes that reach a verdict about the areas judged: (in those areas, in
        shared code). '*' judges everything."""
        found = self.between(build, target)
        judged = set(judged)
        if ships:       # the data of a ship nobody flew changes nothing that was seen
            found = [c for c in found if not (c['kind'] == 'data' and areas.ship_of(c['path'])
                                              and areas.ship_of(c['path']) not in ships)]
        hit = [c for c in found if c['areas'] != [areas.NOTHING]
               and (judged & set(c['areas']) or '*' in judged and c['areas'] != ['bot'])]
        shared = [c for c in found if areas.SHARED in c['areas'] and c not in hit]
        return hit, shared


class Builds:
    """Which commit a recorded openbc_build stands for. The label is free text a session
    gave, with the digest of the program: 'work/x, a3e0e1a', 'next2 8e8046c870f4'."""

    def __init__(self, git, labels=()):
        self.git, self.by_digest = git, {}
        for label in labels:
            self.learn(label)

    def words(self, label):
        # "before b143b03", "9270a89 or earlier": the build itself is not named
        if re.search(r'\b(?:before|after|until|since)\s+[0-9a-f]{7,40}\b|\b[0-9a-f]{7,40}\b[^,;]*\bor\s+(?:earlier|later)\b',
                     label or ''):
            return []
        return re.findall(r'\b[0-9a-f]{7,40}\b', label or '')

    def learn(self, label):
        """A label that names a commit and a program tells what the program was built from."""
        commits = [c for c in (self.git.commit(w) for w in self.words(label)) if c]
        for word in self.words(label):
            if len(word) == 12 and not self.git.commit(word) and len(commits) == 1:
                self.by_digest.setdefault(word, set()).add(commits[0])

    def resolve(self, label):
        """(commit or None, how it is known)."""
        commits = []
        for word in self.words(label):
            commit = self.git.commit(word)
            if commit and commit not in commits:
                commits.append(commit)
        if len(commits) == 1:
            return commits[0], 'named in the record'
        if commits:
            return None, 'the record names two commits'
        for word in self.words(label):
            known = self.by_digest.get(word, set())
            if len(known) == 1:
                return next(iter(known)), 'from another record with the same program'
            if known:
                return None, 'the same program is recorded under two commits'
        return None, 'the record names no commit' if label else 'no build recorded'


def recording(path):
    """run.json of a recording, or None."""
    try:
        with open(os.path.join(path, 'run.json'), encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return None
