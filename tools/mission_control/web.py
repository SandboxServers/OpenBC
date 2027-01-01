"""The page's server. It answers this PC and the configured home networks only. Watching is
open there; acting, and reading what sessions write, needs a sign-in."""
import gzip
import hmac
import http.server
import ipaddress
import json
import os
import re
import socket
import sys
import threading
import time
import traceback
import urllib.parse

from . import scoreboard, battle, auth as authmod, views
from .actions import Refused

STATIC = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'static')
FILES = {'/': ('index.html', 'text/html'), '/app.js': ('app.js', 'text/javascript'),
         '/log.js': ('log.js', 'text/javascript'), '/captains-log.md': ('captains-log.md', 'text/plain'),
         '/dolls.js': ('dolls.js', 'text/javascript'),
         '/battle.js': ('battle.js', 'text/javascript'), '/seen.js': ('seen.js', 'text/javascript'), '/battle.css': ('battle.css', 'text/css'),
         '/app.css': ('app.css', 'text/css')}
KINDS = {'.js': 'text/javascript', '.css': 'text/css', '.woff2': 'font/woff2', '.txt': 'text/plain', '.svg': 'image/svg+xml'}
FILES.update({f'/{d}/{n}': (f'{d}/{n}', KINDS[os.path.splitext(n)[1]]) for d in ('designs', 'log')
              for n in sorted(os.listdir(os.path.join(STATIC, d))) if os.path.splitext(n)[1] in KINDS})
OWN = {'now', 'sessions', 'tests', 'fleet', 'campaign', 'code', 'builds', 'progress', 'log', 'state', 'me', 'views',
       'evidence', 'series', 'events', 'signin', 'signout', 'act', 'app', 'dolls', 'designs', 'telemetry', 'battle', 'seen', 'handover', 'ships', 'differences'}
HEADERS = (('Cache-Control', 'no-store'), ('X-Content-Type-Options', 'nosniff'), ('X-Frame-Options', 'DENY'),
           ('Referrer-Policy', 'no-referrer'), ('Cross-Origin-Resource-Policy', 'same-origin'),
           ('Content-Security-Policy', "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
            "img-src 'self' data:; base-uri 'none'; form-action 'self'; frame-ancestors 'none'"))


def part_of(text):
    """Which part of a long flight is asked for; None for the one shown by itself."""
    return int(text) if text.isascii() and text.isdigit() and len(text) < 6 else None


# The s:/ of https:// looks like a drive; only GitHub's addresses are let through for that, no other.
PATHS = re.compile(r'(?!(?<=\bhttp)s://github\.com/)[A-Za-z]:[\\/][^\s"\'<>|]*|(?<![\w.])/(?:home|Users|mnt|tmp|var|opt)/[^\s"\'<>]*')


def scrub(value):
    """Without the paths of this PC, wherever they stand."""
    if isinstance(value, str):
        return PATHS.sub('(a path)', value)
    if isinstance(value, dict):
        return {k: scrub(v) for k, v in value.items() if k not in PRIVATE}
    if isinstance(value, list):
        return [scrub(v) for v in value]
    return value


# Fields that hold a place on this PC or words somebody typed, wherever they are.
PRIVATE = {'path', 'out', 'trees', 'tree', 'cwd', 'note', 'stopped', 'by_hand', 'lines', 'said'}


# What of a snapshot goes to somebody who is not signed in, and so to everybody on the public page. Anything
# new stays home until it is named here. Not named: repo, unshipped and clashes, which tell the names of
# branches, what is not pushed yet, and the files and functions two branches change; their alarms stay too.
SHOWN = {'now', 'heard', 'starting', 'sources', 'host', 'sessions', 'flights', 'farm', 'campaign', 'lanes', 'pulls', 'records', 'scoreboard',
         'games', 'decisions', 'findings', 'main', 'builds', 'telemetry', 'battles', 'sending', 'alarms'}


# The kinds of events that are told without a sign-in.
OPEN_EVENTS = ('code', 'progress')

# Shown at home to anybody too, and never sent out.
AT_HOME = {'standing', 'campaign_build', 'ages'}


