"""The page for everybody: a second, small server that can stand on the internet.

It never sees this PC. The board sends out what everybody may see, over a command that the
configuration names (`public`), and this server keeps the last of it; battles it reads itself
from the telemetry store beside it. There is no sign-in and no action here, and nothing to
write to. `outside` says what may leave: never what a session or a person wrote.

    python -m mission_control.public serve --data DIR [--store FILE] [--port N] [--host NAME]
    python -m mission_control.public receive --data DIR        # frames on stdin, one JSON a line
"""
import argparse
import collections
import gzip
import http.server
import json
import os
import re
import subprocess
import sys
import threading
import time
import urllib.parse

from . import alarms, battle, seen, telemetry, web

KINDS = ('hold', 'state', 'evidence')
MOST = 40_000_000               # bytes of one frame
ADDRESS = re.compile(r'(?<![\d.])(?:10|192\.168|172\.(?:1[6-9]|2\d|3[01])|169\.254)(?:\.\d{1,3}){2,3}(?![\d.])'
                     r'|(?<![\d.])(?!127\.0\.0\.1(?!\d))(?:(?:25[0-5]|2[0-4]\d|1?\d?\d)\.){3}(?:25[0-5]|2[0-4]\d|1?\d?\d)(?![\d.])')         # and any other whole one
MAIL = re.compile(r'[\w.+-]+@[\w-]+\.[\w.]+')
SIGN_IN = 'sign in to read it'
FROM_STORE = ('battles', 'sending', 'telemetry')        # parts this server reads itself


def clean(value):
    """A net under the rest: no address of a network or a mailbox and no path of a PC, wherever it
    stands, in the names of a map's entries too. Two names that become one get numbers."""
    if isinstance(value, str):
        return 'not shown here' if value == SIGN_IN else MAIL.sub('(an address)', ADDRESS.sub('(an address)', value))
    if isinstance(value, dict):
        out, told = {}, [(k, clean(web.PATHS.sub('(a path)', k)) if isinstance(k, str) else k, v) for k, v in value.items()]
        taken = {name for k, name, _ in told if name == k}          # who keeps its name keeps it, whatever comes first
        for k, name, v in told:
            n, free = 1, name
            while name != k and free in taken:
                n += 1
                free = f'{name} {n}'
            taken.add(free)
            out[free] = clean(v)
        return out
    if isinstance(value, (list, tuple)):
        return [clean(v) for v in value]
    return value


def without(value, words):
    """Without what holds one of the words (patterns, of the private configuration): work that is not
    announced yet. An entry of a list that tells of it goes whole, so that no half of it stands there. A
    list that is itself an entry, or has numbers in it, is a row: its places have meanings, so it keeps them."""
    find = re.compile('|'.join(f'(?:{w})' for w in words), re.I) if words else None

    def look(v, entry=False):       # -> what stays of it, and whether the entry it stands in has to go
        if isinstance(v, str):
            return ('not shown here', True) if find.search(v) else (v, False)
        if isinstance(v, dict):
            out, goes = {}, False
            for k, x in v.items():
                if isinstance(k, str) and find.search(k):
                    continue
                out[k], bad = look(x)
                goes = goes or bad
            return out, goes
        if isinstance(v, (list, tuple)):
            got = [look(x, True) for x in v]
            all_bad = bool(got) and all(bad for _, bad in got)
            if entry or any(not isinstance(x, (str, dict, list, tuple)) for x in v):
                return [x for x, _ in got], all_bad
            return [x for x, bad in got if not bad], all_bad
        return v, False
    return look(value)[0] if find else value


def outside(snap, events, games=False):
    """What everybody may see: what is shown at home without a sign-in, but for the systems the
    machines run and the numbers of processes and sessions."""
    # The store is read beside the page for everybody, by rules of its own, and nothing of it is sent from here. An alarm
    # about who sends names flights: it is told again, of the lab's alone. How many flights are kept is counted over all
    # of them at home, so no alarm tells it here; the page has its own count.
    sending = snap.get('sending')
    snap = {k: v for k, v in snap.items() if k not in FROM_STORE}
    told = [a for a in snap.get('alarms', []) if not a['key'].startswith('sending:')]
    if sending:
        mine = {k: [x for x in sending.get(k, []) if telemetry.lab(x['run'])] for k in ('watch', 'lost')}
        told += alarms.of_sending({'sending': mine}, snap['now'])
    snap['alarms'] = sorted(told, key=lambda a: alarms.ORDER[a['kind']])
    out = web.public(snap)
    for m in (out.get('farm') or {}).get('machines', []):
        m['system'] = ''
    (out.get('farm') or {}).pop('queued_by', None)          # by whoever handed work in, under any name; no page shows it
    (out.get('farm') or {}).pop('stuck', None)              # names whose work it is
    if not games:                                           # shown to everybody only once that is switched on
        out.pop('games', None)
        out['sources'] = {k: v for k, v in (out.get('sources') or {}).items() if k != 'games'}
    out['sources'] = {k: v for k, v in (out.get('sources') or {}).items() if k not in web.AT_HOME and k not in FROM_STORE}
    for s in out.get('sessions') or []:
        s['id'] = s.get('stream') or s.get('short')
    for p in (out.get('flights') or {}).get('loose', []):
        p['pid'] = 0
    out['alarms'] = [a for a in out['alarms'] if a['kind'] != 'you']        # who reads it there is not who is waited for
    out['events'] = [e for e in events if e['kind'] in web.OPEN_EVENTS]
    held = [m.get('by_hand') for m in (out.get('farm') or {}).get('machines', [])]      # without its reason already: see web.public
    out = web.scrub(out)
    for m, by_hand in zip((out.get('farm') or {}).get('machines', []), held):
        if by_hand:
            m['by_hand'] = by_hand
    return clean(out)


