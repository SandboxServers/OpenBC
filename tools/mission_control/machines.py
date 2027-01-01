"""The machines that fly, the campaign that runs on them, the build lanes of this PC and its
load."""
import glob
import json
import os
import re
import shutil
import time

from .flights import drawn, ended_jobs, landed, next_up, read_json, read_text


def counted(live):
    """What a worker elsewhere says of its session: its numbers only as numbers."""
    out = dict(live or {})
    for key in ('flown', 'hours', 'joins', 'deaths', 'findings'):
        if key in out and not isinstance(out[key], (int, float)):
            del out[key]
    return out


def refusal(folder):
    """The last thing the scheduler refused, from the end of its log: when, and the error. None if the
    last lines tell of none."""
    try:
        with open(os.path.join(folder, 'scheduler.log'), 'rb') as f:
            f.seek(max(0, os.fstat(f.fileno()).st_size - 8000))
            lines = f.read().decode('utf-8', 'replace').splitlines()
    except OSError:
        return None
    for line in reversed(lines):
        m = re.match(r'(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d) (?:refused|will try again)[^:]*: (.+)', line)
        if m:
            return {'at': time.mktime(time.strptime(m[1], '%Y-%m-%d %H:%M:%S')), 'said': m[2][:200]}
    return None


def drawn_seats(info, free, on):
    """(how many drawn fights fly, how many could at once) of a machine. A worker that does not say how many it has
    tells one number of free seats for both kinds: that is the drawn ones' only where it has no others. Else None."""
    told = info.get('drawn')
    if isinstance(told, int):
        return {'on': on, 'of': max(on, told)}
    return {'on': on, 'of': on + free if info.get('slots') == 0 and isinstance(free, int) else None}


def farm(config):
    """The scheduler's status.json: machines and campaign sessions. None without a scheduler."""
    if not config.farm:
        return None
    with open(os.path.join(config.farm, 'status.json'), encoding='utf-8') as f:
        d = json.load(f)
    now = time.time()
    campaign = read_json(os.path.join(config.farm, 'campaign.json'), {}) or {}
    hosts = campaign.get('hosts') or {}
    jobs = d.get('jobs', [])
    draws = drawn(config.farm, jobs)
    machines = []
    for name, m in sorted(d.get('machines', {}).items()):
        info = m.get('info') or {}
        mine = [j for j in d.get('jobs', []) if j.get('machine') == name]
        day = [j for j in ended_jobs(mine) if j['ended'] > now - 86400]
        hour = [j for j in day if j['ended'] > now - 3600]
        sessions = [j for j in mine if j.get('runner') == 'campaign']
        live = next((j for j in sessions if j['state'] == 'leased' and not landed(j)), None)
        ended = sorted((j for j in sessions if j.get('ended')), key=lambda j: j['ended'])
        waiting = next_up(mine, info.get('slots'), draws)
        machines.append({
            'name': name, 'heard': m.get('heard', 0), 'cpus': info.get('cpus'),
            'memory_mb': info.get('memory free mb'), 'disk_gb': info.get('disk free gb'),
            'slots': info.get('slots'), 'paused': info.get('paused'),
            'by_hand': m.get('paused by hand'), 'waits': m.get('waits', ''), 'system': info.get('system', ''),
            'uptime_h': info.get('uptime h'),
            'flying': sum(j['state'] == 'leased' and not landed(j) and j.get('runner') != 'campaign' for j in mine) - len(waiting), 'next': len(waiting),
            'drawn': drawn_seats(info, m.get('free'), sum(bool(draws.get(j['id'])) for j in mine if j['state'] == 'leased' and not landed(j) and j.get('runner') != 'campaign')),
            'home': sum(landed(j) for j in mine),
            'done_hour': sum(j['state'] == 'done' for j in hour), 'failed_hour': sum(j['state'] == 'failed' for j in hour),
            'done_day': sum(j['state'] == 'done' for j in day), 'failed_day': sum(j['state'] == 'failed' for j in day),
            'trusted': sorted(k for k, v in (m.get('qualified') or {}).items() if v),
            'campaign': {'on': bool(hosts.get(name, {}).get('on')),
                         'live': live and {'name': live['name'], 'started': live.get('started'),
                                           'build': live.get('build'), **counted(live.get('live'))},
                         'last': ended and {'name': ended[-1]['name'], 'ended': ended[-1]['ended'],
                                            'rc': ended[-1]['rc'], 'note': ended[-1].get('note', '')} or None}})
    builds = {}
    for j in jobs:
        if j.get('state') == 'queued':
            builds[j.get('owner') or '?'] = builds.get(j.get('owner') or '?', 0) + 1
    return {'written': d.get('written', 0), 'machines': machines, 'refused': refusal(config.farm), 'queued_by': builds,
            'queued': sum(j['state'] == 'queued' for j in jobs),
            'room': d.get('room'),                              # of the drive the recordings go to
            'stuck': d.get('stuck', []),                        # queued, and no machine will fly them as things are
            'campaign_build': (campaign.get('build') or {}).get('name', '')}


def pairs_of(text):
    """(pairs, how many were refused) of campaign.tsv, as its own reader has them
    (rows() of tools/campaign.py): each part of the file by the column names above it, and
    without the pairs a "# refused" line takes back."""
    said = [line.split('\t') for line in text.split('\n')]
    refused = {p[1] for p in said if p[0] == '# refused' and len(p) > 1}
    head, rows = [], []
    for p in said:
        if p[0] == 'start':
            head = p
        elif len(p) > 1 and not p[0].startswith('#'):
            rows.append(dict(zip(head, p)))
    return [r for r in rows if r.get('pair') not in refused], len(refused)


