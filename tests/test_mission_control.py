"""The mission control page: what it calls broken, what it may do, and who may read what.
    python tests/test_mission_control.py
Each alarm is shown both ways: the trouble raises it, and the same state without the trouble
does not."""
import copy
import http.client
import http.server
import io
import ipaddress
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

from mission_control import actions, alarms, auth, board, builds, config, flights, history, records, repo, scoreboard, sessions, telemetry, web  # noqa: E402

NOW = 1_800_000_000.0


def quiet():
    """A snapshot in which all is well."""
    machine = {'name': 'alpha', 'heard': NOW - 5, 'disk_gb': 500, 'paused': None, 'by_hand': None, 'done_hour': 10,
               'failed_hour': 0, 'campaign': {'on': True, 'live': {'name': 'c-1'}, 'last': None}}
    session = {'name': 'OpenBC combat', 'short': 'combat', 'status': 'busy', 'last': NOW - 20, 'status_since': NOW - 60,
               'ask': None, 'agents': 0, 'doing': {'text': 'Run the suites'}, 'file': None, 'said': None,
               'waiting_on': ''}
    return {
        'now': NOW, 'starting': [],
        'sources': {'farm': {'label': 'the scheduler', 'at': NOW - 3, 'stale': 90, 'error': None}},
        'decisions': {'open': [], 'off': [], 'answered': []},
        'sessions': [session],
        'farm': {'written': NOW - 3, 'machines': [machine]},
        'flights': {'queues': [{'jobs': [{'name': 'a1-ram-ours', 'state': 'run', 'elapsed': 100, 'typical': 120}]}],
                    'recent': [{'name': 'a0', 'end': NOW - 60, 'bad': False}], 'loose': []},
        'host': {'memory_free_gb': 40, 'disks': [{'name': 'B:', 'free_gb': 300}]},
        'pulls': {'pulls': [{'number': 9, 'state': 'open', 'draft': False, 'failed': []}]},
        'lanes': {'held': [{'lane': 'lock', 'who': 'combat', 'since': NOW - 100}]},
        'campaign': {'alive': True, 'held': False, 'at': NOW - 100},
    }


def keys(snap):
    return {a['key'] for a in alarms.look(snap, NOW)}


class Alarms(unittest.TestCase):
    def test_quiet_is_quiet(self):
        self.assertEqual(alarms.look(quiet(), NOW), [])

    def raised(self, key, change):
        snap = quiet()
        change(snap)
        self.assertIn(key, keys(snap))
        self.assertNotIn(key, keys(quiet()))

    def test_machine_lost(self):
        self.raised('lost:alpha', lambda s: s['farm']['machines'][0].update(heard=NOW - 600))

    def test_scheduler_stopped_says_that_and_not_that_all_machines_are_gone(self):
        snap = quiet()
        snap['farm']['written'] = NOW - 600
        snap['farm']['machines'][0]['heard'] = NOW - 600
        self.assertEqual(keys(snap), {'scheduler'})

    def test_session_stuck(self):
        self.raised('silent:OpenBC combat', lambda s: s['sessions'][0].update(last=NOW - 3000))

    def test_session_with_helpers_at_work_is_not_stuck(self):
        snap = quiet()
        snap['sessions'][0].update(last=NOW - 3000, agents=2)
        self.assertEqual(keys(snap), set())

    def test_session_asks(self):
        self.raised('ask:OpenBC combat', lambda s: s['sessions'][0].update(ask={'at': NOW, 'text': 'which?'}))

    def test_session_gone(self):
        self.raised('ended:OpenBC combat', lambda s: s['sessions'][0].update(status='ended'))

    def test_red_build(self):
        self.raised('pr:9', lambda s: s['pulls']['pulls'][0].update(failed=['Build Windows']))

    def test_flight_hangs(self):
        self.raised('stuck:a1-ram-ours', lambda s: s['flights']['queues'][0]['jobs'][0].update(elapsed=2000))

    def test_disk_memory_and_lane(self):
        self.raised('disk:this:B:', lambda s: s['host']['disks'][0].update(free_gb=50))
        self.raised('memory', lambda s: s['host'].update(memory_free_gb=1.0))
        self.raised('lane:lock', lambda s: s['lanes']['held'][0].update(since=NOW - 4000))

    def test_campaigns(self):
        self.raised('pairs', lambda s: s['campaign'].update(alive=False))
        self.raised('campaign:alpha', lambda s: s['farm']['machines'][0]['campaign'].update(live=None))

    def test_a_source_that_fails_or_grows_old_is_said(self):
        self.raised('source:farm', lambda s: s['sources']['farm'].update(error='OSError: gone'))
        self.raised('source:farm', lambda s: s['sources']['farm'].update(at=NOW - 500))

    def test_open_decision_until_answered(self):
        self.raised('decision:D-1', lambda s: s['decisions']['open'].append({'id': 'D-1', 'note': None}))
        snap = quiet()
        snap['decisions']['open'].append({'id': 'D-1', 'note': {'answer': 'yes'}})
        self.assertEqual(keys(snap), set())

    def test_one_broken_check_does_not_silence_the_others(self):
        snap = quiet()
        snap['farm'] = {'written': NOW, 'machines': [{}]}       # not the shape expected
        snap['host']['memory_free_gb'] = 1.0
        self.assertTrue({'alarm:of_machines', 'memory'} <= keys(snap))


