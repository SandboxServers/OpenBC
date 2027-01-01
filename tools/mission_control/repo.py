"""The code's way to main: branches with what is not pushed or in no pull request, and the
pull requests with what each still waits for. git is only read; gh only lists."""
import json
import os
import re
import subprocess
import time

NO_WINDOW = 0x08000000 if os.name == 'nt' else 0


def run(args, cwd, timeout=60):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=True, encoding='utf-8', errors='replace',
                          timeout=timeout, check=True, creationflags=NO_WINDOW).stdout


def says(body):
    """What a pull request says it waits for, by its line "Waits for: ..."; '' where it has none. Anybody can
    write such a text: it is read line by line, without a pattern that long ones could keep busy."""
    found = []
    for line in (body or '').splitlines():
        head, colon, rest = line.strip(' \t>*_-').partition(':')
        what = rest.strip(' \t*_')
        if colon and head.rstrip(' \t*_').lower() == 'waits for' and what.rstrip('.! ').lower() not in ('', 'nobody', 'nothing', 'none', '-'):
            found.append(what)
    return '; '.join(found)


THREADS = ('query($owner:String!,$name:String!){repository(owner:$owner,name:$name){pullRequests(states:OPEN,first:100){nodes{'
           'number reviewThreads(first:100){nodes{isResolved}}}}}}')


def remarks(repo):
    """{pull request: its remarks that nobody has closed}; empty where GitHub does not tell."""
    try:
        said = json.loads(run(['gh', 'api', 'graphql', '-F', 'owner={owner}', '-F', 'name={repo}', '-f', 'query=' + THREADS], repo))
        return {p['number']: sum(not t['isResolved'] for t in p['reviewThreads']['nodes'])
                for p in said['data']['repository']['pullRequests']['nodes']}
    except (subprocess.SubprocessError, OSError, ValueError, KeyError, TypeError):
        return {}


def chained(pulls):
    """Each open one's "on", the open ones it names; "past", those it names that are open no more; and "holds_up",
    those that name it. The ones that hold up most come first."""
    is_open = {p['number'] for p in pulls if p['state'] == 'open'}
    for p in pulls:
        named = [int(n) for n in dict.fromkeys(re.findall(r'#(\d+)', p['says'])) if int(n) != p['number']]
        p['on'], p['past'] = [n for n in named if n in is_open], [n for n in named if n not in is_open]
    for p in pulls:
        p['holds_up'] = sorted(q['number'] for q in pulls if p['number'] in q['on'])
        p['says'] = p['says'][:200]                 # for the page; the numbers were read from all of it
    return sorted(pulls, key=lambda p: (p['state'] != 'open', -len(p['holds_up']), -p['number']))


def waits_for(pr, remarks=0):
    """What GitHub knows that an open pull request still waits for, in plain words."""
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
    if remarks:
        out.append(f'{remarks} remark{"" if remarks == 1 else "s"} not answered')
    if pr.get('baseRefName', 'main') != 'main':
        out.append(f'points at {pr["baseRefName"]}, not at main, so it gets no builds')
    return out, failed


def branch_rows(text, remote_tips):
    """for-each-ref lines: name, commit, time, "ahead behind"."""
    out = []
    for line in text.splitlines():
        parts = line.split('\t')
        if len(parts) < 4 or not parts[3]:
            continue
        ahead, behind = (int(x) for x in parts[3].split())
        out.append({'name': parts[0], 'commit': parts[1], 'at': int(parts[2]), 'ahead': ahead, 'behind': behind})
    return out


