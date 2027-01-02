"""Test fights: who flies, what waits, what ended, why a slot is empty. From the running
processes, the shared slot files, the recordings and the scheduler's status file."""
import glob
import json
import os
import re
import statistics
import threading
import time

from . import asked, outcomes, procs

WORKER = re.compile(r'\bfarm\.py"?\s+(?:work|local)\b')
JOB = re.compile(r'^(\w+):(\w+):(stock|ours)(?::(\w+))?$')
GAMES = ('stbc.exe', 'openbc-server.exe', 'openbc-bot.exe', 'openbc-client.exe')
STATES = {'queued': 'wait', 'leased': 'run', 'done': 'done', 'failed': 'bad'}
# The scheduler calls everything "failed" that did not end well. Its note says which of these it was, and why, in
# words of our own: the note itself may name places on a computer. The first that fits counts.
ENDINGS = [(re.compile(pattern, re.I), how, why) for pattern, how, why in (
    (r'cancelled$', 'off', 'called off'),
    (r'refused: its pilot', 'refused', 'its pilot isn’t the one the comparisons use'),
    (r'refused: the tools have', 'refused', 'the machine’s tools don’t have that scene, or another version of it'),
    (r'refused:', 'refused', 'as it was handed in'),
    (r'broken off: it was told to end', 'cut', 'told to end'),
    (r'broken off: the worker was (?:restarted|stopped)', 'cut', 'the program that flies them was restarted or stopped'),
    (r'broken off: less than .* free', 'cut', 'the drive was nearly full'),
    (r'.* was not heard from$', 'cut', 'its machine was not heard from'),
    (r'broken off: the server ended', 'bad', 'the server ended by itself'),
    (r'broken off: \d+ joins failed', 'bad', 'many joins failed one after another'),
    (r'machine too slow', 'bad', 'the machine was too slow for it'),
    (r'ended after too long', 'bad', 'it took too long'),
    (r'broken off:|\w*Error:', 'bad', 'a fault of the lab’s own'))]


# What a machine may say of a job it has. Only "flying" means that its game runs; the seconds after which one is stuck there.
STAGES = {'flying': None, 'packing': 1800, 'waiting': 1800, 'sending': 7200, 'held': 0}


def stage_of(j):
    """The stage its machine tells of a job, None where it tells none: an older worker, or a word unknown here."""
    s = j.get('stage') if j.get('state') == 'leased' else None
    return s if isinstance(s, dict) and s.get('stage') in STAGES else None


def landed(j):
    """Its game has ended, and its recording is not here yet: to the scheduler it is one with those that fly."""
    s = stage_of(j)
    return bool(s) and s['stage'] != 'flying'


def way_home(j, now):
    """Where the recording of an ended flight is: the stage, for how long, how much was sent, and whether it is stuck there."""
    s = stage_of(j)
    since = s.get('since') if isinstance(s.get('since'), (int, float)) else None
    size, sent = s.get('bytes'), s.get('sent')
    part = min(1, sent / size) if isinstance(size, (int, float)) and isinstance(sent, (int, float)) and size > 0 else None
    return {'stage': s['stage'], 'here': None if since is None else max(0, now - since), 'part': part,
            'stuck': s['stage'] == 'held' or since is not None and now - since > STAGES[s['stage']]}


def option(cmd, name):
    m = re.search(name + r' (?:"([^"]+)"|(\S+))', cmd)
    return (m.group(1) or m.group(2)) if m else ''


