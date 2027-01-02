"""The long campaign sessions' scoreboard: counts what every session's logs tell. Reads only.

Finished sessions lie on this PC. Of those that fly, the server's log and the captains' own
are fetched with scp from the hosts the configuration names. Our server's log has every shot
and hit; the original has no such log, so of its sessions only ships and losses are known."""
import collections, contextlib, fnmatch, glob, io, json, os, re, subprocess, threading, time, zipfile

from .flights import modded, read_queue

SHIPS = {'BirdOfPrey': 'Bird of Prey', 'CardFreighter': 'Cardassian Freighter',
         'CardHybrid': 'Cardassian Hybrid', 'KessokHeavy': 'Kessok Heavy',
         'KessokLight': 'Kessok Light', 'Vorcha': "Vor'cha"}
LINE = re.compile(r'\[(\d+):(\d\d):(\d\d)\.\d+\] \[[^\]]*\] \[(\w+)\] (.*)')
HIT = re.compile(r'torpedo hit: (.+?) -> (.+), ([\d.]+) dmg')
KILL = re.compile(r'(.+?) destroyed (?:by (\w+) from (.+)|(.*))')
NAME = re.compile(r'slot=(\d+) player name: (.+)')
SHIP = re.compile(r'slot=(\d+) ship initialized: (\w+)')
JOINING = re.compile(r'(.+): joining')         # in the captains' log
GONE = re.compile(r'Player removed: \S+ \(slot (\d+)\)')
FLIES = re.compile(r'(\S+): ([A-Z]\w+) 0x\w+ at .*player (\d+)')
LOST = re.compile(r'(\S+): destroyed by player (\d+)')
nice = lambda s: SHIPS.get(s, s)
in_a = lambda s: ('in an ' if nice(s)[0] in 'AEIOU' else 'in a ') + nice(s)


class Logs:
    """A session's logs, loose in its folder or, once it has ended, in its records.zip
    (tools/campaign_session.py packs them and removes the loose ones). Loose ones go first:
    beside them an archive is unfinished."""

    def __init__(self, folder, pattern):
        self.zip, self.names = None, sorted(glob.glob(os.path.join(glob.escape(folder), pattern)))
        self.mark = (folder, len(self.names), sum(os.path.getsize(f) for f in self.names))
        if self.names:
            return
        path = os.path.join(folder, 'records.zip')
        try:
            with zipfile.ZipFile(path) as z:
                self.names = sorted(x for x in z.namelist() if fnmatch.fnmatch(x, pattern))
            self.zip, self.mark = path, (path, len(self.names), os.path.getsize(path))
        except (OSError, zipfile.BadZipFile):
            pass

    @contextlib.contextmanager
    def open(self, name):
        if not self.zip:
            with open(name, encoding='utf-8', errors='replace') as f:
                yield f
            return
        with zipfile.ZipFile(self.zip) as z, z.open(name) as f:
            yield io.TextIOWrapper(f, encoding='utf-8', errors='replace')


def lines(logs, name):
    with logs.open(name) as f:
        for l in f:
            m = LINE.match(l)
            if m:
                yield int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]), m[4], m[5]


def blank():
    return {'torpedoes': 0, 'bolts': 0, 'hits': 0, 'damage': 0.0, 'phasers': 0, 'tractors': 0,
            'flights': 0, 'losses': 0, 'rounds': 0, 'joins': 0}