def public(snap):
    """The snapshot without anything a session or its user wrote."""
    out = {k: v for k, v in snap.items() if k in SHOWN}
    if out.get('sessions') is not None:
        keep = ('id', 'name', 'short', 'stream', 'alive', 'status', 'status_since', 'started', 'last', 'agents',
                'model', 'tokens', 'tokens_hour', 'activity')
        out['sessions'] = [{k: s[k] for k in keep if k in s} for s in out['sessions']]
    if out.get('pulls'):                            # what one says it waits for may name people: only that it says so goes out
        out['pulls'] = dict(out['pulls'], pulls=[dict(p, says=bool(p.get('says'))) for p in out['pulls']['pulls']])
    if out.get('findings') is not None:
        out['findings'] = []
    if out.get('games'):
        out['games'] = scoreboard.Games.public(out['games'])
    if out.get('scoreboard'):
        out['scoreboard'] = dict(out['scoreboard'], sessions=[
            dict(s, count=scoreboard.unnamed(s['count'])) if s.get('count') else s for s in out['scoreboard']['sessions']])
    report = (out.get('battles') or {}).get('report')
    if report:                                      # the sentences that name no player
        out['battles'] = dict(out['battles'], report=dict(report, findings=report['plain']))
    out['alarms'] = []
    for a in snap.get('alarms', []):
        if a['key'].startswith('clash:'):
            continue
        hidden = a['key'].startswith(('ask:', 'wait:', 'idle:', 'silent:', 'decision:', 'source:',
                                     'alarm:', 'paused:', 'handsout', 'scheduler', 'campaign:', 'pairs'))
        title = a['title']
        if a['key'].startswith('decision:'):
            title = f'Decision {a["key"][9:]} waits for you'
        out['alarms'].append(dict(a, title=title, detail='sign in to read it' if hidden else a['detail']))
    if out.get('sources'):
        out['sources'] = {k: dict(v, error='sign in to read it' if v.get('error') else None)
                          for k, v in out['sources'].items()}
    d = out.get('decisions')
    if d:
        out['decisions'] = {'open': [{'id': r.get('id'), 'since': r.get('since')} for r in d['open']],
                            'off': [], 'answered': [], 'at': d.get('at', 0)}
    # That a machine was paused by hand is shown, not the words that came with it.
    out = scrub(out)
    for m, full in zip((out.get('farm') or {}).get('machines', []), (snap.get('farm') or {}).get('machines', [])):
        if full.get('by_hand'):
            m['by_hand'] = {'since': full['by_hand'].get('since', 0), 'why': '', 'only': bool(full['by_hand'].get('only'))}
        if full.get('by_hand') or full.get('paused'):   # the scheduler repeats the reason here
            m['waits'] = 'off on purpose' if full.get('by_hand') else 'takes no new work'
            m['paused'] = full.get('paused') and 'takes no new work'
    return out