def drill(evidence):
    """Every level of the progress page that lies in the tables; recordings stay at home."""
    data = evidence.data
    return data and clean(web.scrub({'outline': evidence.outline(), 'checks': {k: evidence.check(k) for k in data['rows']}}))


class Sender(threading.Thread):
    """Keeps one command running and writes a frame to it now and then. It only ever sends."""

    def __init__(self, board, options):
        super().__init__(daemon=True)
        self.hold = list(options.get('hold') or [])         # patterns of what is not announced yet
        self.games = bool(options.get('games'))             # whether the public games' scoreboard goes along
        self.board, self.command, self.every = board, options['command'], float(options.get('every', 10))
        self.error, self.sent = None, 0

    def frames(self, state):
        """What there is to send now; `state` remembers what the other side has."""
        if state.get('hold') != self.hold:                  # first, so that nothing is shown before it is known
            state['hold'] = self.hold
            yield {'kind': 'hold', 'body': {'words': self.hold}}
        yield {'kind': 'state', 'body': without(outside(self.board.snapshot(), self.board.history.events(300, kinds=web.OPEN_EVENTS), self.games), self.hold)}
        if state.get('evidence') is not self.board.evidence.data and self.board.evidence.data:
            state['evidence'] = self.board.evidence.data
            yield {'kind': 'evidence', 'body': without(drill(self.board.evidence), self.hold)}

    def run(self):
        while True:
            pipe, state = None, {}
            try:
                pipe = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                        creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
                while pipe.poll() is None:
                    for frame in self.frames(state):
                        pipe.stdin.write(json.dumps(frame, default=str).encode() + b'\n')
                    pipe.stdin.flush()
                    self.error, self.sent = None, time.time()
                    time.sleep(self.every)
                self.error = f'the way out closed ({pipe.returncode})'
            except Exception as e:                  # whatever it is, the board itself goes on
                self.error = type(e).__name__
            finally:
                print('the page for everybody:', self.error, flush=True)
                if pipe and pipe.poll() is None:
                    pipe.kill()
            time.sleep(30)


def receive(folder, stream):
    """Frames from the board, each into its file. Only the kinds we know, only objects."""
    os.makedirs(folder, exist_ok=True)
    while True:
        line = stream.readline(MOST + 1)
        if not line:
            return
        if len(line) > MOST:
            raise SystemExit('a frame is too long')
        frame = json.loads(line)
        if frame.get('kind') in KINDS and isinstance(frame.get('body'), dict):
            path = os.path.join(folder, frame['kind'] + '.json')
            with open(path + '.new', 'w', encoding='utf-8') as f:
                json.dump(frame['body'], f)
            os.replace(path + '.new', path)


class Rate:
    """So many requests at once and so many a second, for each who asks."""

    def __init__(self, burst, each_second):
        self.burst, self.each, self.lock, self.have = burst, each_second, threading.Lock(), collections.OrderedDict()

    def allows(self, who, now=None):
        now = time.monotonic() if now is None else now
        with self.lock:
            left, at = self.have.pop(who, (self.burst, now))
            left = min(self.burst, left + (now - at) * self.each)
            self.have[who] = (left - 1 if left >= 1 else left, now)
            while len(self.have) > 20000:
                self.have.popitem(last=False)
            return left >= 1