def campaign(config, ps):
    """This PC's pairs campaign (tools/campaign.py) and its line per pair."""
    state = read_json(os.path.join(config.shared, 'campaign.state'), {}) or {}
    out = {'held': os.path.exists(os.path.join(config.shared, 'campaign.stop')),
           'alive': ps.get(state.get('pid'), {}).get('name', '').startswith('python'),
           'at': state.get('at', 0), 'pairs': state.get('pairs', 0), 'last': state.get('last', ''),
           'stopped': state.get('stopped'), 'verdicts': {}, 'verdicts_all': {}, 'counted': 0, 'refused': 0,
           'day': [], 'different': []}
    rows, out['refused'] = pairs_of(read_text(os.path.join(config.shared, 'campaign.tsv')))
    out['counted'], now = len(rows), time.time()
    for r in rows:
        for key, column in (('verdicts', 'verdict'), ('verdicts_all', 'verdict_all')):
            v = r.get(column) or ''
            if v:
                out[key][v] = out[key].get(v, 0) + 1
        try:
            start = float(r['start'])
        except (KeyError, ValueError):
            continue
        # What all runs of the original say goes before what one of them said.
        verdict = r.get('verdict_all') or r.get('verdict', '')
        if now - start < 86400:
            out['day'].append([start, verdict])
        if verdict == 'DIFFERENT':
            out['different'].append({'at': start, 'pair': r.get('pair'), 'scene': r.get('scene'),
                                     'code': r.get('code'), 'what': r.get('unusual', '')})
    out['different'] = sorted(out['different'], key=lambda r: -r['at'])[:40]
    return out


def lanes(config):
    """The two build lanes: who holds them, who waits, and the builds of the last day."""
    now = time.time()
    held = []
    for name in ('lock', 'lock2'):
        path = os.path.join(config.shared, name, 'who')
        words = read_text(path).split()
        try:
            held.append({'lane': name, 'who': words[0] if words else '?', 'since': os.path.getmtime(path)})
        except OSError:
            held.append({'lane': name, 'who': '', 'since': 0})
    waiting = []
    for f in glob.glob(os.path.join(config.shared, 'tickets', '*')):
        stamp, _, who = os.path.basename(f).partition('-')
        try:
            if now - os.path.getmtime(f) < 60:          # one not touched is of a run that is gone
                waiting.append({'who': who, 'since': int(stamp) / 1e9})
        except (OSError, ValueError):
            pass
    started, builds = {}, []
    for line in read_text(os.path.join(config.shared, 'builds.log')).splitlines()[-600:]:
        words = line.split()
        if len(words) < 4:
            continue
        try:
            at = float(words[0])
        except ValueError:
            continue
        key = (words[2], words[3].split('lock')[0])                 # name and process
        if words[1] == 'start':
            started[key] = at
        elif words[1] == 'end' and key in started:
            begin = started.pop(key)
            if now - at < 86400:
                builds.append({'who': words[2], 'start': begin, 'end': at})
    return {'held': held, 'waiting': sorted(waiting, key=lambda w: w['since']), 'builds': builds[-200:]}


class Host:
    """This PC: processors busy, memory and disks free, and what we ourselves cost."""

    def __init__(self, config):
        self.config = config
        self.last = None
        self.own = None

    def cpu_times(self):
        if os.name == 'nt':
            import ctypes
            t = [ctypes.c_ulonglong() for _ in range(3)]
            ctypes.windll.kernel32.GetSystemTimes(*[ctypes.byref(x) for x in t])
            return t[0].value, t[1].value + t[2].value          # idle, all (kernel holds idle)
        try:
            with open('/proc/stat') as f:
                v = [int(x) for x in f.readline().split()[1:]]
            return v[3] + v[4], sum(v)
        except (OSError, ValueError, IndexError):
            return None

    def memory(self):
        if os.name == 'nt':
            import ctypes

            class Status(ctypes.Structure):
                _fields_ = [('length', ctypes.c_ulong), ('load', ctypes.c_ulong)] + \
                    [(n, ctypes.c_ulonglong) for n in ('total', 'free', 'a', 'b', 'c', 'd', 'e')]
            s = Status()
            s.length = ctypes.sizeof(s)
            ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s))
            return s.free / 1e9, s.total / 1e9
        try:
            d = dict(line.split(':') for line in read_text('/proc/meminfo').splitlines())
            return int(d['MemAvailable'].split()[0]) / 1e6, int(d['MemTotal'].split()[0]) / 1e6
        except (KeyError, ValueError):
            return None

    def look(self):
        cpu, now = self.cpu_times(), time.time()
        busy = None
        if cpu and self.last and cpu[1] > self.last[1]:
            busy = round(100 * (1 - (cpu[0] - self.last[0]) / (cpu[1] - self.last[1])), 1)
        self.last = cpu
        spent = sum(os.times()[:2])
        ours = None
        if self.own and now > self.own[0]:
            ours = round(100 * (spent - self.own[1]) / (now - self.own[0]), 1)     # percent of one core
        self.own = (now, spent)
        disks = []
        for d in self.config.disk:
            try:
                u = shutil.disk_usage(d)
                disks.append({'name': d.rstrip('\\/') or '/', 'free_gb': u.free / 1e9, 'total_gb': u.total / 1e9})
            except OSError:
                disks.append({'name': d, 'free_gb': None, 'total_gb': None})
        mem = self.memory()
        return {'cpu': busy, 'own_cpu': ours, 'cores': os.cpu_count(), 'disks': disks,
                'memory_free_gb': mem and mem[0], 'memory_gb': mem and mem[1]}