def read_json(path, default=None):
    try:
        with open(path, encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return default


def read_text(path, default=''):
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return f.read()
    except OSError:
        return default


def number(path, default=0):
    try:
        return int(read_text(path))
    except ValueError:
        return default


def began(folder):
    """When a recording's folder was made, None where Python is not told, as on Linux: the
    files in it are written to until the end, so none of them says when it began."""
    s = os.stat(folder)
    return getattr(s, 'st_birthtime', s.st_ctime if os.name == 'nt' else None)


MODDED = re.compile(r'(?:^|[/\\])OBC-wt-modded(?:[/\\]|$)|[/\\]openbc[/\\]modded[/\\]', re.I)


def modded(folder='', job=None):
    """Whether a fight was flown with a mod. Those say nothing about the stock game: by the "mod" its
    record names, whose it is, or where its recording lies."""
    return bool(job and (job.get('mod') or (job.get('owner') or '').lower() == 'modded') or MODDED.search(folder or ''))


def says_mod(folder):
    """Whether the recording's own run.json tells of a mod: by name, or by game files that are not the stock
    ones. One without that file says nothing."""
    import mods     # the lab's, in tools/; here, since the page for everybody has no recordings and goes without it
    run = read_json(os.path.join(folder, 'run.json'))
    return bool(isinstance(run, dict) and mods.modded(run))


class Recordings:
    """Every fight that has ended: folder -> (end, seconds or None, failed, flown with a mod)."""

    def __init__(self, config):
        self.config, self.ends, self.told = config, {}, {}

    def look(self):
        now, told = {}, {}
        for pattern in ('OBC-wt-*/build-win/fights-*/*/console.txt', 'OBC-wt-*/build-win/fights-*/*/*/console.txt'):
            for f in glob.glob(os.path.join(self.config.trees, pattern)):
                d = os.path.dirname(f).replace('\\', '/')
                try:
                    end = os.path.getmtime(f)
                    try:                                # it may be written to after the end
                        told[d] = os.path.getmtime(os.path.join(d, 'run.json'))
                    except OSError:
                        told[d] = None
                    if d in self.ends and self.ends[d][0] == end and self.told.get(d) == told[d]:
                        now[d] = self.ends[d]
                        continue
                    text = read_text(f)
                    start = began(d)
                    now[d] = (end, None if start is None else max(0.0, end - start), 'Traceback' in text or 'Error:' in text, modded(d) or says_mod(d))
                except OSError:
                    pass
        self.ends, self.told = now, told
        return now


PLAIN = 30          # minutes a job of the farm may take when nobody says otherwise


def bounds(usual, minutes=None, general=None):
    """How long a flight is meant to take, and after how long it is far too long. usual: such flights'
    median, None without any on record; then general, that of all flights, stands in. minutes: what its job may take, which says something only
    where somebody asked for more than every job gets."""
    asked = 60 * minutes if isinstance(minutes, (int, float)) and minutes > PLAIN else 0
    return {'typical': usual or asked or general, 'limit': max(3 * (usual or general or 0), 600, asked), 'asked': asked}


def typical(ends):
    """(scene, server) -> the median time of the last nine such fights."""
    t = {}
    for d, (end, sec, bad, mod) in ends.items():
        m = re.match(r'[A-Za-z_]*\d+[a-z]*-([a-z0-9]+)-(stock|ours)\b', os.path.basename(d))
        if m and not mod and not bad and sec is not None and 15 < sec < 3600:
            t.setdefault(m.groups(), []).append((end, sec))
    return {k: statistics.median(s for _, s in sorted(v)[-9:]) for k, v in t.items()}


def rates(ended, now, hours=24):
    """Fights ended per hour, the oldest hour first: [[good, broken], ...]."""
    out = [[0, 0] for _ in range(hours)]
    for end, bad in ended:
        i = int((now - end) // 3600)
        if 0 <= i < hours:
            out[hours - 1 - i][1 if bad else 0] += 1
    return out


def kind_of(draw, speed):
    """drawn, headless or accelerated; '' where nobody said whether it was drawn."""
    if speed and str(speed) != '1':
        return 'accelerated'
    return '' if draw is None else 'drawn' if draw else 'headless'


def server_of(job):
    """The server that really ran. A campaign's job always asks for 'ours', and the session itself then draws which it
    starts; what it reports is what ran."""
    said = (job.get('live') or {}).get('server')
    return said if said in ('ours', 'original') else job.get('server')


def ending(job):
    """-> (how, why) of a job that is over: done; bad: it flew and failed; cut: interrupted from outside; refused:
    never flown, for how it was handed in; off: called off. None for one that is not over."""
    if job.get('state') != 'failed':
        return ('done', '') if job.get('state') == 'done' else None
    note = str(job.get('note') or '')
    for pattern, how, why in ENDINGS:
        if pattern.match(note):
            return how, why
    if job.get('rc') == 4:
        return 'bad', 'a game hung'
    return 'bad', f'the lab’s program ended with code {job["rc"]}' if isinstance(job.get('rc'), int) else 'no reason on record'


def endings(jobs, now):
    """Of the last 24 hours, campaign sessions too: {how: number} and [how, why, number], most first. One refused when
    it was handed in has no end, and counts from then."""
    count, why = dict.fromkeys(('done', 'bad', 'cut', 'refused', 'off'), 0), {}
    for j in jobs:
        end = ending(j)
        if end and now - (j.get('ended') or j.get('submitted') or 0) < 86400:
            count[end[0]] += 1
            if end[1]:
                why[end] = why.get(end, 0) + 1
    return {'count': count, 'why': [[*k, n] for k, n in sorted(why.items(), key=lambda x: (list(count).index(x[0][0]), -x[1]))]}


def ended_jobs(jobs):
    """The scheduler's fights that were flown to their end, good or bad. One called off, refused or interrupted says
    nothing about the game, and a campaign session is no fight."""
    return [j for j in jobs if j.get('ended') and j.get('runner') != 'campaign' and (ending(j) or ('bad',))[0] in ('done', 'bad')]


KNOWN, KNOWN_LOCK = {}, threading.Lock()


def place(folder):
    return os.path.normcase(os.path.normpath(folder))


def read_queue(farm):
    """The scheduler's queue: queue.json, and what is settled in ended.jsonl (tools/farm/wire.py,
    which the copy of mission control that serves the public page does not have). None if the queue
    cannot be read. queue.json first: a job leaves it only once it is in the archive."""
    queue = read_json(os.path.join(farm, 'queue.json'))
    if not isinstance(queue, dict):
        return None
    settled = {}
    try:
        with open(os.path.join(farm, 'ended.jsonl'), 'rb') as f:
            for line in f:
                try:
                    ident, text = line.decode('utf-8').split('\t', 1)
                    settled[ident] = json.loads(text)
                except (ValueError, UnicodeDecodeError):
                    continue
    except FileNotFoundError:
        pass
    return {**settled, **queue}


def folders_of(farm, jobs):
    """Where the scheduler put the recordings of these jobs, as its queue said when drawn() last read it."""
    with KNOWN_LOCK:
        folders = KNOWN.get(farm, {}).get('folders', {})
        return {place(f) for j in jobs for f in folders.get(j['id'], ())}


def folders_as_told(farm, job):
    """The same of one job, in the order of its tries."""
    with KNOWN_LOCK:
        return list(KNOWN.get(farm, {}).get('folders', {}).get(job['id'], ()))


def minutes_of(farm):
    """id -> how many minutes its job may take, as drawn() last read it."""
    with KNOWN_LOCK:
        return dict(KNOWN.get(farm, {}).get('minutes', {}))


def drawn(farm, jobs):
    """id -> whether the fight is drawn. status.json does not say it, the scheduler's queue does. The
    scheduler may change its mind while a fight is queued, so what is kept of one holds only from its
    start on. The queue is large: it is read for a start or an end not seen before, and else twice a minute."""
    with KNOWN_LOCK:
        kept = KNOWN.setdefault(farm, {'at': 0, 'settled': {}, 'draws': {}, 'folders': {}, 'minutes': {}, 'ended': set()})
        settled, now = kept['settled'], time.time()
        new = [j for j in jobs if j.get('state') != 'queued' and settled.get(j['id'], ('',))[0] != j.get('started')]
        ended = {j['id'] for j in jobs if j.get('ended')}
        if new or ended - kept['ended'] or now - kept['at'] > 30:
            queue = read_queue(farm)
            if isinstance(queue, dict):
                kept['at'], draws, still = now, {}, {}
                for j in jobs:
                    record = queue.get(j['id']) or {}
                    begun = j.get('state') != 'queued'
                    if begun and settled.get(j['id'], ('',))[0] == j.get('started'):
                        still[j['id']] = settled[j['id']]
                        draws[j['id']] = still[j['id']][1]
                        continue
                    draws[j['id']] = (record.get('job') or {}).get('draw')
                    if begun and record.get('state') != 'queued':       # else the file is from before the start
                        still[j['id']] = (j.get('started'), draws[j['id']])
                kept['settled'], kept['draws'] = still, draws
                said = {j['id']: queue[j['id']] for j in jobs if j['id'] in queue}
                kept['folders'] = {i: r['folders'] for i, r in said.items() if r.get('folders')}
                kept['minutes'] = {i: (r.get('job') or {}).get('minutes') for i, r in said.items()}
                kept['ended'] = {i for i, r in said.items() if r.get('ended')} | (ended - set(said))
        return kept['draws']


def next_up(jobs, seats, draws, flying=None):
    """The ids of the fights a machine already has and that wait there for a seat. It says how many
    seats it has, not which fight sits; they are taken in the order of coming, so the last ones wait.
    Drawn fights have seats of their own, and a machine takes none of them ahead: all it has fly.
    Fights of bots have their own too. flying: how many of all are in the air, where that is known."""
    mine = sorted((j for j in jobs if j['state'] == 'leased' and not landed(j) and j.get('runner') not in ('campaign', 'bots')),
                  key=lambda j: (not draws.get(j['id']), j.get('started') or 0))
    if flying is None:
        shown = sum(bool(draws.get(j['id'])) for j in mine)
        flying = shown + seats if seats else len(mine)          # none told: all fly
    return {j['id'] for j in mine[flying:]}


def slot_owners(shared):
    taken = {}
    for f in glob.glob(os.path.join(shared, 'slots', '*')):
        if os.path.basename(f).isdigit():
            taken[int(os.path.basename(f))] = number(f)
    return taken


def session_of(ps, proc, pids, words, sessions):
    """Whose a process is: by its parents, or else by a stream's name in its folders."""
    for q in procs.ancestors(ps, proc):
        if q['pid'] in pids:
            return pids[q['pid']]
    for s in sessions:
        word = s['stream'].lower()
        if any(f'fights-{word}' in w.lower() or f'obc-wt-{word}/' in w.lower() for w in words):
            return s['name']
    return None


class Flights:
    def __init__(self, config):
        self.config = config
        self.recordings = Recordings(config)
        self.outcomes = outcomes.Outcomes()
        self.ends = {}
        self.about = {}
        self.kinds = {}
        self.about_at = 0.0

    def scenes(self):
        if time.time() - self.about_at > 120:
            d = {}
            lab = os.path.join(self.config.trees, 'OBC-wt-*/docs/validation/')
            own = [(os.path.basename(f)[:-len('.json')], f) for f in glob.glob(lab + 'scenes/*.json')]
            for name, f in [(None, f) for f in glob.glob(lab + 'scenes.json')] + own:
                if modded(f):
                    continue
                said = read_json(f) or {}
                for k, v in ({name: said} if name else said).items():
                    v = v[-1] if isinstance(v, list) else v
                    if isinstance(v, dict):
                        d[k] = re.split(r'(?<=[.:]) ', v.get('about', ''))[0].rstrip(':')
            self.about, self.about_at = d, time.time()
        return self.about

    def kind_of_recording(self, folder):
        """From the run.json of a fight flown without the scheduler. One from before it said so tells nothing."""
        if folder not in self.kinds:
            run = read_json(os.path.join(folder, 'run.json'))
            if not isinstance(run, dict):
                return ''
            self.kinds[folder] = kind_of(not run['no_draw'] if 'no_draw' in run else None, run.get('speed'))
        return self.kinds[folder]

    def look_recordings(self):
        self.ends = self.recordings.look()
        return len(self.ends)

    def look(self, ps, sessions):
        shared, now = self.config.shared, time.time()
        ends, about = self.ends, self.scenes()
        typ = typical(ends)
        usual = statistics.median(typ.values()) if typ else 180
        pids = {s['pid']: s['name'] for s in sessions}

        fights = {}
        for p in ps.values():
            if p['name'].startswith('python') and re.search(r'stock_(controls|world)\.py', p['cmd']) \
                    and '--out' in p['cmd']:
                out = option(p['cmd'], '--out').replace('\\', '/')
                fights[p['pid']] = {
                    'proc': p, 'out': out, 'name': os.path.basename(out), 'scene': option(p['cmd'], '--scene'),
                    'server': option(p['cmd'], '--server'), 'lab': option(p['cmd'], '--lane'), 'games': 0}
        loose = []
        for p in ps.values():
            if p['name'] not in GAMES:
                continue
            own = next((q['pid'] for q in procs.ancestors(ps, p) if q['pid'] in fights), None)
            if own:
                fights[own]['games'] += 1
            else:
                lab = re.search(r'stock-lab(\d*)', p['cmd'])
                loose.append({'pid': p['pid'], 'name': p['name'], 'since': p['since'],
                              'lab': (lab[1] or '1') if lab else '',
                              'session': session_of(ps, p, pids, [p['cmd'].replace('\\', '/')], sessions)})

        def job(name, scene, server, state, elapsed=0, minutes=None, **more):
            own = bounds(typ.get((scene, server)), minutes, usual)
            return dict({'name': name, 'scene': scene, 'server': server, 'state': state, 'elapsed': elapsed, 'modded': False,
                         'about': about.get(scene, '')}, **own, **more)

        undrawn = read_text(os.path.join(shared, 'undrawn-scenes')).split()
        owners = slot_owners(shared)
        workers = {pid for pid, p in ps.items() if p['name'].startswith('python') and WORKER.search(p['cmd'])}

        def slot_kind(proc):
            """drawn or headless, by the slot its queue or it itself holds; '' where one queue holds both kinds."""
            held = {i < 20 for i, pid in owners.items() if pid == proc['pid']} or \
                {i < 20 for i, pid in owners.items() if pid == proc['parent']}
            return kind_of(held.pop(), 1) if len(held) == 1 else ''

        queues, taken = [], set()
        for p in sorted(ps.values(), key=lambda p: p['since']):
            words = p['cmd'].split()
            at = [i for i, w in enumerate(words) if JOB.match(w)]
            if not p['name'].startswith('python') or not at or at[0] < 2:
                continue
            labs = [int(n) for n in words[at[0] - 1].split(',') if n.isdigit()]
            tag = words[at[0] - 2]
            kids = [f for f in fights.values() if f['proc']['parent'] == p['pid']]
            taken.update(f['proc']['pid'] for f in kids)
            base = {os.path.dirname(f['out']) for f in kids}
            done = {d: e for d, e in ends.items() if e[0] > p['since']}
            jobs = []
            for w in (words[i] for i in at):
                n, scene, server, draw = JOB.match(w).groups()
                name = f'{tag}{n}-{scene}-{server}' + (f'-{draw}' if draw else '')
                fits = re.compile(re.escape(name) + r'(-client|-bot)?(-again\d)?').fullmatch
                f = next((f for f in kids if fits(f['name'])), None)
                d = next((e for d, e in done.items() if fits(os.path.basename(d))
                          and (not base or os.path.dirname(d) in base)), None)
                if f:
                    jobs.append(job(name, scene, server, 'run', now - f['proc']['since'], lab=f['lab'],
                                    games=f['games'], out=f['out'], modded=modded(f['out']) or says_mod(f['out']), machine='this-pc', kind=slot_kind(f['proc'])))
                elif d:
                    jobs.append(job(name, scene, server, 'bad' if d[2] else 'done', d[1], modded=d[3]))
                else:
                    jobs.append(job(name, scene, server, 'wait', kind=kind_of(scene not in undrawn, 1)))
            queues.append({'id': f'local-{p["pid"]}', 'where': 'this-pc', 'mark': tag, 'since': p['since'],
                           'lanes': len(labs), 'jobs': jobs,
                           'session': session_of(ps, p, pids, [f['out'] for f in kids], sessions)})
        for pid, f in fights.items():                       # flown by hand, without a queue
            p = f['proc']
            if pid in taken or p['parent'] in workers or '/openbc/farm/' in f['out'].lower():
                continue
            queues.append({'id': f'single-{pid}', 'where': 'this-pc', 'mark': '', 'since': p['since'], 'lanes': 1,
                           'session': session_of(ps, p, pids, [f['out']], sessions),
                           'jobs': [job(f['name'], f['scene'], f['server'], 'run', now - p['since'], lab=f['lab'],
                                        games=f['games'], out=f['out'], modded=modded(f['out']) or says_mod(f['out']), machine='this-pc', kind=slot_kind(p))]})

        slots = {}
        for kind, name, keys in (('drawn', 'slots-limit', lambda i: i < 20),
                                 ('undrawn', 'slots-limit-undrawn', lambda i: i >= 20)):
            slots[kind] = {'limit': number(os.path.join(shared, name)),
                           'taken': sum(keys(i) and pid in ps for i, pid in owners.items())}
        status = (read_json(os.path.join(self.config.farm, 'status.json')) if self.config.farm else None) or {}
        draws = drawn(self.config.farm, status['jobs']) if status.get('jobs') else {}
        # What the scheduler's worker here has in the air, by the slots it holds. A worker may fly without
        # them; then its seats say it, as on every other machine.
        here = sum(pid in workers for pid in owners.values()) or None
        queues += self.farm_queues(status, now, job, sessions, here, draws)

        # The scheduler keeps its recordings where its jobs say, often outside the trees: those
        # fights are counted from its own list, and one that is in both only once.
        over = ended_jobs(status.get('jobs', []))
        marked = {place(d) for d, e in ends.items() if e[3]}

        def with_mod(j):
            return modded(job=j) or bool(marked & folders_of(self.config.farm, [j]) if marked else ())
        every = folders_of(self.config.farm, [j for j in status.get('jobs', []) if j.get('ended')])     # an interrupted one's recording is no fight either
        direct = {d: e for d, e in ends.items() if place(d) not in every}
        recent = [{'name': os.path.basename(d), 'folder': os.path.basename(os.path.dirname(d)), 'path': d, 'end': e[0], 'seconds': e[1], 'bad': e[2],
                   'kind': self.kind_of_recording(d) if now - e[0] < 3600 else '', 'modded': e[3], 'of': [d]} for d, e in direct.items()]
        recent += [{'name': j['name'], 'folder': f'on {j.get("machine") or "no machine"}', 'path': '', 'end': j['ended'],
                    'seconds': j['ended'] - j['started'] if j.get('started') else None, 'bad': j['state'] == 'failed',
                    'kind': kind_of(draws.get(j['id']), j.get('speed')), 'modded': with_mod(j), 'of': folders_as_told(self.config.farm, j)} for j in over]
        hour = {}
        for r in recent:
            if not r['bad'] and 0 <= now - r['end'] < 3600:          # those the last number of per_hour counts
                hour[r['kind']] = hour.get(r['kind'], 0) + 1
        how, day = self.outcomes.look([(r['end'], r['of'], r['bad']) for r in recent], now)
        for r in recent:
            r['outcome'] = next((how[d] for d in reversed(r.pop('of')) if how.get(d)), None)
        said = [(r['outcome']['asked'], r['outcome']['ours'], r['modded']) for r in recent if (r['outcome'] or {}).get('asked') and now - r['end'] < 86400]
        day['asked'], day['not_met'] = len(said), sum(bool(a['unmet']) for a, *_ in said)
        recent.sort(key=lambda r: -r['end'])
        newest = recent[:60]        # and of the rest of the day what did not end well
        newest += [r for r in recent[60:] if r['outcome'] and r['outcome']['kind'] != 'clean' and not r['bad']][:60]
        return {'slots': slots, 'queues': queues, 'loose': loose, 'recent': newest, 'day_outcomes': day, 'asked': asked.table(said)[:40], 'day_jobs': endings(status.get('jobs', []), now),
                'per_hour': rates([(r['end'], r['bad']) for r in recent], now), 'hour_kinds': hour,
                'hour_modded': sum(r['modded'] and not r['bad'] and 0 <= now - r['end'] < 3600 for r in recent), 'on_record': len(recent)}

    def farm_queues(self, status, now, job, sessions, here, draws):
        groups, waits, minutes = {}, set(), minutes_of(self.config.farm)
        for name, m in status.get('machines', {}).items():
            waits |= next_up([j for j in status.get('jobs', []) if j.get('machine') == name],
                             (m.get('info') or {}).get('slots'), draws, here if name == 'this-pc' else None)
        for j in status.get('jobs', []):
            if j.get('runner') != 'campaign':
                groups.setdefault(j['id'].rpartition('-')[0], []).append(j)
        out = []
        for mark, jobs in groups.items():
            if not any(j['state'] in ('queued', 'leased') for j in jobs):
                continue
            owner = (jobs[0].get('owner') or '')
            session = next((s['name'] for s in sessions if len(owner) > 1 and
                            (owner.lower() == s['stream'].lower() or owner.lower() in s['name'].lower())), None)
            shown = []
            for j in jobs:
                state = 'home' if landed(j) else 'wait' if j['id'] in waits else (ending(j) or (STATES.get(j['state'], 'wait'),))[0]
                home = way_home(j, now) if state == 'home' else {}
                a, b = j.get('started') or 0, j.get('ended') or 0
                if state == 'home':
                    b = now - (home['here'] or 0)
                shown.append(job(j['name'], j['scene'], j['server'], state,
                                 0 if state == 'wait' or not a else (now if state == 'run' else b) - a,
                                 minutes=minutes.get(j['id']), machine=j.get('machine') or '', speed=j.get('speed') or 1,
                                 kind=kind_of(draws.get(j['id']), j.get('speed')), modded=modded(job=j),
                                 note='next there' if j['id'] in waits else (state == 'home' and str(stage_of(j).get('why') or '')) or j.get('note') or '', why=(ending(j) or ('', ''))[1], id=j['id'], build=j.get('build') or '', **home))
                if state == 'run' and shown[-1]['elapsed'] > shown[-1]['limit'] and not stage_of(j):
                    shown[-1]['state'] = 'late'                 # its game may hang, or have ended long ago: nobody says which
            out.append({'id': 'farm-' + mark, 'where': 'farm', 'mark': mark, 'owner': owner, 'session': session,
                        'since': min(j.get('submitted') or now for j in jobs), 'lanes': 64, 'jobs': shown})
        return out
