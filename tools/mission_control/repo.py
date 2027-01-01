"""The code's way to main: branches with what is not pushed or in no pull request, and the
pull requests with what each still waits for. git is only read; gh only lists."""
import json
import os
import subprocess
import time

NO_WINDOW = 0x08000000 if os.name == 'nt' else 0
LOW = NO_WINDOW | getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0)


def run(args, cwd, timeout=60, **more):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=True, encoding='utf-8', errors='replace',
                          timeout=timeout, check=True, creationflags=LOW, **more).stdout


def known(commits, repo):
    """Those of these commits that are here."""
    commits = list(dict.fromkeys(commits))
    said = run(['git', 'cat-file', '--batch-check=%(objecttype)'], repo, input=''.join(f'{c}\n' for c in commits)).splitlines()
    return [c for c, kind in zip(commits, said) if kind == 'commit']


def own(heads, without, repo):
    """What each head holds that none of the others does (merges not counted): ([commits], {head: bits}), where bit n
    stands for the nth commit. One call of git for all of them, however many. Heads are whole ids; one that is not
    here is left out."""
    heads, without = known(heads, repo), known(without, repo)
    if not heads:
        return [], {}
    ids, bits = [], {}
    said = run(['git', 'rev-list', '--topo-order', '--parents', '--stdin'], repo,
               input=''.join(f'{h}\n' for h in heads) + ''.join(f'^{w}\n' for w in without))
    for line in reversed(said.splitlines()):                # a commit after its parents
        commit, *parents = line.split()
        held = 0
        for p in parents:
            held |= bits.get(p, 0)
        if len(parents) < 2:
            held |= 1 << len(ids)
            ids.append(commit)
        bits[commit] = held
    return ids, {h: bits.get(h, 0) for h in heads}


def waits_for(pr):
    """What an open pull request still waits for, in plain words."""
    out = []
    checks = pr.get('statusCheckRollup') or []
    running = sum(1 for c in checks if (c.get('status') or c.get('state') or '')
                  in ('QUEUED', 'IN_PROGRESS', 'PENDING', 'EXPECTED', 'WAITING'))
    failed = [c.get('name') or c.get('context') or '?' for c in checks
              if (c.get('conclusion') or c.get('state') or '')
              in ('FAILURE', 'ERROR', 'TIMED_OUT', 'CANCELLED', 'ACTION_REQUIRED')]
    if pr.get('isDraft'):
        out.append('still a draft')
    if failed:
        out.append(f'{len(failed)} failed: ' + ', '.join(failed[:3]))
    if running:
        out.append(f'{running} of {len(checks)} builds running')
    if pr.get('mergeable') == 'CONFLICTING':
        out.append('conflicts with main')
    if pr.get('reviewDecision') == 'CHANGES_REQUESTED':
        out.append('review asks for changes')
    return out, failed


def branch_rows(text):
    """for-each-ref lines: name, commit, its whole id, time, "ahead behind"."""
    out = []
    for line in text.splitlines():
        parts = line.split('\t')
        if len(parts) < 5 or not parts[4]:
            continue
        ahead, behind = (int(x) for x in parts[4].split())
        out.append({'name': parts[0], 'commit': parts[1], 'head': parts[2], 'at': int(parts[3]), 'ahead': ahead, 'behind': behind})
    return out


class Branches:
    """The branches of this PC. What git reckons for them is kept until one of them, or one of the server's, moves."""

    def __init__(self, config):
        self.repo, self.kept = config.repo, (None, [])

    def look(self):
        repo = self.repo
        refs = run(['git', 'for-each-ref', '--format=%(refname)%09%(objectname)', 'refs/heads', 'refs/remotes/origin'], repo)
        if refs != self.kept[0]:
            self.kept = (refs, self.reckon(dict(line.split('\t') for line in refs.splitlines())))
        local, trees, tree = [dict(b) for b in self.kept[1]], {}, None
        for line in run(['git', 'worktree', 'list', '--porcelain'], repo).splitlines():
            if line.startswith('worktree '):
                tree = line[9:]
            elif line.startswith('branch refs/heads/'):
                trees[line[18:]] = tree
        for b in local:
            b['tree'] = os.path.basename(trees[b['name']]) if b['name'] in trees else ''
        return {'local': local, 'trees': trees, 'main': run(['git', 'log', '-1', '--format=%h%x09%ct%x09%s',
                                                              'origin/main'], repo).strip().split('\t')}

    def reckon(self, refs):
        fmt = '--format=%(refname:short)%09%(objectname:short)%09%(objectname)%09%(committerdate:unix)%09%(ahead-behind:origin/main)'
        local = branch_rows(run(['git', 'for-each-ref', fmt, 'refs/heads'], self.repo))
        there = {name[20:]: commit for name, commit in refs.items() if name.startswith('refs/remotes/origin/')}
        # Commits (merges not counted) that this PC alone has: on no branch of the server, whatever its name there.
        mine = own([b['head'] for b in local], there.values(), self.repo)[1]
        for b in local:
            b['pushed'] = b['name'] in there
            b['unpushed'] = bin(mine.get(b['head'], 0)).count('1')
        return local