class Events(unittest.TestCase):
    def test_what_changed(self):
        old, new = quiet(), quiet()
        old['pulls']['pulls'][0]['title'] = new['pulls']['pulls'][0]['title'] = 'Things'
        old['alarms'], new['alarms'] = [], [{'key': 'memory', 'kind': 'broken', 'title': 'No memory'}]
        new['sessions'][0]['report'] = {'to': 'takeover', 'text': 'done', 'at': NOW}
        new['pulls']['pulls'][0]['state'] = 'merged'
        kinds = [e[0] for e in history.events_between(old, new)]
        self.assertEqual(sorted(kinds), ['broken', 'code', 'report'])
        self.assertEqual(history.events_between(old, old), [])
        self.assertIn('cleared', [e[0] for e in history.events_between(new, old)])


class Folders(unittest.TestCase):
    """Actions and records, on a made-up shared folder and scheduler."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir, True)
        shared, farm = os.path.join(self.dir, 'shared'), os.path.join(self.dir, 'farm')
        os.makedirs(shared)
        os.makedirs(os.path.join(farm, 'inbox'))
        self.config = config.Config({'shared': shared, 'farm': farm, 'state': os.path.join(self.dir, 'state'),
                                     'trees': self.dir, 'networks': []})
        self.write(shared, 'decisions.md', '# D\n## Open\n| id | question | options |\n|---|---|---|\n'
                   '| D-01 | Keep it? | yes / no |\n## Answered\n| id | answer |\n|--|--|\n| A-01 | yes |\n')
        self.farm = {'written': time.time(), 'machines': {'alpha': {}}, 'jobs': [
            {'id': 'j1-0', 'name': 'ab1-ram', 'state': 'queued', 'owner': 'combat', 'runner': 'scene'},
            {'id': 'j1-1', 'name': 'ab2-ram', 'state': 'done', 'owner': 'combat', 'runner': 'scene'}]}
        self.write(farm, 'status.json', json.dumps(self.farm))
        self.actions = actions.Actions(self.config)

    def write(self, folder, name, text):
        with open(os.path.join(folder, name), 'w', encoding='utf-8') as f:
            f.write(text)

    def inbox(self):
        folder = os.path.join(self.config.farm, 'inbox')
        out = []
        for name in os.listdir(folder):
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                out.append((os.path.splitext(name)[1], json.load(f)))
        return out

    def test_decisions_are_read_and_answered(self):
        self.assertEqual([r['id'] for r in records.decisions(self.config)['open']], ['D-01'])
        self.actions.run('decision_note', {'id': 'D-01', 'answer': 'no,\tnot now\nA-99'}, 'test')
        self.assertEqual(records.decisions(self.config)['open'][0]['note']['answer'], 'no, not now A-99')

    def test_refused(self):
        for name, args in (('merge', {}), ('decision_note', {'id': 'D-99', 'answer': 'x'}),
                           ('slots', {'kind': 'drawn', 'value': 99}), ('slots', {'kind': '../x', 'value': 1}),
                           ('slots', {'kind': 'drawn', 'value': True}), ('slots', {'kind': 'drawn'}),
                           ('machine_pause', {'machine': 'nobody', 'on': True, 'why': 'x'}),
                           ('cancel', {'what': ''}), ('cancel', {'what': 'a'}), ('cancel', {'what': 'nothing-here'}),
                           ('again', {'id': 'j1-0'}), ('campaign_host', {'machine': 'alpha', 'on': True})):
            with self.assertRaises(actions.Refused, msg=(name, args)):
                self.actions.run(name, args, 'test')
        self.assertEqual(self.inbox(), [])
        with open(os.path.join(self.config.state, 'actions.log'), encoding='utf-8') as f:
            self.assertEqual(sum('refused' in line for line in f), 12)

    def test_what_reaches_the_scheduler(self):
        self.actions.run('machine_pause', {'machine': 'alpha', 'on': True, 'why': 'loud'}, 'test')
        self.actions.run('cancel', {'what': 'combat'}, 'test')
        self.actions.run('again', {'id': 'j1-1'}, 'test')
        got = dict(self.inbox())
        self.assertEqual(got['.pause']['machine'], 'alpha')
        self.assertEqual(got['.cancel'], 'combat')
        self.assertEqual(got['.again'], {'id': 'j1-1'})

    def test_the_scheduler_itself_cancels(self):
        sys.path.insert(0, os.path.join(ROOT, 'tools', 'farm'))
        import scheduler
        said = []
        farm = scheduler.Farm(self.config.farm, said.append)
        farm.queue = {'j1-0': {'name': 'ab1-ram', 'owner': 'combat', 'state': 'queued', 'job': {}},
                      'j2-0': {'name': 'zz1-ram', 'owner': 'other', 'state': 'queued', 'job': {}}}
        self.actions.run('cancel', {'what': 'combat'}, 'test')
        farm.take_in()
        self.assertEqual([r['state'] for r in farm.queue.values()], ['failed', 'queued'])
        self.assertEqual(said, [])          # nothing set aside

    def test_a_second_try_is_counted_from_its_own_folder(self):
        out = os.path.join(self.dir, 'out')
        for name, hours in (('s1', 1), ('s1-again1', 2)):
            os.makedirs(os.path.join(out, name))
            self.write(os.path.join(out, name), 'session.json', json.dumps({'server': 'ours', 'hours': hours}))
            self.write(os.path.join(out, name), 'server.log', '')
        record = {'job': {'runner': 'campaign'}, 'worker': 'alpha', 'state': 'done', 'out': out, 'name': 's1',
                  'started': 1, 'ended': 9, 'folders': [os.path.join(out, 's1'), os.path.join(out, 's1-again1')]}
        self.write(self.config.farm, 'queue.json', json.dumps({'c1': record}))
        self.config.campaign_hosts = {'alpha': ['', '']}
        self.assertEqual(scoreboard.Scoreboard(self.config).look()['sessions'][0]['hours'], 2)
        self.write(self.config.farm, 'queue.json', json.dumps({'c1': {k: v for k, v in record.items() if k != 'folders'}}))
        self.assertEqual(scoreboard.Scoreboard(self.config).look()['sessions'][0]['hours'], 1)

    def test_how_long_a_flight_took(self):
        d = os.path.join(self.dir, 'OBC-wt-x', 'build-win', 'fights-y', 'a1-ram-ours')
        os.makedirs(d)
        now = time.time()
        for name, at in (('first.log', now), ('console.txt', now + 100)):
            self.write(d, name, '')
            os.utime(os.path.join(d, name), (at, at))
        (_, seconds, _), = flights.Recordings(self.config).look().values()
        self.assertAlmostEqual(seconds, 100, delta=5)
        os.utime(d)                         # as when a file is added after it
        self.assertAlmostEqual(now, flights.began(d), delta=5)

    def test_every_part_is_remembered_whatever_another_waits_for(self):
        h = history.History(self.config)
        snap = lambda at, **more: {'now': at, 'starting': ['x'], 'host': {'cpu': 5}, 'pulls': {'pulls': []}, **more}
        one = {'pulls': [{'number': 1, 'state': 'open', 'title': 'first'}]}
        alarm = [{'key': 'k', 'kind': 'broken', 'title': 'late'}]
        h.note(snap(1000.0, alarms=[]))
        h.note(snap(1100.0, alarms=alarm, pulls=one))       # the first pull request there ever was
        self.assertEqual([e['text'] for e in h.events()], ['PR #1 opened: first'])
        with h.open() as db:
            self.assertEqual(db.execute("select count(*) from sample where name='cpu'").fetchone()[0], 2)
        h.note(snap(1700.0, alarms=[], pulls=one))          # that source never came: go on without it
        h.note(snap(1800.0, alarms=alarm, pulls=one))
        self.assertEqual(h.events()[0]['text'], 'late')

    def test_the_passcode_file_is_the_owners_alone(self):
        path = os.path.join(self.dir, 'code.txt')
        self.write(self.dir, 'code.txt', 'an older and longer passcode than the next one')
        os.chmod(path, 0o644)
        with auth.private(path) as f:
            f.write('new')
        self.assertEqual(flights.read_text(path), 'new')
        if os.name == 'nt':
            return                          # Windows has no such modes
        self.assertEqual(os.stat(path).st_mode & 0o777, 0o600)
        door = auth.Auth(self.config.state)
        door.sign_in(door.set_code(), 'x')
        self.assertEqual({os.stat(p).st_mode & 0o777 for p in (door.code_path, door.sessions_path)}, {0o600})

    def test_why_a_machine_is_paused_is_not_for_strangers(self):
        m = {'name': 'alpha', 'by_hand': {'since': 5, 'why': SECRET}, 'waits': 'paused by hand: ' + SECRET, 'paused': None}
        own = {'name': 'beta', 'by_hand': None, 'waits': SECRET, 'paused': SECRET}
        got = web.public({'farm': {'machines': [m, own]}, 'alarms': []})
        self.assertNotIn(SECRET, json.dumps(got))
        self.assertEqual([x['waits'] for x in got['farm']['machines']], ['paused by hand', 'takes no new work'])

    def test_a_stopped_scheduler_is_told_nothing(self):
        self.farm['written'] = time.time() - 900
        self.write(self.config.farm, 'status.json', json.dumps(self.farm))
        with self.assertRaises(actions.Refused):
            self.actions.run('cancel', {'what': 'combat'}, 'test')

    def test_slots_and_stop_mark(self):
        self.actions.run('slots', {'kind': 'undrawn', 'value': 4}, 'test')
        self.assertEqual(flights.number(os.path.join(self.config.shared, 'slots-limit-undrawn')), 4)
        stop = os.path.join(self.config.shared, 'campaign.stop')
        self.actions.run('pairs_campaign', {'on': False}, 'test')
        self.assertTrue(os.path.exists(stop))
        self.actions.run('pairs_campaign', {'on': True}, 'test')
        self.assertFalse(os.path.exists(stop))


SECRET = 'the words a session wrote'


class Door(unittest.TestCase):
    """The server as it runs, on a port of its own."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir, True)
        c = config.Config({'state': self.dir, 'shared': self.dir, 'farm': ''})
        self.door = auth.Auth(self.dir)
        self.code = self.door.set_code()
        snap = quiet()
        snap['sessions'][0].update(said={'text': SECRET}, ask={'at': NOW, 'text': SECRET}, cwd=SECRET,
                                   file={'now': SECRET}, prompt={'text': SECRET}, report={'text': SECRET})
        snap['decisions']['open'] = [{'id': 'D-1', 'question': SECRET, 'note': None}]
        snap['flights']['recent'][0]['path'] = 'C:/Users/somebody/fights'
        snap['sources']['farm']['error'] = 'OSError: C:\\Users\\somebody\\status.json'
        snap['farm']['machines'][0].update(by_hand={'why': SECRET, 'since': 1}, campaign={
            'on': True, 'live': None, 'last': {'note': SECRET, 'ended': 1}})
        snap['repo'] = {'trees': {'x': '/home/somebody/tree'}, 'main': ['1', '2', 'see C:/Users/somebody/x']}
        snap['alarms'] = alarms.look(snap, NOW)

        class Board:
            history = history.History(c)

            def snapshot(_):
                return copy.deepcopy(snap)

        Board.history.add('report', 'k', SECRET)
        app = web.App(c, Board(), self.door, actions.Actions(c))
        self.server = web.Server(('127.0.0.1', 0), app)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.host = '127.0.0.1:%d' % self.server.server_address[1]

    def ask(self, method, path, body=None, headers=None):
        c = http.client.HTTPConnection(self.host, timeout=10)
        h = {'Host': self.host, **(headers or {})}
        c.request(method, path, None if body is None else json.dumps(body), h)
        r = c.getresponse()
        data = r.read()
        c.close()
        return r.status, data, r.headers

    def post(self, path, body, **more):
        return self.ask('POST', path, body, {'Origin': 'http://' + self.host, 'Content-Type': 'application/json', **more})

    def sign_in(self):
        status, data, headers = self.post('/api/signin', {'code': self.code})
        self.assertEqual(status, 200)
        self.assertIn('HttpOnly', headers['Set-Cookie'])
        self.assertIn('SameSite=Strict', headers['Set-Cookie'])
        return headers['Set-Cookie'].split(';')[0], json.loads(data)['token']

    def test_without_sign_in_nothing_written_is_shown(self):
        for path in ('/api/state', '/api/events'):
            status, data, _ = self.ask('GET', path)
            self.assertEqual(status, 200)
            self.assertNotIn(SECRET.encode(), data, path)
        cookie, _ = self.sign_in()
        for path in ('/api/state', '/api/events'):
            self.assertIn(SECRET.encode(), self.ask('GET', path, headers={'Cookie': cookie})[1], path)

    def test_another_name_for_us_is_refused(self):
        self.assertEqual(self.ask('GET', '/api/state', headers={'Host': 'evil.example:80'})[0], 403)

    def test_acting_needs_cookie_token_and_our_origin(self):
        cookie, token = self.sign_in()
        act = {'action': 'slots', 'args': {'kind': 'drawn', 'value': 3}, 'once': 'abcdefgh-0'}
        limit = os.path.join(self.dir, 'slots-limit')
        self.assertEqual(self.post('/api/act', act)[0], 403)
        self.assertEqual(self.post('/api/act', act, Cookie=cookie)[0], 403)
        self.assertEqual(self.post('/api/act', act, **{'X-Token': token})[0], 403)
        self.assertEqual(self.post('/api/act', act, Cookie=cookie, **{'X-Token': token, 'Origin': 'http://evil.example'})[0], 403)
        self.assertEqual(self.ask('POST', '/api/act', act, {'Cookie': cookie, 'X-Token': token,
                                  'Origin': 'http://' + self.host, 'Content-Type': 'text/plain'})[0], 403)
        self.assertFalse(os.path.exists(limit))
        self.assertEqual(self.post('/api/act', act, Cookie=cookie, **{'X-Token': token})[0], 200)
        self.assertTrue(os.path.exists(limit))
        self.post('/api/signout', {}, Cookie=cookie, **{'X-Token': token})
        self.assertEqual(self.post('/api/act', act, Cookie=cookie, **{'X-Token': token})[0], 403)

    def test_no_path_of_this_pc_without_sign_in(self):
        data = self.ask('GET', '/api/state')[1]
        self.assertNotIn(b'somebody', data)
        self.assertTrue(json.loads(data)['farm']['machines'][0]['by_hand'])
        cookie, _ = self.sign_in()
        self.assertIn(b'somebody', self.ask('GET', '/api/state', headers={'Cookie': cookie})[1])

    def test_a_guessed_token_and_a_request_sent_again(self):
        cookie, token = self.sign_in()
        act = {'action': 'slots', 'args': {'kind': 'drawn', 'value': 3}, 'once': 'abcdefgh-1'}
        for guess in ('', 'x' * len(token), token[:-1], '\u00e9'):
            self.assertEqual(self.post('/api/act', act, Cookie=cookie, **{'X-Token': guess})[0], 403, guess)
        good = {'Cookie': cookie, 'X-Token': token}
        self.assertEqual(self.post('/api/act', act, **good)[0], 200)
        self.assertEqual(self.post('/api/act', act, **good)[0], 409)
        self.assertEqual(self.post('/api/act', dict(act, once=None), **good)[0], 409)
        guessed = 'openbc_mc=' + 'A' * 43
        self.assertEqual(self.post('/api/act', dict(act, once='abcdefgh-2'), Cookie=guessed, **{'X-Token': token})[0], 403)

    def test_another_site_cannot_sign_in(self):
        status = self.post('/api/signin', {'code': self.code}, Origin='http://evil.example')[0]
        self.assertEqual(status, 403)

    def test_a_new_passcode_signs_out_a_running_server(self):
        cookie, token = self.sign_in()
        time.sleep(0.05)
        auth.Auth(self.dir).set_code()              # as "passcode" does, in another process
        self.assertIsNone(self.door.check(cookie))

    def test_a_sign_in_under_way_does_not_undo_a_new_passcode(self):
        cookie, _ = self.sign_in()
        real = auth.digest

        def slow(code, salt):               # the passcode is changed while this one is checked
            auth.digest = real
            auth.Auth(self.dir).set_code()
            return real(code, salt)
        auth.digest = slow
        try:
            late, _ = self.door.sign_in(self.code, '203.0.113.7')
        finally:
            auth.digest = real
        self.assertIsNone(self.door.check(cookie))
        self.assertIsNone(self.door.check(f'{auth.COOKIE}={late}'))
        self.assertIsNone(auth.Auth(self.dir).check(cookie))

    def test_who_is_let_in(self):
        def allowed(here, client, host):
            class Request:
                connection = type('C', (), {'getsockname': lambda _: (here, 1)})()
                client_address, headers = (client, 2), {'Host': host}
                server = type('S', (), {'app': type('A', (), {'networks': [ipaddress.ip_network('192.0.2.0/24')]})()})()
            return web.Handler.allowed(Request())
        self.assertTrue(allowed('192.0.2.1', '192.0.2.50', '192.0.2.1:8790'))
        self.assertFalse(allowed('192.0.2.1', '198.51.100.7', '192.0.2.1:8790'))     # outside the home
        self.assertFalse(allowed('192.0.2.1', '192.0.2.50', 'evil.example:8790'))
        self.assertTrue(allowed('127.0.0.1', '127.0.0.1', 'localhost:8790'))
        self.assertFalse(allowed('127.0.0.1', '127.0.0.1', '192.0.2.1:8790'))

    def test_wrong_codes_lock_out(self):
        for _ in range(auth.TRIES):
            self.assertIsNone(self.door.sign_in('no', '203.0.113.9'))
        self.assertIsNone(self.door.sign_in(self.code, '203.0.113.9'))
        self.assertIsNotNone(self.door.sign_in(self.code, '203.0.113.8'))

    def test_page_and_no_other_file(self):
        self.assertEqual(self.ask('GET', '/')[0], 200)
        self.assertEqual(self.ask('GET', '/../auth.py')[0], 404)
        self.assertEqual(self.ask('GET', '/campaign')[2]['Location'], '/#campaign')