def look(config):
    repo = config.repo
    fmt = '--format=%(refname:short)%09%(objectname:short)%09%(committerdate:unix)%09%(ahead-behind:origin/main)'
    local = branch_rows(run(['git', 'for-each-ref', fmt, 'refs/heads'], repo), {})
    remote = {r['name'][7:]: r for r in
              branch_rows(run(['git', 'for-each-ref', fmt, 'refs/remotes/origin'], repo), {})
              if r['name'].startswith('origin/')}
    trees, tree = {}, None
    for line in run(['git', 'worktree', 'list', '--porcelain'], repo).splitlines():
        if line.startswith('worktree '):
            tree = line[9:]
        elif line.startswith('branch refs/heads/'):
            trees[line[18:]] = tree
    for b in local:
        there = remote.get(b['name'])
        b['tree'] = os.path.basename(trees[b['name']]) if b['name'] in trees else ''
        b['pushed'] = bool(there)
        # Commits (merges not counted, as below) that this PC alone has: on no branch of the server,
        # whatever its name there.
        if there and there['commit'] == b['commit']:
            b['unpushed'] = 0
        else:
            b['unpushed'] = int(run(['git', 'rev-list', '--count', '--no-merges', b['name'], '--not',
                                     '--remotes=origin'], repo))
    return {'local': local, 'trees': trees, 'main': run(['git', 'log', '-1', '--format=%h%x09%ct%x09%s',
                                                          'origin/main'], repo).strip().split('\t')}


def pulls(config):
    """All open pull requests and the newest closed ones, with the branches each open one holds."""
    repo = config.repo
    fields = 'number,title,state,headRefName,headRefOid,isDraft,reviewDecision,mergeable,statusCheckRollup,' \
             'createdAt,updatedAt,mergedAt,url,latestReviews,baseRefName,body'
    # 200 is no limit we could reach: gh wants a number, and a dozen are open at most.
    listed = {}                 # all that are open, and some that no longer are
    for state, most in (('closed', '15'), ('open', '200')):
        for pr in json.loads(run(['gh', 'pr', 'list', '--state', state, '--limit', most, '--json', fields], repo)):
            listed[pr['number']] = pr
    out, open_remarks = [], remarks(repo)
    for _, pr in sorted(listed.items(), reverse=True):
        waits, failed = waits_for(pr, open_remarks.get(pr['number'], 0)) if pr['state'] == 'OPEN' else ([], [])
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
                    'says': says(pr.get('body')) if pr['state'] == 'OPEN' else '', 'opened': pr.get('createdAt'),
                    'updated': pr.get('updatedAt'), 'merged': pr.get('mergedAt'), 'waits': waits,
                    'failed': failed, 'holds': holds,
                    'reviews': [{'who': (r.get('author') or {}).get('login', '?'), 'state': r.get('state', '')}
                                for r in pr.get('latestReviews') or []]})
    return {'pulls': chained(out), 'at': time.time()}


def unshipped(config, branches, pulls_list, days=4):
    """Work of the last days that is neither in main nor in an open pull request. A branch whose
    commits another listed one holds too is named there ("in"), not on its own line."""
    heads = [p['head'] for p in pulls_list if p['state'] == 'open' and p.get('head')]
    merged = {p['branch'] for p in pulls_list if p['state'] == 'merged'}
    def here(head):
        try:
            run(['git', 'cat-file', '-e', head + '^{commit}'], config.repo)
            return True
        except subprocess.CalledProcessError:
            return False                            # it has not been fetched

    heads = [h for h in heads if here(h)]
    now, found = time.time(), []
    for b in branches:
        if not b['ahead'] or b['name'] == 'main' or b['name'].startswith('scratch/') or now - b['at'] > days * 86400:
            continue
        if b['name'] in merged and not b['unpushed']:
            continue
        try:
            ids = run(['git', 'rev-list', '--no-merges', b['name'], '--not', 'origin/main', *heads],
                      config.repo).split()
        except subprocess.CalledProcessError:       # the branch was deleted since it was listed
            continue
        if ids:
            # Never more unpushed than are listed: what a pull request holds is on the server.
            found.append((dict(b, commits=len(ids), unpushed=min(b['unpushed'], len(ids)), holds=[]), set(ids)))
    found.sort(key=lambda x: (-len(x[1]), -x[0]['at']))
    top = []
    for b, ids in found:
        home = next((t for t, have in top if ids <= have), None)
        if home:
            home['holds'].append(b['name'])
        else:
            top.append((b, ids))
    return sorted((b for b, _ in top), key=lambda b: -b['at'])