class Handler(http.server.BaseHTTPRequestHandler):
    server_version = 'mission-control'
    sys_version = ''
    timeout = 30

    def log_message(self, *a):
        pass

    def allowed(self):
        """This PC or a home network, and asked for by our own address: no other name that
        points here (another site's page cannot read us by pointing its name at us)."""
        here = self.connection.getsockname()[0]
        host = self.headers.get('Host', '').rsplit(':', 1)[0]
        if here == '127.0.0.1':
            return host in ('127.0.0.1', 'localhost')
        client = ipaddress.ip_address(self.client_address[0])
        return host == here and any(client in n for n in self.server.app.networks)

    def parse_request(self):
        good = super().parse_request()
        size = self.headers.get('Content-Length', '') if good else ''
        self.unread = int(size) if size.isascii() and size.isdigit() and len(size) < 16 else 0
        return good

    def drain(self):
        """Reads and throws away what is left of the request's body. Not for ever, and not without end."""
        left, until = min(getattr(self, 'unread', 0), 1 << 20), time.monotonic() + self.timeout
        self.unread = 0
        try:
            while left > 0 and time.monotonic() < until:
                self.connection.settimeout(max(.05, until - time.monotonic()))
                got = self.rfile.read1(min(left, 65536))
                if not got:
                    break
                left -= len(got)
        except OSError:                             # it never came, or whoever asked has gone
            pass
        finally:
            self.connection.settimeout(self.timeout)

    def finish(self):
        """To close with something unread, or still to come, resets the connection, and the answer is lost
        on its way. So the answer goes out at once, and the rest is read after it, however late it comes."""
        if getattr(self, 'unread', 0):
            try:
                self.connection.shutdown(socket.SHUT_WR)
            except OSError:                         # whoever asked has gone
                self.unread = 0
            self.drain()
        super().finish()

    def send(self, code, body, kind='application/json', extra=()):
        if len(body) > 1400 and not kind.startswith('font/') and 'gzip' in self.headers.get('Accept-Encoding', ''):
            body = gzip.compress(body, 5)
            extra = (*extra, ('Content-Encoding', 'gzip'))
        self.send_response(code)
        self.send_header('Content-Type', kind if kind.startswith('font/') else kind + '; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        for k, v in (*HEADERS, *extra):
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def say(self, code, data, extra=()):
        self.send(code, json.dumps(data, default=str).encode(), extra=extra)

    def do_GET(self):
        if not self.allowed():
            return self.say(403, {'error': 'not from here'})
        url = urllib.parse.urlsplit(self.path)
        app, query = self.server.app, urllib.parse.parse_qs(url.query)
        if url.path in FILES:
            name, kind = FILES[url.path]
            with open(os.path.join(STATIC, name), 'rb') as f:
                return self.send(200, f.read(), kind)
        if url.path == '/campaign':                 # where the old board had its scoreboard
            return self.send(302, b'', 'text/plain', (('Location', '/#campaign'),))
        signed = app.auth.check(self.headers.get('Cookie'))
        if url.path == '/api/state':
            return self.send(200, app.state(bool(signed)))
        if url.path == '/api/me':
            return self.say(200, {'signed_in': bool(signed), 'token': signed['token'] if signed else None,
                                  'has_code': app.auth.has_code()})
        if url.path == '/api/views':
            return self.say(200, [{'id': v['id'], 'label': v['label'],
                                   'files': [u for u in v['static'] if u.endswith(('.js', '.css'))]}
                                  for v in app.views.values()])
        for v in app.views.values():
            if url.path in v['static']:
                file, kind = v['static'][url.path]
                try:
                    with open(file, 'rb') as f:
                        return self.send(200, f.read(), kind)
                except OSError:
                    break
            if url.path in v['routes']:
                try:
                    got = v['routes'][url.path]({k: x[0] for k, x in query.items()}, bool(signed))
                except Exception:
                    traceback.print_exc()           # the log has it; the page only that it failed
                    return self.say(500, {'error': f'{v["label"]} could not answer'})
                return self.say(200, got if signed else scrub(got)) if got is not None else self.say(404, {'error': 'not on record'})
        if url.path == '/api/evidence':
            asked = {k: v[0] for k, v in query.items()}
            case, key, of = asked.get('check', ''), asked.get('run'), app.board.evidence
            if 'step' in asked or 'file' in asked:  # recordings are of this PC, not of the repository
                if not signed:
                    return self.say(403, {'error': 'sign in to read the recordings'})
                n = asked.get('step', asked.get('of', ''))
                n = int(n) if n.isdecimal() and len(n) < 6 else -1
                got = of.file(case, key, n, asked['file']) if 'file' in asked else of.step(case, key, n)
            elif not asked:
                got = of.outline()
            else:
                got = of.run(case, key, bool(signed)) if key is not None else of.check(case)
            return self.say(200, got if signed else scrub(got)) if got else self.say(404, {'error': 'not on record'})
        if url.path == '/api/battle':
            if not app.board.battles:
                return self.say(404, {'error': 'no telemetry store is set up'})
            try:
                since = float(query.get('since', ['-1'])[0])
                got = app.board.battles.get(query.get('run', [''])[0], round(since, 1) if 0 <= since < 1e7 else -1.0, part_of(query.get('part', [''])[0]))
            except (ValueError, RuntimeError) as e:
                return self.say(502, {'error': str(e)[:200]})
            return self.say(200, got if signed else scrub(battle.public(got))) if got else self.say(404, {'error': 'this flight told of no ships'})
        if url.path == '/api/seen':
            if not app.board.seen:
                return self.say(404, {'error': 'no telemetry store is set up'})
            try:
                by = query.get('by', [''])[0]
                got = app.board.seen.get(query.get('run', [''])[0], int(by) if by.isascii() and by.isdigit() and len(by) < 12 else None, part_of(query.get('part', [''])[0]))
            except RuntimeError as e:
                return self.say(502, {'error': str(e)[:200]})
            return self.say(200, got) if got else self.say(404, {'error': 'this flight is not known'})
        if url.path == '/api/handover':
            if not signed:
                return self.say(403, {'error': 'sign in to read what changed'})
            # Only somebody at the page counts as a look, not a page left open or a picture of it.
            if query.get('here') == ['1'] and 'Headless' not in self.headers.get('User-Agent', ''):
                app.board.looks.look()
            return self.say(200, app.board.handover())
        if url.path == '/api/series':
            names = [n for n in query.get('names', [''])[0].split(',') if n.replace('_', '').isalnum()][:8]
            hours = max(1, min(24 * 60, int(query.get('hours', ['24'])[0] or 24)))
            return self.say(200, app.board.history.series(names, hours) if names else {})
        if url.path == '/api/events':
            return self.say(200, app.board.history.events(300, kinds=None if signed else OPEN_EVENTS))
        if url.path == '/fleet' and signed and app.config.farm:
            try:
                with open(os.path.join(app.config.farm, 'fleet.html'), 'rb') as f:
                    return self.send(200, f.read(), 'text/html')
            except OSError:
                pass
        self.say(404, {'error': 'no such page'})

    def do_POST(self):
        if not self.allowed():
            return self.say(403, {'error': 'not from here'})
        app = self.server.app
        # A page of another site can send a form here, but not with our Origin or as JSON.
        if self.headers.get('Origin') != 'http://' + self.headers.get('Host', '') \
                or self.headers.get('Content-Type', '').split(';')[0] != 'application/json':
            return self.say(403, {'error': 'not our own page'})
        try:
            size = int(self.headers.get('Content-Length', ''))
            body = None
            if 0 < size <= 4000:
                data = self.rfile.read(size)
                self.unread = 0
                body = json.loads(data)
        except (ValueError, OSError):
            body = None
        if not isinstance(body, dict):
            return self.say(400, {'error': 'not understood'})
        who, cookie = self.client_address[0], self.headers.get('Cookie')
        if self.path == '/api/signin':
            got = app.auth.sign_in(body.get('code', ''), who, self.headers.get('User-Agent', ''))
            app.actions.log(who, 'signin', {}, 'done' if got else 'refused')
            if not got:
                time.sleep(1)
                return self.say(403, {'error': 'wrong passcode, or too many tries: wait five minutes'})
            return self.say(200, {'token': got[1]}, (('Set-Cookie', (
                f'{authmod.COOKIE}={got[0]}; Path=/; Max-Age={authmod.DAYS * 86400}; HttpOnly; SameSite=Strict')),))
        signed = app.auth.check(cookie)
        token = self.headers.get('X-Token', '').encode('latin-1', 'replace')
        if not signed or not hmac.compare_digest(token, signed['token'].encode()):
            return self.say(403, {'error': 'sign in first'})
        if self.path == '/api/signout':
            app.auth.sign_out(cookie)
            return self.say(200, {})
        if self.path == '/api/act':
            if not app.first_time(body.get('once')):
                return self.say(409, {'error': 'this request was done already'})
            try:
                result = app.actions.run(body.get('action'), body.get('args'), who)
            except Refused as e:
                return self.say(400, {'error': str(e)})
            except Exception as e:
                return self.say(500, {'error': f'{type(e).__name__}: {e}'[:300]})
            app.board.history.add('action', str(body.get('action')), result)
            app.forget()
            return self.say(200, {'result': result})
        self.say(404, {'error': 'no such action'})


class App:
    def __init__(self, config, board, auth, actions):
        self.config, self.board, self.auth, self.actions = config, board, auth, actions
        self.networks = [ipaddress.ip_network(n) for n in config.networks]
        self.lock, self.kept, self.done = threading.Lock(), {}, {}
        self.views = views.find(config, OWN)

    def first_time(self, once):
        """Every action carries an id of its own; a request sent again does nothing."""
        if not isinstance(once, str) or not 8 <= len(once) <= 64:
            return False
        with self.lock:
            if once in self.done:
                return False
            self.done[once] = None
            while len(self.done) > 2000:
                del self.done[next(iter(self.done))]
            return True

    def forget(self):
        with self.lock:
            self.kept = {}

    def state(self, signed):
        """The snapshot as bytes, made at most every 3 s however many look."""
        with self.lock:
            at, body = self.kept.get(signed, (0, b''))
            if time.time() - at > 3:
                snap = self.board.snapshot()
                body = json.dumps(snap if signed else {**public(snap), **{k: scrub(snap[k]) for k in AT_HOME if k in snap}}, default=str).encode()
                self.kept[signed] = (time.time(), body)
            return body


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    request_queue_size = 64         # a page asks for much at once; what finds no place is refused
    # On Windows a second server could otherwise take the same port without a word.
    allow_reuse_address = os.name != 'nt'

    def __init__(self, address, app):
        self.app = app
        super().__init__(address, Handler)

    def handle_error(self, request, client_address):
        kind = sys.exc_info()[0]
        if kind and not issubclass(kind, (ConnectionError, TimeoutError)):     # a browser that left
            traceback.print_exc()


def own_addresses(networks):
    try:
        return [a for a in socket.gethostbyname_ex(socket.gethostname())[2]
                if any(ipaddress.ip_address(a) in n for n in networks)]
    except OSError:
        return []


def at_home(app, port, every=30):
    """The same pages for the home networks; this PC's address there may change."""
    server, now = None, None
    while True:
        mine = own_addresses(app.networks)
        if mine[:1] != [now]:
            if server:
                server.shutdown()
                server.server_close()
                server = now = None
            if mine:
                try:
                    server = Server((mine[0], port), app)
                    threading.Thread(target=server.serve_forever, daemon=True).start()
                    now = mine[0]
                    print('also at http://%s:%d/' % (now, port), flush=True)
                except OSError as e:
                    print('cannot answer at home:', e, flush=True)
        time.sleep(every)


def serve(app, port):
    local = Server(('127.0.0.1', port), app)
    if app.networks:
        threading.Thread(target=at_home, args=(app, port), daemon=True).start()
    print(f'mission control at http://127.0.0.1:{port}/', flush=True)
    local.serve_forever()