class Reading(unittest.TestCase):
    def test_transcript(self):
        d = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, d, True)
        path = os.path.join(d, 't.jsonl')
        stamp = '2026-12-28T10:00:00Z'

        def line(kind, content, **more):
            return json.dumps({'type': kind, 'timestamp': stamp, 'message': dict(
                {'content': content}, **({'id': 'm1', 'usage': {'output_tokens': 5}} if kind == 'assistant' else {})),
                **more}, separators=(',', ':')) + '\n'
        ask = line('assistant', [{'type': 'tool_use', 'id': 'u1', 'name': 'AskUserQuestion',
                                  'input': {'questions': [{'question': 'Which?'}]}}])
        with open(path, 'w', encoding='utf-8') as f:
            f.write(line('assistant', [{'type': 'text', 'text': 'Working on it'}]) + ask)
        t = sessions.Transcript(path)
        t.read()
        self.assertEqual(t.said['text'], 'Working on it')
        self.assertEqual(len(t.asks), 1)
        self.assertEqual(t.tokens()['out'], 5)          # one message in two lines counts once
        with open(path, 'a', encoding='utf-8') as f:
            f.write(line('user', [{'type': 'tool_result', 'tool_use_id': 'u1'}]) + '{"type":"assist')
        t.read()
        self.assertEqual(t.asks, {})

    def test_why_a_seat_is_empty(self):
        def queue(lanes, *states):
            return {'lanes': lanes, 'jobs': [{'state': s, 'scene': 'ram'} for s in states]}
        self.assertEqual(flights.why_empty(7, 7, [], True, []), '')
        self.assertIn('no drawn fight', flights.why_empty(7, 1, [], True, []))
        self.assertIn('no free lab', flights.why_empty(7, 1, [queue(1, 'run', 'wait')], True, []))
        self.assertIn('about to start', flights.why_empty(7, 1, [queue(2, 'run', 'wait')], True, []))
        self.assertIn('no drawn fight', flights.why_empty(7, 1, [queue(2, 'wait')], True, ['ram']))

    def test_pull_request_waits(self):
        waits, failed = repo.waits_for({'statusCheckRollup': [{'status': 'IN_PROGRESS'},
                                        {'status': 'COMPLETED', 'conclusion': 'FAILURE', 'name': 'Windows'}],
                                        'mergeable': 'CONFLICTING'})
        self.assertEqual(failed, ['Windows'])
        self.assertEqual(len(waits), 3)
        self.assertEqual(repo.waits_for({'statusCheckRollup': [{'conclusion': 'SUCCESS'}]}), ([], []))

    def test_differences_stage(self):
        row = {'id': 'A', 'status': 'In progress', 'finding': 'checked'}
        self.assertTrue(records.stage(row, {'A': 'checked'})['in_main'])
        self.assertFalse(records.stage(row, {})['in_main'])
        self.assertIsNone(records.stage(dict(row, finding=''), {}))