def look(config):
    return Branches(config).look()


def pulls(config):
    """All open pull requests and the newest closed ones, with the branches each open one holds."""
    repo = config.repo
    fields = 'number,title,state,headRefName,headRefOid,isDraft,reviewDecision,mergeable,statusCheckRollup,' \
             'updatedAt,mergedAt,url,latestReviews'
    # 200 is no limit we could reach: gh wants a number, and a dozen are open at most.
    listed = {}                 # all that are open, and some that no longer are
    for state, most in (('closed', '15'), ('open', '200')):
        for pr in json.loads(run(['gh', 'pr', 'list', '--state', state, '--limit', most, '--json', fields], repo)):
            listed[pr['number']] = pr
    out = []
    for _, pr in sorted(listed.items(), reverse=True):
        waits, failed = waits_for(pr) if pr['state'] == 'OPEN' else ([], [])
        holds = []
        if pr['state'] == 'OPEN':
            try:
                holds = [x for x in run(['git', 'for-each-ref', '--merged', pr['headRefOid'],
                                         '--no-merged', 'origin/main', '--format=%(refname:short)',
                                         'refs/heads'], repo).split()]
            except subprocess.CalledProcessError:
                pass                                        # its head has not been fetched
        out.append({'number': pr['number'], 'title': pr['title'], 'state': pr['state'].lower(),
                    'branch': pr['headRefName'], 'head': pr.get('headRefOid', ''), 'draft': pr.get('isDraft'), 'url': pr.get('url', ''),
                    'updated': pr.get('updatedAt'), 'merged': pr.get('mergedAt'), 'waits': waits,
                    'failed': failed, 'holds': holds,
                    'reviews': [{'who': (r.get('author') or {}).get('login', '?'), 'state': r.get('state', '')}
                                for r in pr.get('latestReviews') or []]})
    return {'pulls': out, 'at': time.time()}


def unshipped(config, branches, pulls_list, days=4):
    """Work of the last days that is neither in main nor in an open pull request. A branch whose
    commits another listed one holds too is named there ("in"), not on its own line."""
    heads = [p['head'] for p in pulls_list if p['state'] == 'open' and p.get('head')]
    merged = {p['branch'] for p in pulls_list if p['state'] == 'merged'}
    now = time.time()
    asked = [b for b in branches if b['ahead'] and b['name'] != 'main' and not b['name'].startswith('scratch/')
             and now - b['at'] <= days * 86400 and (b['unpushed'] or b['name'] not in merged)]
    if not asked:
        return []
    main = run(['git', 'rev-parse', 'origin/main'], config.repo).strip()
    mine, found = own([b['head'] for b in asked], [main, *heads], config.repo)[1], []
    for b in asked:
        ids = mine.get(b['head'], 0)
        if ids:
            # Never more unpushed than are listed: what a pull request holds is on the server.
            n = bin(ids).count('1')
            found.append((dict(b, commits=n, unpushed=min(b['unpushed'], n), holds=[]), ids))
    found.sort(key=lambda x: (-x[0]['commits'], -x[0]['at']))
    top = []
    for b, ids in found:
        home = next((t for t, have in top if not ids & ~have), None)
        if home:
            home['holds'].append(b['name'])
        else:
            top.append((b, ids))
    return sorted((b for b, _ in top), key=lambda b: -b['at'])