class Everybody:
    """What the public server knows: the files the board sent, and the store."""

    def __init__(self, folder, store=None, hosts=(), ask=telemetry.ask_store):
        self.folder, self.hosts, self.lock, self.files, self.made = folder, set(hosts), threading.Lock(), {}, collections.OrderedDict()
        self.battles = battle.Battles(store, ask, everybody=True) if store else None
        self.seen = seen.Seen(store, ask) if store else None
        self.store, self.ask, self.own, self.pause = store, ask, {}, 1.0
        self.any, self.costly, self.room = Rate(120, 6), Rate(30, 1), threading.Lock()
        # One flight at a time: each asks the store six things at once, and the store takes 32 from everybody together.

    def file(self, kind):
        path = os.path.join(self.folder, kind + '.json')
        try:
            at = os.stat(path).st_mtime_ns
            with self.lock:
                if self.files.get(kind, (0,))[0] == at:
                    return self.files[kind][1]
            with open(path, encoding='utf-8') as f:
                got = json.load(f)
        except (OSError, ValueError):
            return None
        with self.lock:
            self.files[kind] = (at, got)
        return got

    def follow(self):
        """Reads the store for the list of battles, as long as the server runs."""
        parts = {'battles': (10, 'the flights in the telemetry', self.battles.look),
                 'telemetry': (60, 'the telemetry store', lambda: telemetry.look(self.store, self.ask)),
                 'sending': (60, 'what the flights send', lambda: telemetry.health(self.store, self.ask, everybody=True))}
        while True:
            for key, (every, label, read) in parts.items():
                at, got, _ = self.own.get(key, (0, None, None))
                if time.time() - at >= every:
                    try:
                        self.own[key] = (time.time(), read(), None)
                    except Exception:
                        self.own[key] = (time.time(), got, 'cannot be read just now')
            time.sleep(2)

    def held(self):
        """The words that are not announced yet; None as long as the board has not said, which is not
        the same as none: until then nothing is shown that it has not looked through itself."""
        words = (self.file('hold') or {}).get('words')
        return words if isinstance(words, list) else None

    def evidence(self, check=None):
        got, words = self.file('evidence') or {}, self.held()
        got = got.get('outline') if check is None else (got.get('checks') or {}).get(check)
        return without(got, words) if got and words is not None else None       # again, for a file from before the words

    def told(self):
        """The board's last state, looked through again: a word may be held since it came."""
        got, words = self.file('state'), self.held()
        return without(got, words) if got and words else got

    def state(self):
        out = dict(self.told() or {'now': 0, 'alarms': [], 'sources': {}, 'events': [], 'starting': []})
        out.pop('events', None)
        out['sources'] = dict(out.get('sources') or {})
        out['heard'], out['now'] = out['now'], time.time()          # when the board last spoke; ages count from this clock
        labels = {'battles': ('the flights in the telemetry', 10, 60), 'telemetry': ('the telemetry store', 60, 300), 'sending': ('what the flights send', 60, 300)}
        words = self.held()
        for key, (at, got, error) in list(self.own.items()):
            if got and words is not None:
                label, every, stale = labels[key]
                out['sources'][key] = {'label': label, 'at': got.get('at', at), 'every': every, 'stale': stale, 'error': error}
                out[key] = clean(web.public({key: without(got, words), 'alarms': []})[key])
        return out

    def listed(self, run):
        """Only flights of the list can be opened, so nobody makes the store search for others."""
        words = self.held()
        if words is None or not telemetry.lab(run):
            return False
        listed = ((self.own.get('battles') or (0, None))[1] or {}).get('runs', [])
        return any(r['run'] == run for r in without([r for r in listed if r['run'] == run], words))

    def once(self, key, seconds, make):
        """An answer, packed, kept for all who ask the same. A store that refuses is asked once more;
        after that the last good answer, not older than two minutes, is better than none."""
        with self.lock:
            at, body = self.made.get(key, (0, None))
            if body and time.time() - at < seconds:
                return body
        old = body if time.time() - at < 120 else None
        room = self.room if isinstance(key, tuple) else None        # only these ask the store
        if room and not room.acquire(timeout=20):
            if old:
                return old
            raise TimeoutError
        try:
            with self.lock:
                at, body = self.made.get(key, (0, None))
            if body and time.time() - at < seconds:
                return body
            for last in (False, True):
                try:
                    got = make()
                    break
                except (RuntimeError, OSError) as e:
                    print(time.strftime('%H:%M:%S'), key[0] if isinstance(key, tuple) else key, e, flush=True)
                    if last and old:
                        return old
                    if last:
                        raise
                    time.sleep(self.pause)
            body = gzip.compress(json.dumps(got, default=str).encode(), 5) if got is not None else None
        finally:
            if room:
                room.release()
        with self.lock:
            if body:
                self.made[key] = (time.time(), body)
            while len(self.made) > 24:
                self.made.popitem(last=False)
        return body