def by_server_log(logs):
    """What our server's log tells."""
    n, slot, fly, feed, best = blank(), {}, {}, collections.deque(maxlen=5), {}
    who = collections.defaultdict(lambda: {'kills': 0, 'losses': 0, 'shots': 0, 'hits': 0, 'damage': 0.0})
    ship = collections.defaultdict(lambda: {'flights': 0, 'kills': 0, 'losses': 0, 'shots': 0, 'hits': 0, 'damage': 0.0})
    weapon = collections.Counter()
    minute = collections.Counter()

    def top(kind, value, text):
        if value > best.get(kind, (0, ''))[0]:
            best[kind] = (value, text)

    def over(name, t):                      # that ship's life has ended
        if name in fly:
            cls, since, kills = fly.pop(name)
            who[name]                       # so that every name told is a name known
            top('life', t - since, f'{name} {in_a(cls)}')
    t = 0
    for t, part, s in lines(logs, logs.names[0]):
        cls = lambda p: fly[p][0] if p in fly else None
        if part == 'combat':
            m = HIT.match(s)
            if m:
                a, b, dmg = m[1], m[2], float(m[3])
                n['hits'] += 1; n['damage'] += dmg
                who[a]['hits'] += 1; who[a]['damage'] += dmg
                if cls(a):
                    ship[cls(a)]['hits'] += 1; ship[cls(a)]['damage'] += dmg
                top('hit', dmg, f'{a}{" " + in_a(cls(a)) if cls(a) else ""} on {b}')
                continue
            m = KILL.match(s)
            if m:
                b, how, a = m[1], m[2] or m[4], m[3]
                n['losses'] += 1; who[b]['losses'] += 1; minute[t // 60] += 1
                bc, ac = cls(b), cls(a) if a else None
                if bc:
                    ship[bc]['losses'] += 1
                weapon[{'torpedo': 'torpedoes and bolts'}.get(how, how) if a else 'collisions and others'] += 1
                if a and a != b:
                    who[a]['kills'] += 1
                    if ac:
                        ship[ac]['kills'] += 1; fly[a][2] += 1
                        top('streak', fly[a][2], f'{a} {in_a(ac)}')
                feed.append({'t': t, 'by': a, 'by_ship': ac and nice(ac), 'lost': b,
                             'lost_ship': bc and nice(bc), 'how': how})
                over(b, t)
            elif 'fired torpedo' in s or 'fired pulse' in s:
                a = s.partition(' fired ')[0]
                n['torpedoes' if 'torpedo' in s else 'bolts'] += 1
                who[a]['shots'] += 1
                if cls(a):
                    ship[cls(a)]['shots'] += 1
            elif 'holds phasers' in s: n['phasers'] += 1
            elif 'holds a tractor' in s: n['tractors'] += 1
            continue
        m = NAME.match(s)
        if m:
            slot[m[1]] = m[2]; n['joins'] += 1; continue
        m = SHIP.match(s)
        if m:
            p = slot.get(m[1], '?'); over(p, t); fly[p] = [m[2], t, 0]
            n['flights'] += 1; ship[m[2]]['flights'] += 1; who[p]; continue
        m = GONE.match(s)
        if m:
            over(slot.pop(m[1], '?'), t)
        elif s.startswith('Next round'):
            n['rounds'] += 1
    for p in list(fly):
        over(p, t)
    if minute:
        k, v = minute.most_common(1)[0]
        best['minute'] = (v, f'{k // 60} h {k % 60} min into the session')
    return {'n': n, 'who': who, 'ship': ship, 'weapon': weapon, 'best': best, 'feed': list(feed), 'shots': True}


def by_captains(logs):
    """What the captains' own logs tell of a session on the original server. They name the
    killer by the number of its connection, which nobody there can turn into a name."""
    n, best = blank(), {}
    who = collections.defaultdict(lambda: {'kills': 0, 'losses': 0})
    ship = collections.defaultdict(lambda: {'flights': 0, 'losses': 0})
    for name in logs.names:
        n['joins'] += 1; cls = since = None
        for t, _, s in lines(logs, name):
            m = FLIES.match(s)
            if m:
                cls, since = m[2], t
                n['flights'] += 1; ship[cls]['flights'] += 1; continue
            m = LOST.match(s)
            if m:
                n['losses'] += 1; who[m[1]]['losses'] += 1
                if cls:
                    ship[cls]['losses'] += 1
                    if t - since > best.get('life', (0, ''))[0]:
                        best['life'] = (t - since, f'{m[1]} {in_a(cls)}')
                    cls = None
    return {'n': n, 'who': who, 'ship': ship, 'weapon': {}, 'best': best, 'feed': [], 'shots': False}


OURS = re.compile(r'(?:Cap|Watcher|Second)\d*|Dedicated Server|Starbase')      # what campaign_session.py and long_run.py call them


def unnamed(count, ours=OURS.fullmatch):
    """What a session counted, with every name that is none of ours as Player 1, Player 2."""
    people = [n for n in count.get('who', {}) if not ours(n)]
    if not people:
        return count
    as_ = {n: f'Player {i + 1}' for i, n in enumerate(people)}
    find = re.compile(r'(?<!\S)(?:' + '|'.join(re.escape(n) for n in sorted(people, key=len, reverse=True)) + r')(?!\S)')
    say = lambda s: as_.get(s) or find.sub(lambda m: as_[m[0]], s) if isinstance(s, str) else s
    return dict(count, who={as_.get(n, n): v for n, v in count['who'].items()},
                best={k: (v[0], say(v[1])) for k, v in count['best'].items()},
                feed=[dict(f, by=say(f['by']), lost=say(f['lost'])) for f in count['feed']])


def server_end(info):
    """How the server of a finished session did, by the session's own record: 'lasted' the
    planned time, 'round' (the round was over before), 'stopped' by us, 'nobody' could join
    any more, 'ended' by itself; None where the record does not say."""
    why, cut = str(info.get('ended') or ''), info.get('cut off by us')
    if why.startswith('the server ended') and not cut:
        return 'ended'
    if 'joins failed' in why and not cut:
        return 'nobody'
    if cut or why.startswith('stop is there'):
        return 'stopped'
    if 'the round is over' in why:
        return 'round'
    return 'lasted' if why == 'the hours are up' else None


def games_end(info):
    """What became of the watching games: how often one was lost, and how many left a crash
    report; None without a record that counts them."""
    counts = info.get('counts')
    if not isinstance(counts, dict) or 'watcher lost' not in counts:
        return None
    said = [str(f) for f in info.get('findings') or []]
    return {'lost': int(counts['watcher lost'] or 0) + int(counts.get('second lost') or 0),
            'reports': sum(f in said for f in ("the client's game left a crash report", "the second's game left a crash report"))}


GAME_LOG = re.compile(r'(watcher|second)(\d*)\.log')
SILENT = 60         # seconds without a word from the server after which a game is no longer in the match
ENOUGH = 10         # hours on board from which on a build says something


def aboard(rows):
    """(from, until, last line) of one original game, from its own log: from when it flew a ship of its own to
    the last word it got from the server. While it still chooses one it tells of the others' ships, so those
    say nothing; and a game the server has dropped flies on by itself, so its last line is no sign of life.
    None for what never came."""
    first = until = end = None
    for row in rows:
        cells = row.rstrip('\r\n').split('\t', 4)
        try:
            at, what = float(cells[1]), cells[2]
        except (IndexError, ValueError):            # cut off where the game died
            continue
        end = at
        if first is None and what == 'state' and cells[3:4] == ['flying']:
            first = at
        elif what == 'message':
            until = at
    return first, until, end


def lives(info, logs):
    """What became of the original games in a session: the seconds each was on board, how many were lost, and how
    many never got a ship. One watches to the end, another comes and goes. None where the records do not tell.
    A newer record names each lost game. Where we cut a session off, the last line of any game is its end, and
    being there until then is no loss."""
    counts, over = info.get('counts') or {}, (info.get('began') or 0) + (info.get('flown seconds') or 0)
    names = [n for n in logs.names if GAME_LOG.fullmatch(os.path.basename(n))]
    if not names or not info.get('began') or not info.get('flown seconds') or info.get('speed', 1) != 1:
        return None
    listed = info.get('lost')
    listed = {str(x.get('log')) for x in listed if isinstance(x, dict)} if isinstance(listed, list) else None
    out, lost, silent, never, told = [], 0, 0, 0, {}
    noted = int(counts.get('second lost') or 0) if listed is None else 0
    number = {n: int(m[2] or 1) for n in names for m in [GAME_LOG.fullmatch(os.path.basename(n))] if m[1] == 'watcher'}
    # The next one comes only when one is lost, so all but the last were; whether that was, too, the count or its silence tells.
    gone = max([int(counts.get('watcher lost') or 0)] + [i - 1 for i in number.values()])
    for name in names:
        with logs.open(name) as f:
            told[name] = aboard(f)
    if info.get('cut off by us'):
        over = min(over, max((end for *_, end in told.values() if end), default=over))
    for name, (first, until, end) in told.items():
        going = end is not None and over - end < 5  # it ran to the end of the session, so the session noted no loss of it
        if first is None:
            never += 1
            if name not in number and noted and until and end - until > SILENT and not going:
                noted -= 1                          # the one noted there never had a ship
            continue
        if until is None:                           # it flew, and its log holds no word of any server: nothing to measure by
            return None
        until = max(until, first)                   # not a word after it had its ship: no time on board, but a game all the same
        out.append(until - first)
        if listed is not None and os.path.basename(name) in listed:
            lost += 1
        elif name in number:
            lost += number[name] <= gone or over - until > SILENT           # it is there to stay
        elif end - until > SILENT:
            if going or listed is not None:
                lost += 1
            else:
                silent += 1
    # The other one leaves on purpose too. An older record only counts those whose game ended by itself: the ones
    # that fell silent before the end are among them, where it noticed.
    return {'aboard': out, 'lost': lost + max(silent, noted), 'never': never}


def clients(sessions):
    """How long an original game lasts on our server: the longest ever, and all on the newest build that has flown enough."""
    ours = [s for s in sessions if s['server'] == 'ours' and not s['up']]
    told, builds = [s for s in ours if s.get('lives')], {}
    for s in told:
        builds.setdefault(s['build'], []).append(s)
    hours = {b: sum(sum(s['lives']['aboard']) for s in of) / 3600 for b, of in builds.items()}
    enough = [b for b in builds if hours[b] >= ENOUGH]
    if not enough:
        return None
    build = max(enough, key=lambda b: max(s['started'] for s in builds[b]))
    of = builds[build]
    return {'longest': max(t for s in told for t in s['lives']['aboard']), 'build': build, 'last': max(s['started'] for s in of),
            'seconds': 3600 * hours[build], 'lost': sum(s['lives']['lost'] for s in of), 'never': sum(s['lives']['never'] for s in of),
            'unknown': sum(s['build'] == build for s in ours) - len(of)}


class Games:
    """The public games: NAME.log of the server and NAME-bots.log of the captains, in a folder
    that holds nothing else. Which names are captains is said by their own log alone."""

    def __init__(self, folder):
        self.folder, self.seen = folder, {}

    def look(self):
        if not self.folder:
            return None
        out = []
        for path in glob.glob(os.path.join(glob.escape(self.folder), '*.log')):
            name = os.path.basename(path)[:-4]
            if name.endswith('-bots'):
                continue
            logs, bots = Logs(self.folder, glob.escape(name) + '.log'), Logs(self.folder, glob.escape(name) + '-bots.log')
            mark = (logs.mark, bots.mark)
            if self.seen.get(name, (None,))[0] != mark:
                captains = sorted({m[1] for b in bots.names for _, part, s in lines(bots, b) if part == 'bot' for m in [JOINING.fullmatch(s)] if m})
                long = max((t for t, _, _ in lines(logs, logs.names[0])), default=0)
                self.seen[name] = (mark, {'count': by_server_log(logs), 'captains': captains, 'long': long})
            wrote = os.path.getmtime(path)
            got = self.seen[name][1]
            out.append(dict(got, id=name, started=wrote - got['long'], ended=wrote, live=time.time() - wrote < 120))
        return {'games': sorted(out, key=lambda g: -g['started'])[:10]}

    @staticmethod
    def public(got):
        """Without the names of people. The file's name goes too: whoever made it may have put one in."""
        return {'games': [dict(g, id=str(i), count=unnamed(g['count'], {*g['captains'], 'Dedicated Server'}.__contains__)) for i, g in enumerate(got['games'])]}


class Scoreboard:
    def __init__(self, config):
        self.config = config
        self.got = {}                   # when each flying session's logs were last fetched
        self.seen = {}
        self.lives = {}                 # what a finished session's folder told of its games

    def fetch(self, host, ident):
        """Where a flying session's logs can be read now."""
        ssh, root = self.config.campaign_hosts[host]
        if not ssh:
            return f'{root}/{ident}/try1'
        to = f'{self.config.campaign_live}/{ident}'
        os.makedirs(to, exist_ok=True)
        scp = self.config.scp
        done = subprocess.run([scp, '-q', '-C', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-o', 'LogLevel=ERROR',
                               f'{ssh}:{root}/{ident}/try1/server.lo*', f'{ssh}:{root}/{ident}/try1/seat*.out', to + '/'],
                              stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=50,
                              creationflags=0x08000000 if os.name == 'nt' else 0,
                              env={**os.environ, 'HOME': os.path.expanduser('~'),
                                   'PATH': os.path.dirname(scp) + os.pathsep + os.environ.get('PATH', '')})
        if done.returncode == 0:
            self.got[ident] = time.time()
        return to

    def count(self, ident, folder, server):
        logs = Logs(folder, 'server.log' if server == 'ours' else 'seat*.out')
        if not logs.names:
            return None
        if self.seen.get(ident, (None,))[0] != logs.mark:
            self.seen[ident] = (logs.mark, (by_server_log if server == 'ours' else by_captains)(logs))
        return self.seen[ident][1]

    def lived(self, home, info):
        logs = Logs(home, '*.log')
        if self.lives.get(home, (None,))[0] != logs.mark:
            try:
                self.lives[home] = (logs.mark, lives(info, logs))
            except (OSError, zipfile.BadZipFile):   # being packed at this moment
                return None
        return self.lives[home][1]

    def sessions(self):
        q = read_queue(self.config.farm)
        if q is None:       # being written: the board keeps what it had, an empty list would say there was none
            raise OSError('the queue cannot be read')
        for ident, r in q.items():
            if r['job'].get('runner') == 'campaign' and r['worker'] in self.config.campaign_hosts \
                    and not modded(job={'mod': r['job'].get('mod') or r.get('mod'), 'owner': r.get('owner')}):
                yield ident, r

    def look(self):
        """None if no hosts are named: then there is no scoreboard."""
        if not self.config.campaign_hosts or not self.config.farm:
            return None
        now, out, live = time.time(), [], []
        todo = list(self.sessions())
        flying = [(i, r) for i, r in todo if r['state'] == 'leased']
        where = {}

        def get(i, r):
            try: where[i] = self.fetch(r['worker'], i)
            except Exception: where[i] = f'{self.config.campaign_live}/{i}'
        ts = [threading.Thread(target=get, args=x) for x in flying]
        [t.start() for t in ts]; [t.join(60) for t in ts]
        with open(os.path.join(self.config.farm, 'status.json'), encoding='utf-8') as f:
            told = {}
            for j in json.load(f).get('jobs', []):
                if isinstance(j, dict) and j.get('id'): told[j['id']] = j
        for ident, r in todo:
            said = {**(r.get('live') or {}), **((told.get(ident) or {}).get('live') or {})}
            up, kept = r['state'] == 'leased', r.get('folders') or []
            # Where the scheduler put its recording: a second try has a folder of its own.
            home = kept[-1] if kept else f"{r['out']}/{r['name']}"
            info = {}
            try:
                if not (up and kept):       # that would be an earlier try's
                    with open(home + '/session.json', encoding='utf-8') as f: info = json.load(f)
            except (OSError, ValueError): pass
            folder = where.get(ident) if up else home
            server = info.get('server') or said.get('server')
            number_of = lambda v: v if isinstance(v, (int, float)) else None
            if server not in ('ours', 'original'):      # only our server keeps such a log
                server = 'ours' if folder and Logs(folder, 'server.log').names else 'original' if folder and Logs(folder, 'seat*.out').names else None
            c = self.count(ident, folder, server) if folder and server else None        # None: it has told nothing yet
            out.append({'id': ident, 'host': r['worker'], 'number': number_of(r['job'].get('session')), 'server': server, 'asked': r['job'].get('server'),
                        'hours': number_of(info.get('hours') or said.get('hours')), 'up': up, 'started': r['started'], 'ended': r.get('ended'),
                        'flown': (now - r['started']) if up else info.get('flown seconds') or max(0, (r.get('ended') or 0) - r['started']),
                        'server_end': None if up else server_end(info), 'games': None if up else games_end(info),
                        'build': r['job'].get('build') or '', 'lives': None if up or not info else self.lived(home, info),
                        'rc': r.get('rc'), 'note': r.get('note') or '', 'findings': len(info.get('findings') or []) or number_of(said.get('findings')) or 0, 'count': c,
                        'age': None if not up else 0 if not self.config.campaign_hosts[r['worker']][0] else max(0.0, now - self.got[ident]) if ident in self.got else -1})
        told = clients(out)
        for s in out:
            s.pop('lives')
        return {'now': now, 'clients': told, 'sessions': sorted(out, key=lambda s: -s['started'])}