class VanishedBranch(unittest.TestCase):
    def test_a_branch_deleted_meanwhile_is_left_out(self):
        def gone(*args, **kwargs):
            raise subprocess.CalledProcessError(128, 'git')
        kept, repo.run = repo.run, gone
        try:
            branch = {'name': 'work/gone', 'ahead': 1, 'at': time.time(), 'unpushed': 0}
            self.assertEqual(repo.unshipped(type('C', (), {'repo': '.'}), [branch], []), [])
        finally:
            repo.run = kept


class Pulls(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir, True)
        kept = repo.run
        self.addCleanup(setattr, repo, 'run', kept)

    def test_all_open_ones_are_listed(self):
        def answer(command, where):
            if command[0] != 'gh':
                return ''
            some = range(1, 41) if 'open' in command else range(41, 56)
            return json.dumps([{'number': n, 'title': 't', 'headRefName': 'b', 'headRefOid': 'c', 'statusCheckRollup': [],
                                'state': 'OPEN' if 'open' in command else 'MERGED'} for n in some])
        repo.run = answer
        got = repo.pulls(type('C', (), {'repo': '.'}))['pulls']
        self.assertEqual((len(got), sum(p['state'] == 'open' for p in got), got[0]['number']), (55, 40, 55))

    def test_one_head_not_fetched_hides_no_other(self):
        def git(*args):
            return subprocess.run(['git', '-C', self.dir, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid', *args],
                                  capture_output=True, text=True, check=True).stdout.strip()
        git('init', '-q', '-b', 'main')
        git('commit', '-q', '--allow-empty', '-m', 'a')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        git('checkout', '-q', '-b', 'work/x')
        git('commit', '-q', '--allow-empty', '-m', 'b')
        branch = {'name': 'work/x', 'ahead': 1, 'at': time.time(), 'unpushed': 1}
        pull = lambda head: {'state': 'open', 'head': head, 'branch': 'other'}
        config_ = type('C', (), {'repo': self.dir})
        self.assertEqual(repo.unshipped(config_, [branch], [pull('1' * 40), pull(git('rev-parse', 'HEAD'))]), [])
        self.assertEqual(len(repo.unshipped(config_, [branch], [pull('1' * 40)])), 1)


class Waiting(unittest.TestCase):
    def test_waiting_for_another_source_is_not_a_fault(self):
        def not_yet():
            raise board.NotYet()
        source = board.Source('x', 'x', 90, not_yet)
        source.turn()
        self.assertIsNone(source.error)
        self.assertEqual(source.at, 0.0)
        self.assertLess(source.every - source.took, 5)


class Telemetry(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.path = os.path.join(self.dir, 'reader.json')
        with open(self.path, 'w', encoding='utf-8') as f:
            json.dump({'url': 'http://store.invalid:1', 'user': 'r', 'password': 'hidden-word'}, f)

    def test_a_full_store_is_an_alarm(self):
        row = {'room_bytes': '5', 'ours_bytes': '99', 'cap_bytes': '100', 'stopped': 1}
        got = telemetry.look(self.path, lambda request, timeout: io.BytesIO(json.dumps({'data': [row]}).encode()))
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:stopped'])
        self.assertTrue(web.public({'telemetry': got, 'alarms': []})['telemetry']['full'])    # also signed out
        got['full'] = False
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:full'])
        got['ours_bytes'] = 1
        self.assertEqual(list(alarms.of_telemetry({'telemetry': got}, 0)), [])

    def test_the_password_follows_no_redirect(self):
        asked = []

        class Elsewhere(http.server.BaseHTTPRequestHandler):
            def do_POST(self):
                asked.append(self.path)
                self.rfile.read(int(self.headers.get('Content-Length') or 0))
                self.send_response(302 if self.path == '/' else 200)
                self.send_header('Location', '/other')
                self.end_headers()

            do_GET = do_POST

            def log_message(self, *_):
                pass
        server = http.server.HTTPServer(('127.0.0.1', 0), Elsewhere)
        self.addCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.shutdown)
        with open(self.path, 'w', encoding='utf-8') as f:
            json.dump({'url': f'http://127.0.0.1:{server.server_address[1]}/', 'user': 'r', 'password': 'p'}, f)
        with self.assertRaises(RuntimeError) as caught:
            telemetry.look(self.path)
        self.assertEqual((asked, str(caught.exception)), (['/'], 'the store answered 302'))

    def test_a_failure_names_neither_address_nor_password(self):
        def down(request, timeout):
            raise OSError('cannot reach store.invalid with hidden-word')
        with self.assertRaises(RuntimeError) as caught:
            telemetry.look(self.path, down)
        self.assertNotIn('store.invalid', str(caught.exception))
        self.assertNotIn('hidden-word', str(caught.exception))


class Build(unittest.TestCase):
    def test_what_a_check_said(self):
        good = 'build rc=0\nsuites: 20 ok: 20\non Windows: 3 of 3 run, ok: 3\nCHECK GOOD\n'
        got = builds.check_result(good, 'bash shared/check.sh /x/OBC-wt-combat')
        self.assertEqual((got['ok'], got['what'], got['lines']), (True, 'combat', []))
        bad = 'a.c:3: error: no\nsuites: 20 ok: 19\nCHECK NOT GOOD (see above)\n'
        got = builds.check_result(bad)
        self.assertFalse(got['ok'])
        self.assertEqual(got['lines'], ['a.c:3: error: no'])
        source = '[ $good = 1 ] && { echo "CHECK GOOD"; exit 0; }'
        self.assertIsNone(builds.check_result(source, 'cat check.sh'))
        self.assertIsNone(builds.check_result('CHECK GOOD', 'echo'))

    def test_the_recorded_checks_and_what_a_session_saw(self):
        text = ('1000\tOBC-wt-combat\tabc1234\tnot good\t57 ok: 56\t36 of 36 run, ok: 36\t90\tall\n'
                '2000\tOBC-wt-m0\tabc1234+\tgood\t1 ok: 1\t0 of 0 run, ok: 0\t20\ttest_x\nhalf a li')
        written = builds.recorded_checks(text)
        self.assertEqual([(c['what'], c['ok'], c['full']) for c in written], [('combat', False, True), ('m0', True, False)])
        seen = [{'at': 1010, 'ok': False, 'suites': 'suites: 57 ok: 56', 'session': 's', 'lines': ['FAIL'], 'windows': ''},
                {'at': 10, 'ok': True, 'suites': '', 'session': 'old', 'lines': [], 'windows': ''}]
        got = builds.joined(written, seen)
        self.assertEqual([(c['at'], c['session'], c['lines']) for c in got], [(2000, '', []), (1000, 's', ['FAIL']), (10, 'old', [])])

    def test_flights_and_machines_by_build(self):
        state = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, state)
        os.makedirs(os.path.join(state, 'f'))
        with open(os.path.join(state, 'f', 'run.json'), 'w', encoding='utf-8') as f:
            json.dump({'server': 'ours', 'openbc_build': 'next 8f663ba 4933502ab806'}, f)
        b = builds.Builds(type('C', (), {'state': state, 'shared': state}))
        ends = {os.path.join(state, 'f'): (100.0, 30.0, False)}
        jobs = {'jobs': [{'build': 'next 8f663ba', 'server': 'ours', 'state': 'leased', 'machine': 'alpha'},
                         {'build': 'next 8f663ba', 'server': 'stock', 'state': 'leased', 'machine': 'gamma'},
                         {'build': 'next 8f663ba', 'server': 'stock', 'state': 'done', 'machine': 'alpha', 'ended': 9}]}
        check = {'name': 's', 'checks': [{'at': time.time(), 'ok': True}]}
        got = b.look([check], ends, jobs, {'beta': 'camp-1'})
        self.assertEqual((got['machines'].get('gamma'), got['machines']['alpha']['last']), (None, ''))   # the original's
        one = next(u for u in got['used'] if u['build'] == 'next 8f663ba')
        self.assertEqual((one['flying'], one['done'], one['recorded'], one['machines']), (1, 0, 1, ['alpha']))
        self.assertEqual(got['machines']['beta']['now'], ['camp-1'])
        self.assertEqual(len(builds.Builds(type('C', (), {'state': state, 'shared': state})).checks), 1)    # kept

    def test_a_broken_main_is_an_alarm(self):
        snap = {'main': {'commits': [{'sha': 'abc', 'at': 1, 'checks': [{'name': 'Linux', 'state': 'failure'}]}]}}
        self.assertIn('main:abc', [a['key'] for a in alarms.of_code(snap, time.time())])

    def test_why_a_check_failed_is_not_told_without_sign_in(self):
        snap = {'alarms': [], 'builds': {'checks': [{'ok': False, 'lines': ['secret words']}]},
                'telemetry': {'builds': [{'said': 'secret words'}]}}
        self.assertNotIn('secret', json.dumps(web.public(snap)))


if __name__ == '__main__':
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors) - len(done.skipped)
    print(f'{good}/{done.testsRun} passed')
    sys.exit(good != done.testsRun)