class Handler(http.server.BaseHTTPRequestHandler):
    server_version, sys_version, timeout = 'mission-control', '', 20

    def log_message(self, *a):
        pass

    def send(self, code, body, kind='application/json', packed=False):
        if not packed and len(body) > 1400 and not kind.startswith('font/'):
            body, packed = gzip.compress(body, 5), True
        if packed and 'gzip' not in self.headers.get('Accept-Encoding', ''):
            body, packed = gzip.decompress(body), False
        self.send_response(code)
        self.send_header('Content-Type', kind if kind.startswith('font/') else kind + '; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Vary', 'Accept-Encoding')     # caches between may keep it, packed or not
        if packed:
            self.send_header('Content-Encoding', 'gzip')
        for k, v in web.HEADERS:
            self.send_header(k, 'public, max-age=300' if k == 'Cache-Control' and kind != 'application/json' and code == 200 else v)
        self.end_headers()
        if self.command != 'HEAD':
            self.wfile.write(body)

    def say(self, code, data):
        self.send(code, json.dumps(data, default=str).encode())

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        of, url = self.server.of, urllib.parse.urlsplit(self.path)
        if of.hosts and self.headers.get('Host', '').rsplit(':', 1)[0].lower() not in of.hosts:
            return self.say(421, {'error': 'not this name'})
        who = self.headers.get('X-Client-Ip') or self.client_address[0]
        if not of.any.allows(who):
            return self.say(429, {'error': 'too many requests, wait a moment'})
        query = {k: v[0] for k, v in urllib.parse.parse_qs(url.query).items()}
        if url.path in web.FILES:
            name, kind = web.FILES[url.path]
            with open(os.path.join(web.STATIC, name), 'rb') as f:
                return self.send(200, f.read(), kind)
        if url.path == '/api/me':
            return self.say(200, {'signed_in': False, 'token': None, 'has_code': False, 'public': True})
        if url.path == '/api/views':
            return self.say(200, [])
        if url.path == '/api/state':
            return self.send(200, of.once('state', 4, of.state), packed=True)
        if url.path == '/api/events':
            return self.say(200, (of.told() or {}).get('events', []))
        if url.path == '/api/series':
            return self.say(200, {})
        if url.path == '/api/evidence':
            got = of.evidence() if not query else of.evidence(query['check']) if set(query) == {'check'} else None
            return self.say(200, got) if got else self.say(404, {'error': 'the recordings are not shown here'})
        if url.path in ('/api/battle', '/api/seen') and of.battles:
            return self.flight(of, who, url.path, query)
        self.say(404, {'error': 'no such page'})

    def flight(self, of, who, path, query):
        if not of.costly.allows(who):
            return self.say(429, {'error': 'too many requests, wait a moment'})
        run = query.get('run', '')
        if not of.listed(run):
            return self.say(404, {'error': 'this flight is not on the list'})
        number = lambda s: int(s) if s.isascii() and s.isdigit() and len(s) < 12 else None
        try:
            if path == '/api/seen':
                by, part = number(query.get('by', '')), web.part_of(query.get('part', ''))
                body = of.once((path, run, by, part), 15, lambda: clean(web.scrub(of.seen.get(run, by, part))))
            else:
                since = number(query.get('since', '-1').split('.')[0])          # whole seconds, so that all who watch share one answer
                since = -1.0 if since is None else float(since)
                part = web.part_of(query.get('part', ''))
                body = of.once((path, run, since, part), 3, lambda: self.battle(of.battles.get(run, since, part)))
        except (RuntimeError, TimeoutError, ValueError):
            return self.say(503, {'error': 'busy just now, try again in a moment'})
        return self.send(200, body, packed=True) if body else self.say(404, {'error': 'this flight told of no ships'})

    @staticmethod
    def battle(got):
        return clean(web.scrub(battle.public(got))) if got else None


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    request_queue_size = 64

    def __init__(self, address, of):
        self.of = of
        super().__init__(address, Handler)

    def handle_error(self, request, client_address):
        if not isinstance(sys.exc_info()[1], (ConnectionError, TimeoutError)):
            super().handle_error(request, client_address)


def main(argv=None):
    ap = argparse.ArgumentParser(prog='mission_control.public', description=__doc__)
    ap.add_argument('what', choices=('serve', 'receive'))
    ap.add_argument('--data', required=True)
    ap.add_argument('--store')
    ap.add_argument('--bind', default='127.0.0.1')
    ap.add_argument('--port', type=int, default=8795)
    ap.add_argument('--host', action='append', default=[], help='a name it answers to; none: every name')
    a = ap.parse_args(argv)
    if a.what == 'receive':
        return receive(a.data, sys.stdin.buffer)
    of = Everybody(a.data, a.store, [h.lower() for h in a.host])
    if a.store:
        threading.Thread(target=of.follow, daemon=True).start()
    Server((a.bind, a.port), of).serve_forever()


if __name__ == '__main__':
    main()
