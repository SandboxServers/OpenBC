"""The mission control page: what it calls broken, what it may do, and who may read what.
    python tests/test_mission_control.py
Each alarm is shown both ways: the trouble raises it, and the same state without the trouble
does not."""
import collections
import concurrent.futures
import contextlib
import copy
import functools
import gzip
import http.client
import http.server
import importlib.util
import io
import ipaddress
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import types
import unittest
import unittest.mock
import urllib.error
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

from mission_control import actions, alarms, asked, auth, battle, board, builds, clashes, config, evidence, flights, handover, history, machines, outcomes, public, records, repo, scoreboard, seen, sessions, standing, telemetry, views, web  # noqa: E402

# The board runs git below the others' priority, so as not to disturb flights. On a full machine such a git may wait for
# minutes, and here it is its answer that counts.
repo.LOW = repo.NO_WINDOW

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
        'flights': {'queues': [{'jobs': [{'name': 'a1-ram-ours', 'state': 'run', 'elapsed': 100, 'typical': 120, 'limit': 600, 'asked': 0}]}],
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

    def test_drawn_seats_are_told_only_where_they_are_known(self):
        seats = lambda info, free, on=1: machines.drawn_seats(info, free, on)['of']
        self.assertEqual([seats({'slots': 0}, 3), seats({'slots': 8}, 3), seats({'slots': 8, 'drawn': 2}, 3), seats({'slots': 8, 'drawn': 0}, 3), seats({}, 3), seats({'slots': 0}, None)],
                         [4, None, 2, 1, None, None])

    def test_all_machines_silent_at_once_is_one_alarm_of_the_scheduler(self):
        snap = quiet()
        m = snap['farm']['machines'][0]
        m['heard'] = NOW - 200
        snap['farm']['machines'].append(dict(m, name='beta', heard=NOW - 170))
        snap['farm']['refused'] = {'at': NOW - 5, 'said': "KeyError('runner')"}
        self.assertEqual(keys(snap), {'handsout'})
        self.assertIn("KeyError('runner')", next(a for a in alarms.look(snap, NOW))['detail'])
        self.assertNotIn('KeyError', json.dumps(web.public(dict(snap, alarms=alarms.look(snap, NOW)))))
        snap['farm']['machines'][1]['heard'] = NOW - 5
        self.assertEqual(keys(snap), {'lost:alpha'})

    def test_a_machine_that_is_off_on_purpose_is_no_alarm(self):
        snap = quiet()
        m = snap['farm']['machines'][0]
        held = {'why': 'lent out', 'since': NOW - 9000}
        m.update(heard=NOW - 9000, flying=0, by_hand=held, campaign={'on': True, 'live': None, 'last': None})
        self.assertEqual(keys(snap), set())
        m.update(flying=1)                                      # something of ours still flies there: its silence is a fault
        self.assertEqual(keys(snap), {'lost:alpha'})
        m.update(flying=0, by_hand=dict(held, only='one'))      # lent for one piece of work: it should be heard ...
        self.assertEqual(keys(snap), {'lost:alpha'})
        m.update(heard=NOW - 5)                                 # ... but owes no campaign
        self.assertEqual(keys(snap), set())
        m.update(by_hand=None)
        self.assertEqual(keys(snap), {'campaign:alpha'})
        # Work that only this machine could take is told.
        m.update(heard=NOW - 9000, by_hand=held)
        snap['farm']['stuck'] = [{'why': w, 'jobs': n, 'owner': 'x'} for w, n in
                                 (('only alpha, beta could take it: not heard from, or paused', 3), ('only alpha-2 could take it: paused', 4), ('waits: alpha', 5))]
        self.assertEqual([(a['kind'], a['key'], a['title'][:26]) for a in alarms.look(snap, NOW)], [('watch', 'paused:alpha', '3 waiting flights could go')])

    def test_all_the_others_silent_is_the_scheduler_though_one_is_off(self):
        snap = quiet()
        m = snap['farm']['machines'][0]
        m['heard'] = NOW - 200
        off = dict(m, name='gamma', heard=NOW - 9000, flying=0, by_hand={'why': '', 'since': 1}, campaign={'on': False, 'live': None, 'last': None})
        snap['farm']['machines'] += [dict(m, name='beta'), off]
        self.assertEqual(keys(snap), {'handsout'})

    def test_campaigns_that_fly_an_old_build_are_told(self):
        was = {'name': 'main-abcdef1', 'on': True, 'missing': 3, 'since': NOW - 13 * 3600}
        self.raised('old-build', lambda s: s.update(campaign_build=was))
        for change in ({'on': False}, {'missing': 0, 'since': 0}, {'missing': None}, {'since': NOW - 11 * 3600}):
            self.assertEqual(keys(dict(quiet(), campaign_build=dict(was, **change))), set(), change)

    def test_what_the_campaigns_build_lacks_is_counted_by_merges_that_change_the_server(self):
        with tempfile.TemporaryDirectory() as d:
            env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM='1')
            def git(*args, at=1000):
                return subprocess.run(['git', '-c', 'user.name=x', '-c', 'user.email=x@x', '-c', 'commit.gpgsign=false', *args], cwd=d, check=True, capture_output=True, text=True,
                                      env=dict(env, GIT_COMMITTER_DATE=f'@{at} +0000', GIT_AUTHOR_DATE=f'@{at} +0000')).stdout.strip()
            def change(path, at, branch=''):
                if branch:
                    git('checkout', '-q', '-b', branch)
                os.makedirs(os.path.dirname(os.path.join(d, path)), exist_ok=True)
                with open(os.path.join(d, path), 'a') as f:
                    f.write('x\n')
                git('add', '.')
                git('commit', '-q', '-m', path, at=at)
                if branch:
                    git('checkout', '-q', 'main')
                    git('merge', '-q', '--no-ff', '-m', branch, branch, at=at + 50)
            git('init', '-q', '-b', 'main')
            change('src/a.c', 1000)
            first = git('rev-parse', 'HEAD')[:8]
            change('docs/a.md', 2000, 'words')
            change('src/a.c', 3000, 'one')
            change('data/b.json', 4000, 'two')
            git('update-ref', 'refs/remotes/origin/main', 'HEAD')
            c = type('C', (), {'repo': d, 'farm': d})
            def told(name, on=True):
                with open(os.path.join(d, 'campaign.json'), 'w') as f:
                    json.dump({'build': {'name': name}, 'hosts': {'alpha': {'on': on}}}, f)
                got = builds.campaign_build(c)
                return got['on'], got['missing'], got['since']
            self.assertEqual(told('main-' + first), (True, 2, 3050))
            self.assertEqual(told('main-' + git('rev-parse', 'HEAD')[:8], False), (False, 0, 0))
            self.assertEqual([told(n)[1] for n in ('trial-' + first, 'main-0000000', '')], [None] * 3)
            # a build with more in it than main had: counted from where it left main, and said to be beside it
            self.assertEqual(told('main-' + first + '-wreck-warp'), (True, 2, 3050))
            git('checkout', '-q', '-b', 'own', first)
            with open(os.path.join(d, 'src/a.c'), 'a') as f:
                f.write('own\n')
            git('commit', '-q', '-a', '-m', 'own', at=3500)
            own = git('rev-parse', 'HEAD')[:8]
            git('checkout', '-q', 'main')
            self.assertEqual([builds.behind(c, x) for x in (own, first)], [{'missing': 2, 'since': 3050, 'beside': True}, {'missing': 2, 'since': 3050, 'beside': False}])
            # and the pages written out of the records
            self.assertIsNone(builds.ages(c, None)['pages'])
            change('docs/validation/STATUS.md', 5000, 'pages')
            change('docs/validation/runs.csv', 6000, 'records')
            git('update-ref', 'refs/remotes/origin/main', 'HEAD')
            live = lambda build, server: {'campaign': {'live': {'build': build, 'server': server}}}
            got = builds.ages(c, {'machines': [live('main-' + first, 'ours'), live('main-' + first, 'ours'), live('other', 'original'), {'campaign': {'live': None}}]})
            self.assertEqual(got, {'pages': {'made': 5050, 'newer': 1}, 'flying': [{'name': 'main-' + first, 'machines': 2, 'missing': 2, 'since': 3050, 'beside': False}]})

    def test_the_schedulers_last_refusal_is_read_from_its_log(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertIsNone(machines.refusal(d))
            with open(os.path.join(d, 'scheduler.log'), 'w') as f:
                f.write("2026-01-02 03:04:05 refused POST /v1/poll: KeyError('a')\n2026-01-02 03:04:09 j-1 on alpha: done, rc=0\n")
            self.assertEqual(machines.refusal(d)['said'], "KeyError('a')")

    def test_scheduler_stopped_says_that_and_not_that_all_machines_are_gone(self):
        snap = quiet()
        snap['farm']['written'] = NOW - 600
        snap['farm']['machines'][0]['heard'] = NOW - 600
        self.assertEqual(keys(snap), {'scheduler'})
        snap['farm']['refused'] = {'at': NOW - 5, 'said': "KeyError('worker')"}
        self.assertIn("KeyError('worker')", alarms.look(snap, NOW)[0]['detail'])
        self.assertNotIn('KeyError', json.dumps(web.public(dict(snap, alarms=alarms.look(snap, NOW)))))

    def test_old_figures_make_no_flight_of_the_farm_too_long(self):
        for where, old, found in (('farm', 3, True), ('farm', 600, False), ('this-pc', 600, True)):
            snap = quiet()
            snap['farm']['written'] = NOW - old
            snap['flights']['queues'][0]['where'] = where
            snap['flights']['queues'][0]['jobs'][0].update(elapsed=2000)
            self.assertEqual(any(k.startswith('stuck:') for k in keys(snap)), found, (where, old))
            self.assertNotIn('nothing-ends', keys(snap))
            snap['flights']['recent'][0]['end'] = NOW - 1500
            self.assertEqual('nothing-ends' in keys(snap), found, (where, old))

    def test_a_flight_planned_for_longer_is_not_too_long_before_that(self):
        for usual, minutes, elapsed, found in ((None, 60, 3500, False), (None, 60, 3700, True), (60, 60, 3500, False),
                                               (60, 30, 700, True), (60, None, 700, True), (400, 30, 1100, False), (None, 'x', 500, False)):
            snap = quiet()
            snap['flights']['recent'][0]['end'] = NOW - 1500
            snap['flights']['queues'][0]['jobs'][0].update(flights.bounds(usual, minutes), elapsed=elapsed)
            snap['flights']['queues'][0]['jobs'][0]['typical'] = usual or 60
            self.assertEqual('stuck:a1-ram-ours' in keys(snap), found, (usual, minutes, elapsed))
            self.assertEqual('nothing-ends' in keys(snap), minutes == 60 and found, (usual, minutes, elapsed))

    def test_a_scene_without_history_is_measured_by_all_the_others(self):
        self.assertEqual(flights.bounds(None, None, 400), {'typical': 400, 'limit': 1200, 'asked': 0})
        self.assertEqual(flights.bounds(None, 60, 400), {'typical': 3600, 'limit': 3600, 'asked': 3600})
        self.assertEqual(flights.bounds(100, None, 400), {'typical': 100, 'limit': 600, 'asked': 0})
        self.assertEqual(flights.bounds(None), {'typical': None, 'limit': 600, 'asked': 0})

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
        self.write(self.config.farm, 'queue.json', json.dumps({'c1': dict(record, job=dict(record['job'], mod='bcr'))}))
        self.assertEqual(scoreboard.Scoreboard(self.config).look()['sessions'], [])     # it says nothing about the stock game

    def test_a_session_counts_for_the_server_that_really_ran(self):
        """Every job of the campaign says 'ours'; the session draws its server itself."""
        out = os.path.join(self.dir, 'ran')
        os.makedirs(os.path.join(out, 's1'))
        self.write(os.path.join(out, 's1'), 'session.json', json.dumps({'server': 'original', 'hours': 3, 'ended': 'the server ended with 3221225477'}))
        record = {'job': {'runner': 'campaign', 'server': 'ours', 'build': 'b1'}, 'worker': 'alpha', 'state': 'failed', 'out': out, 'name': 's1', 'started': 1, 'ended': 9}
        self.config.campaign_hosts = {'alpha': ['', '']}
        for live in ({}, {'server': 'ours'}):               # the session's own record goes before what was told on the way
            self.write(self.config.farm, 'queue.json', json.dumps({'c1': dict(record, live=live)}))
            s = scoreboard.Scoreboard(self.config).look()['sessions'][0]
            self.assertEqual((s['server'], s['asked'], s['server_end']), ('original', 'ours', 'ended'))
        # Just handed out: it has told nothing, so it is neither the one nor the other.
        self.write(self.config.farm, 'queue.json', json.dumps({'c2': dict(record, name='s2', state='leased', ended=None)}))
        with unittest.mock.patch.object(scoreboard.Scoreboard, 'fetch', lambda *a: os.path.join(out, 'none')):
            s = scoreboard.Scoreboard(self.config).look()['sessions'][0]
        self.assertEqual((s['server'], s['asked'], s['count']), (None, 'ours', None))
        self.assertEqual([flights.server_of(j) for j in ({'server': 'ours', 'live': {'server': 'original'}}, {'server': 'stock'}, {'server': 'ours', 'live': None}, {'server': 'ours', 'live': {'server': 'x'}})],
                         ['original', 'stock', 'ours', 'ours'])

    def test_how_long_an_original_game_lasted(self):
        """From its own log: the wait for the next game is nobody's time, nor is that of one that never had a ship."""
        home = os.path.join(self.dir, 's')
        os.makedirs(home)

        def game(name, start, ship=None, word=None, end=None):
            rows = [(start, 'state\tstarted'), (start + 1, 'message\t32'), (ship and start + 2, 'parts\t9'), (ship, 'state\tflying'), (ship and ship + 1, 'parts\t2'), (word, 'message\t7'), (end, 'ship\tWatcher')]
            self.write(home, name, ''.join(f'{i}\t{at}\t{what}\n' for i, (at, what) in enumerate(rows) if at) + '9\t12')
        info = {'began': 1000, 'flown seconds': 7200, 'counts': {'watcher lost': 1, 'second lost': 1}}
        game('watcher.log', 1000, 1010, 2010, 2011)             # lost; the next one comes half an hour later
        game('watcher2.log', 3810, 3820, 8190, 8199)            # there to the end
        game('second.log', 1100, 1110, 1410, 1412)              # left on purpose
        game('second2.log', 1500, 1510, 1810, 4000)             # the server had dropped it long before
        game('second3.log', 4100)                               # never got a ship
        self.write(home, 'second4.log', '1\t4200\tstate\tchoosing a ship\n2\t4201\tparts\t9\n3\t4900\tmessage\t7\n')     # nor this one, though it saw the others'
        self.write(home, 'server.log', '')
        self.write(home, 'watcher.txt', '')
        count = lambda **more: scoreboard.lives({**info, **more}, scoreboard.Logs(home, '*.log'))
        self.assertEqual({k: sorted(v) if k == 'aboard' else v for k, v in count().items()}, {'aboard': [300, 300, 1000, 4370], 'lost': 2, 'never': 2})
        self.assertEqual(count(counts={'second lost': 3})['lost'], 4)       # ended by themselves, which only the session knows
        self.assertEqual(count(counts={'watcher lost': 0})['lost'], 2)      # a second watcher came, so the first was lost
        self.assertEqual(count(counts={'watcher lost': 2})['lost'], 3)      # lost just before the end, too late for another
        self.assertEqual(count(**{'flown seconds': 9000}, counts={'watcher lost': 2})['lost'], 3)       # silent and recorded is one loss
        self.write(home, 'watcher3.log', '1\t8195\tmessage\t32\n2\t8196\tstate\tflying\n3\t8198\tparts\t1\n')       # crashed with its ship, before another word
        got = count(counts={'watcher lost': 3})
        self.assertEqual((sorted(got['aboard']), got['lost'], got['never']), ([0, 300, 300, 1000, 4370], 4, 2))
        self.write(home, 'watcher3.log', '2\t8196\tstate\tflying\n3\t8198\tparts\t1\n')                            # no word on record at all
        self.assertIsNone(count())
        os.remove(os.path.join(home, 'watcher3.log'))
        for more in ({'speed': 4}, {'began': None}, {'flown seconds': None}):
            self.assertIsNone(count(**more), more)
        # A newer record names the lost ones, also one whose silence was too short to tell; one without a ship stays out.
        named = [{'who': 'watcher', 'log': 'watcher.log'}, {'who': 'second', 'log': 'second.log'}, {'who': 'second', 'log': 'second3.log'}]
        self.assertEqual(count(lost=named)['lost'], 3)                      # and second2, which nobody noticed
        self.assertEqual(count(lost=[])['lost'], 2)
        os.makedirs(home + '/none')
        self.assertIsNone(scoreboard.lives(info, scoreboard.Logs(home + '/none', '*.log')))

    def test_a_session_we_cut_off_lost_nothing_by_its_end(self):
        home = os.path.join(self.dir, 'cut')
        os.makedirs(home)

        def game(name, *rows):
            self.write(home, name, ''.join(f'1\t{at}\t{what}\n' for at, what in rows))
        info = {'began': 1000, 'flown seconds': 5000, 'counts': {}, 'ended': 'the server ended with 1'}
        cut = {**info, 'cut off by us': 'cut off by us'}
        game('watcher.log', (1010, 'state\tflying'), (5000, 'message\t7'), (5001, 'ship\tWatcher'))
        lost = lambda of: scoreboard.lives(of, scoreboard.Logs(home, '*.log'))['lost']
        self.assertEqual((lost(info), lost(cut)), (1, 0))                   # the record was closed long after the games
        game('watcher2.log', (5095, 'state\tstarted'))
        self.assertEqual(lost(cut), 1)                                      # lost before the cut: another had to come
        self.assertEqual((scoreboard.server_end(info), scoreboard.server_end(cut)), ('ended', 'stopped'))

    def test_losses_of_the_game_that_comes_and_goes_are_matched_one_by_one(self):
        home = os.path.join(self.dir, 'second')
        os.makedirs(home)

        def game(name, *rows):
            self.write(home, name, ''.join(f'1\t{at}\t{what}\n' for at, what in rows))
        info = {'began': 1000, 'flown seconds': 5000}
        lost = lambda n, **more: (lambda d: (d['lost'], d['never']))(scoreboard.lives({**info, 'counts': {'second lost': n}, **more}, scoreboard.Logs(home, '*.log')))
        game('second.log', (1010, 'state\tflying'), (2000, 'message\t7'), (2001, 'ship\tSecond'))                 # crashed: only the count knows
        game('second2.log', (5000, 'state\tflying'), (5930, 'message\t7'), (6000, 'ship\tSecond'))                # silent at the very end: only its log knows
        self.assertEqual(lost(1), (2, 0))
        self.assertEqual(lost(0), (1, 0))                                   # then the first left on purpose
        self.assertEqual(lost(0, lost=[{'who': 'second', 'log': 'second.log'}]), (2, 0))
        game('second2.log', (4000, 'state\tflying'), (4900, 'message\t7'), (4990, 'ship\tSecond'))                # silent, and noted for it
        self.assertEqual((lost(1), lost(2)), ((1, 0), (2, 0)))
        game('second2.log', (4000, 'message\t32'), (4090, 'act\tfly 100'))                                        # noted, but it never had a ship
        self.assertEqual((lost(1), lost(2)), ((0, 1), (1, 1)))

    def test_the_newest_build_that_flew_enough_is_told(self):
        def s(started, build, hours, server='ours', up=False, lost=0):
            told = {'aboard': [3600 * h for h in hours], 'lost': lost, 'never': 1} if hours else None
            return {'started': started, 'build': build, 'lives': told, 'server': server, 'up': up}
        some = [s(1, 'old', [2] * 6), s(2, 'mid', [1] * 6, lost=1), s(3, 'mid', [1] * 5, lost=2), s(4, 'mid', None), s(5, 'new', [1]),
                s(6, 'mid', None, up=True), s(7, 'other', [99], 'original')]
        self.assertEqual(scoreboard.clients(some), {'longest': 7200, 'build': 'mid', 'last': 3, 'seconds': 39600, 'lost': 3, 'never': 2, 'unknown': 1})
        self.assertIsNone(scoreboard.clients(some[4:]))

    def test_the_records_come_from_the_highest_branch(self):
        behind = {'origin/work/pr-261'}
        said = {'refs/remotes/': 'origin/work/pr-9\norigin/work/pr-261\norigin/work/next\norigin/work/pr-14\norigin/work/pr-13\n', 'refs/heads/': 'work/pr-15\nwork/pr-2x\nwork/pr-261\n'}
        with unittest.mock.patch.object(records, 'run', lambda cmd, repo: ''.join(v for k, v in said.items() if any(c.startswith(k) for c in cmd))), \
                unittest.mock.patch.object(records, 'leading', lambda config, ref: ref if ref not in behind else 'origin/main'):
            self.assertEqual(records.newest_ref(self.config), 'origin/work/pr-14')
            self.assertEqual(records.not_uploaded(self.config, 'origin/work/pr-14'), 'work/pr-15')
            self.assertEqual(records.not_uploaded(self.config, 'origin/work/pr-15'), '')
            said['refs/remotes/'] = ''
            self.assertEqual(records.newest_ref(self.config), 'origin/main')

    def test_closed_checks_that_wait_for_the_proof_of_a_pilot(self):
        """Counted as STATUS.md counts them: both pages say the same number."""
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
        import validation
        said = "Alike. Waits, waiting for the pilot's proof (a and b)."
        rows = [{'id': i, 'status': s, 'evidence': e} for i, s, e in (('A', 'Matched', said), ('B', 'Proven', 'Alike.'), ('C', 'In progress', said), ('D', 'Deviation', said), ('E', 'Proven', None))]
        self.assertEqual(records.waiting(rows), 2)
        self.assertIn(f' {records.waiting(rows)} of the closed ones wait', validation.pilot_waiting(rows))
        self.assertEqual(records.waiting(rows[1:3]), 0)

    def test_what_the_closed_checks_are_worth(self):
        rows = [{'id': i, 'status': s} for i, s in (('A', 'Proven'), ('B', 'Matched'), ('C', 'Deviation'), ('D', 'Different'), ('E', 'Open'), ('F', 'In progress'), ('G', 'Inconclusive'))]
        s = standing.split(rows)
        self.assertEqual({k: ''.join(v) for k, v in s.items()}, {'closed': 'ABC', 'partly': 'FG', 'different': 'D', 'open': 'E', 'approved': 'C'})
        job = lambda scene, checks, **more: {'scene': scene, 'checks': checks, 'drawn': False, 'also needs': [], 'waits': None, **more}
        jobs = [job('ram', ['B']), job('tow', ['C'], drawn=True), job('late', ['D'], waits="waits for the scene's proof"), job('turn', ['E'], **{'also needs': ['turn_hits.py']})]
        old = lambda i, *scenes: {'id': i, 'state': 'old', 'by': 'pairs', 'renew': [{'scene': x} for x in scenes]}
        self.assertEqual([standing.way(c, jobs) for c in (old('B', 'ram 1 abc'), old('B', 'ram 1 abc', ''), old('C', 'tow 1 x'), old('D', 'late 1 x'), old('E', 'turn 1 x'), old('Z'))],
                         ['alone', None, 'screen', 'proof', None, None])
        got = standing.reckon({'made': 5, 'targets': [{'target': 'abc', 'jobs': jobs, 'checks': [{'id': 'A', 'state': 'holds', 'by': 'test'}, {'id': 'G', 'state': 'ground', 'by': 'statistics'}, old('B', 'ram 1 x')]}]})
        self.assertEqual({k: (c['stands'], c['way']) for k, c in got['checks'].items()}, {'A': (True, 'itself'), 'G': (True, None), 'B': (False, 'alone')})
        self.assertEqual((got['main']['commit'], got['builds']), ('abc', [{'commit': 'abc', 'states': {'A': 'holds', 'G': 'ground', 'B': 'old'}}]))

    def test_the_closed_checks_are_told_for_each_build(self):
        target = lambda commit, name, **states: {'target': commit, 'name': name, 'jobs': [], 'checks': [{'id': k, 'state': v, 'by': 'pairs'} for k, v in states.items()]}
        f, a, b = 'f' * 40, 'a' * 40, 'b' * 40
        got = standing.reckon({'made': 5, 'targets': [target(f, f, A='holds', B='ground', C='old', D='differs', X='holds'), target(a, 'main', A='old'), target(b, 'before', A='unknown'), target(f, 'before')]})
        self.assertEqual(got['main']['commit'], a)                      # not the merge asked for last
        told = standing.builds(got, ['A', 'B', 'C', 'D', 'E'], f, a, {a: (7, 'A title')})
        self.assertEqual([(x['commit'], x['pr'], x['title'], x['frozen'], x['main']) for x in told],
                         [('f' * 8, None, '', True, False), ('a' * 8, 7, 'A title', False, True), ('b' * 8, None, '', False, False)])
        self.assertEqual([[x[k] for k in ('holding', 'holds', 'ground', 'old', 'differs', 'unknown', 'unsaid')] for x in told],
                         [[2, 1, 1, 1, 1, 0, 1], [0, 0, 0, 1, 0, 0, 4], [0, 0, 0, 0, 0, 1, 4]])     # X is not closed, E not seen yet
        self.assertEqual(told[0]['which'], {'old': ['C'], 'differs': ['D'], 'unknown': []})
        self.assertEqual(standing.builds({}, ['A'], f, a, {}), [])      # an answer kept from before builds were told

    def test_the_merges_before_the_newest_are_asked_about_too(self):
        config = types.SimpleNamespace(state=os.path.join(self.dir, 'me'), repo='', shared=os.path.join(self.dir, 'none'))
        log = ''.join(f'{c * 40}\x1f{s}\x1f{b}\x1e\n' for c, s, b in (('a', 'Merge pull request #9 from x/y', 'Nine\n\nmore'), ('b', 'By hand', ''), ('c', 'Merge pull request #8 from x/z', '')))
        with unittest.mock.patch.object(standing, 'run', lambda cmd, repo: log), \
                unittest.mock.patch.object(standing.subprocess, 'run', return_value=types.SimpleNamespace(returncode=1, stderr='no')) as ran:
            s = standing.Standing(config)
            self.assertEqual(s.merges(), {'a' * 40: (9, 'Nine'), 'b' * 40: (None, 'By hand'), 'c' * 40: (8, '')})
            self.assertRaises(RuntimeError, s.evidence)
        words = ran.call_args[0][0]
        self.assertEqual([w for w, before in zip(words[1:], words) if before == '--also'], ['before=' + 'b' * 40, 'before=' + 'c' * 40])

    def test_each_day_new_reopened_and_renewed(self):
        got = standing.by_day([('2026-01-01', {'a', 'b'}), ('2026-01-03', {'b', 'c', 'd'}), ('2026-01-03', {'a', 'b', 'c', 'd'}), ('2026-01-04', {'b', 'c', 'd'})],
                              {'2026-01-03': {'b': False, 'c': True}, '2026-01-04': {'b': True, 'c': False, 'd': True}}, '2026-01-05')
        row = lambda d, new, again, reopened, net, renewed=None, grew_old=None: dict(day='2026-01-0' + d, new=new, again=again, reopened=reopened, net=net, renewed=renewed, grew_old=grew_old)
        self.assertEqual(got, [row('5', 0, 0, 0, 0), row('4', 0, 0, 1, -1, 1, 1), row('3', 2, 1, 1, 2), row('1', 2, 0, 0, 2)])

    def test_another_frozen_build_is_not_told_as_checks_that_grew_old(self):
        stood = {'2026-01-01': {'a': True, 'b': False}, '2026-01-02': {'a': False, 'b': True}, '2026-01-03': {'a': True, 'b': True}}
        told = lambda on: [(r['renewed'], r['grew_old']) for r in standing.by_day([], stood, '2026-01-03', on=on)]
        self.assertEqual(told({}), [(1, 0), (1, 1)])
        self.assertEqual(told({'2026-01-02': 'f', '2026-01-03': 'f'}), [(1, 0), (None, None)])      # the 2nd keeps its line
        self.assertEqual(told({'2026-01-03': 'f'}), [(None, None), (1, 1)])                   # today has one all the same
        self.assertEqual(told({d: 'f' for d in stood}), [(1, 0), (1, 1)])

    def test_the_reckoning_is_kept_and_not_asked_for_twice(self):
        report = {'made': 1e9, 'targets': [{'target': 'abc', 'jobs': [], 'checks': [{'id': 'A', 'state': 'holds', 'by': 'test', 'status': 'Proven'},
                                                                                      {'id': 'D', 'state': 'old', 'by': 'pairs', 'status': 'Different'}]}]}
        config, asked = types.SimpleNamespace(state=os.path.join(self.dir, 'st'), repo='', shared=os.path.join(self.dir, 'sh')), []
        os.makedirs(config.shared)
        s = standing.Standing(config, ask=lambda: asked.append(1) or report)
        s.make()
        self.assertEqual(list(s.kept['on'].values()), [''])                 # none is frozen: main's newest was asked about
        again = standing.Standing(config, ask=lambda: asked.append(1) or 1 / 0)
        self.assertEqual((again.kept['now']['commit'], list(again.kept['days'].values())), ('abc', [{'A': True}]))
        again.fresh('abc', 1e9)
        self.assertEqual((len(asked), again.busy), (1, False))
        made = []
        with unittest.mock.patch.object(again, 'make', lambda: made.append(1)):
            self.write(config.shared, 'renewals.tsv', 'a renewal')          # main stands still, what the reckoning reads does not
            again.tried = 1e9 - 60
            again.fresh('abc', 1e9)
            self.assertEqual(again.busy, False)                             # but not more often than that
            again.fresh('abc', 1e9 + standing.AGAIN)
            self.assertEqual(again.busy, True)
        again.make()                                                        # fails: the kept answer stays
        self.assertEqual((again.kept['now']['commit'], again.error, again.busy), ('abc', 'ZeroDivisionError: division by zero', False))

    def test_a_paused_reckoning_is_not_started_and_the_last_answer_stays(self):
        asked = []
        where = types.SimpleNamespace(state=os.path.join(self.dir, 'pa'), repo='', shared=self.dir, evidence_paused=True)
        s = standing.Standing(where, ask=lambda: asked.append(1))
        s.kept = {'now': {'commit': 'abc'}, 'days': {}}
        s.fresh('def', 1e9)
        self.assertEqual((asked, s.busy, s.tried, s.kept['now']['commit']), ([], False, 0, 'abc'))
        self.assertEqual([config.Config(d).evidence_paused for d in ({}, {'evidence_paused': True}, {'evidence_paused': 'no'})], [False, True, False])

    def test_the_reckoning_reads_the_shared_folder_of_the_board(self):
        config = types.SimpleNamespace(state=os.path.join(self.dir, 'ev'), repo='', shared='the-shared-folder')
        with unittest.mock.patch.object(standing, 'run', lambda cmd, repo: ''), \
                unittest.mock.patch.object(standing.subprocess, 'run', return_value=types.SimpleNamespace(returncode=1, stderr='no')) as ran:
            self.assertRaises(RuntimeError, standing.Standing(config).evidence)
        words = ran.call_args[0][0]
        self.assertEqual(words[words.index('--shared') + 1], 'the-shared-folder')
        self.assertEqual(words[0], sys.executable.replace('pythonw', 'python'))

    def test_the_reckoning_runs_on_the_python_named_for_it(self):
        self.assertEqual(config.Config({'evidence_python': 'p64'}).evidence_python, 'p64')
        there = types.SimpleNamespace(state=os.path.join(self.dir, 'p64'), repo='', shared='', evidence_python='p64')
        with unittest.mock.patch.object(standing, 'run', lambda cmd, repo: ''), \
                unittest.mock.patch.object(standing.subprocess, 'run', return_value=types.SimpleNamespace(returncode=1, stderr='Traceback\nMemoryError')) as ran:
            with self.assertRaisesRegex(RuntimeError, '^MemoryError$'):
                standing.Standing(there).evidence()
        self.assertEqual(ran.call_args[0][0][0], 'p64')

    def test_a_frozen_build_is_counted_and_main_beside_it(self):
        config = types.SimpleNamespace(state=os.path.join(self.dir, 'fr'), repo='', shared=os.path.join(self.dir, 'frozen'))
        os.makedirs(config.shared)
        git = {'rev-parse --verify': 'f' * 40, 'rev-parse origin/main': 'a' * 40, 'show': 'the table', 'log': ''}
        words = []

        def said(cmd, repo):
            if '1234567^{commit}' in cmd:
                raise subprocess.CalledProcessError(1, cmd)
            return next(v for k, v in git.items() if ' '.join(cmd[1:]).startswith(k))

        def ran(cmd, **more):
            words[:] = cmd
            return types.SimpleNamespace(returncode=1, stderr='no')
        check = lambda state: [{'id': 'A', 'state': state, 'by': 'packets', 'status': 'Proven'}, {'id': 'B', 'state': 'holds', 'by': 'test', 'status': 'Proven'}]
        report = {'made': 1e9, 'targets': [{'target': 'f' * 40, 'jobs': [], 'checks': check('holds')}, {'target': 'a' * 40, 'jobs': [], 'checks': check('old')}]}
        with unittest.mock.patch.object(standing, 'run', said), unittest.mock.patch.object(standing.subprocess, 'run', ran), \
                unittest.mock.patch.object(records, 'parse', lambda text: [{'id': 'A', 'status': 'Proven'}, {'id': 'B', 'status': 'Proven'}]):
            s = standing.Standing(config, ask=lambda: report)
            self.assertEqual(s.frozen(), (None, None))                      # no such file: main it is
            self.assertRaises(RuntimeError, s.evidence)
            self.assertEqual((words[words.index('--target') + 1], '--also' in words), ('origin/main', False))
            for line, wrong in (('', 'names no commit'), ('--upload-pack=x', 'names no commit'), ('1234567', 'names a commit that is not known here')):
                self.write(config.shared, standing.FROZEN, line + '\n')
                self.assertEqual(s.frozen(), (None, wrong))
            self.write(config.shared, standing.FROZEN, '\ufefffffffff \nsecond line\n')
            self.assertEqual(s.frozen(), ('f' * 40, None))
            self.assertRaises(RuntimeError, s.evidence)
            self.assertEqual((words[words.index('--target') + 1], words[words.index('--also') + 1]), ('f' * 40, 'main=origin/main'))
            s.make()
            self.assertEqual(list(s.kept['on'].values()), ['f' * 40])       # as the answer says, whatever the file says by now
            s.tried = time.time()
            got = s.look()
            self.assertEqual((got['frozen'], got['wrong'], got['commit'], got['on']['commit'], got['on']['backed'], got['on']['waiting'], got['newest']),
                             ('f' * 8, None, 'a' * 8, 'f' * 8, 2, 0, {'commit': 'a' * 8, 'backed': 1}))
            made = []
            with unittest.mock.patch.object(s, 'make', lambda: made.append(1)):
                s.fresh('f' * 40, 1e10, 'a' * 40)
                self.assertEqual(s.busy, False)                             # both as they were
                s.fresh('f' * 40, 1e10, 'b' * 40)
                self.assertEqual(s.busy, True)                              # main moved

    def test_a_branch_behind_the_records_of_main_is_not_shown(self):
        repo = os.path.join(self.dir, 'behind')
        os.makedirs(os.path.join(repo, 'docs', 'validation'))
        self.write(repo, records.PATH, 'id\n1\n')

        def git(*args):
            subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', '-c', 'commit.gpgsign=false', *args], cwd=repo, check=True, capture_output=True)

        def commit(ref, name, text):
            self.write(repo, name, text)
            git('add', '-A'), git('commit', '-qm', 'x'), git('update-ref', ref, 'HEAD')
        main, ours = 'refs/remotes/origin/main', 'refs/remotes/origin/work/pr-1'
        shown = lambda: records.leading(unittest.mock.Mock(repo=repo), 'origin/work/pr-1')
        git('init', '-q')
        commit(main, 'code.c', '1')
        commit(ours, records.PATH, 'id\n1\n2\n')
        self.assertEqual(shown(), 'origin/work/pr-1')                        # it is ahead
        git('checkout', '-q', main)
        commit(main, 'code.c', '2')
        self.assertEqual(shown(), 'origin/work/pr-1')                        # only code went on in main
        commit(main, records.PATH, 'id\n1\n3\n')
        self.assertEqual(shown(), 'origin/main')

    def test_a_server_that_lasted_is_told_apart_from_a_lost_game(self):
        for why, end in (('the hours are up', 'lasted'), ('the server ended with 1; no captain ever flew', 'ended'),
                         ('20 joins failed one after another', 'nobody'), ('stop is there', 'stopped'),
                         ('the starbase is gone: the round is over', 'round'), ('something new', None), (None, None)):
            self.assertEqual(scoreboard.server_end({'ended': why}), end, why)
        lost = {'counts': {'watcher lost': 2, 'second lost': 1}, 'findings': ['2 x watcher lost', "the client's game left a crash report",
                                                                              "the dedi's game left a crash report"]}
        self.assertEqual(scoreboard.games_end(lost), {'lost': 3, 'reports': 1})     # the dedi is the server
        self.assertEqual(scoreboard.games_end({'counts': {'watcher lost': 0}}), {'lost': 0, 'reports': 0})
        self.assertIsNone(scoreboard.games_end({}))

    def test_how_long_a_flight_took(self):
        d = os.path.join(self.dir, 'OBC-wt-x', 'build-win', 'fights-y', 'a1-ram-ours')
        os.makedirs(d)
        now = time.time()
        for name, at in (('first.log', now), ('console.txt', now + 100)):
            self.write(d, name, '')
            os.utime(os.path.join(d, name), (at, at))
        ends = flights.Recordings(self.config).look()
        (_, seconds, _, _), = ends.values()
        if os.name == 'nt' or hasattr(os.stat(d), 'st_birthtime'):
            self.assertAlmostEqual(seconds, 100, delta=5)
            os.utime(d)                     # as when a file is added after it
            self.assertAlmostEqual(now, flights.began(d), delta=5)
        else:
            self.assertIsNone(seconds)      # not known, rather than a wrong one
            self.assertEqual(flights.typical(ends), {})

    def test_the_mod_a_recording_names_is_read_with_its_end(self):
        d = os.path.join(self.dir, 'OBC-wt-x', 'build-win', 'fights-y', 'a1-ram-ours')
        os.makedirs(d)
        self.write(d, 'console.txt', '')
        of = flights.Recordings(self.config)
        mod = lambda: [e[3] for e in of.look().values()]
        self.assertEqual(mod(), [False])                    # no run.json
        self.write(d, 'run.json', json.dumps({'scene': 'ram 1'}))
        os.utime(os.path.join(d, 'run.json'), (1000, 1000))
        self.assertEqual(mod(), [False])
        self.write(d, 'run.json', json.dumps({'scene': 'ram 1', 'mod': 'bcr-1.2.3'}))
        os.utime(os.path.join(d, 'run.json'), (2000, 2000))
        self.assertEqual(mod(), [True])                     # written to after the end
        with unittest.mock.patch.object(flights, 'read_json', side_effect=AssertionError('read again')):
            self.assertEqual(mod(), [True])
        import mods
        for at, files, found in ((3000, mods.STOCK_MARKS, False), (4000, dict(mods.STOCK_MARKS, client_scripts='0123456789ab'), True)):
            self.write(d, 'run.json', json.dumps(files))    # nobody named it: its game files do
            os.utime(os.path.join(d, 'run.json'), (at, at))
            self.assertEqual(mod(), [found])

    def test_a_queue_of_this_pc_keeps_the_mark_when_its_flight_is_over(self):
        d = os.path.join(self.dir, 'OBC-wt-x', 'build-win', 'fights-y')
        for name, said in (('q1-ram-ours', {'mod': 'bcr'}), ('q2-ram-ours', {}), ('q3-ram-ours', {'mod': 'bcr'})):
            os.makedirs(os.path.join(d, name))
            self.write(os.path.join(d, name), 'run.json', json.dumps(said))
            if name[1] != '3':
                self.write(os.path.join(d, name), 'console.txt', '')

        def process(pid, parent, cmd):
            return {'pid': pid, 'parent': parent, 'name': 'python.exe', 'cmd': cmd, 'since': 1.0}
        self.write(self.config.farm, 'status.json', '{}')
        of = flights.Flights(self.config)
        of.look_recordings()
        got = of.look({7: process(7, 1, 'python pool.py q 1,2 1:ram:ours 2:ram:ours 3:ram:ours 4:ram:ours'),
                       8: process(8, 7, f'python stock_controls.py --scene ram --server ours --out "{os.path.join(d, "q3-ram-ours")}"')}, [])
        self.assertEqual([(j['state'], j['modded']) for j in got['queues'][0]['jobs']],
                         [('done', True), ('done', False), ('run', True), ('wait', False)])

    def test_a_packed_session_counts_as_a_loose_one(self):
        ours = ('[00:00:01.000] [x] [net] slot=1 player name: Ann\n[00:00:02.000] [x] [net] slot=1 ship initialized: Vorcha\n'
                '[00:00:03.000] [x] [combat] Ann fired torpedo\n')
        seat = '[00:00:02.000] [x] [game] Ann: Vorcha 0x1 at 1 player 2\n[00:00:09.000] [x] [game] Ann: destroyed by player 3\n'
        board_ = scoreboard.Scoreboard(self.config)
        for server, name, text in (('ours', 'server.log', ours), ('original', 'seat1-0001.out', seat)):
            home = os.path.join(self.dir, server)
            os.makedirs(home)
            self.write(home, name, text)
            self.write(home, 'records.zip', 'half an archive')      # still being packed: the loose ones count
            loose = board_.count(server, home, server)
            self.assertEqual(loose['n']['flights'], 1)
            with zipfile.ZipFile(os.path.join(home, 'records.zip'), 'w') as z:
                z.writestr(name, text)
                z.writestr('other.txt', 'x')
            os.remove(os.path.join(home, name))
            self.assertEqual(scoreboard.Scoreboard(self.config).count(server, home, server), loose)
            self.write(home, 'records.zip', 'damaged')
            self.assertIsNone(scoreboard.Scoreboard(self.config).count(server, home, server))

    def test_the_tabs_keep_the_keyboards_place(self):
        page = flights.read_text(os.path.join(ROOT, 'tools', 'mission_control', 'static', 'app.js'))
        self.assertIn('data-f="tab:${id}"', page)
        draw = page[page.index('function draw()'):page.index('function tabs()')]
        self.assertLess(draw.index('tabs();'), draw.index('?.focus()'))      # focus is given back after they are made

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

    def test_a_busy_days_reports_do_not_crowd_out_the_rest(self):
        h = history.History(self.config)
        with h.lock, h.open() as db:
            db.executemany('insert into event(at,kind,key,text) values(?,?,?,?)',
                           [(1.0, 'code', 'pr:1', 'PR #1 merged'), *((2.0 + n, 'report', f'r{n}', 'a report') for n in range(400))])
        self.assertEqual({e['kind'] for e in h.events(300)}, {'report'})
        self.assertEqual([e['text'] for e in h.events(300, kinds=web.OPEN_EVENTS)], ['PR #1 merged'])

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
        self.assertEqual([x['waits'] for x in got['farm']['machines']], ['off on purpose', 'takes no new work'])
        self.assertEqual(got['farm']['machines'][0]['by_hand'], {'since': 5, 'why': '', 'only': False})
        sent = public.outside({'farm': {'machines': [m, own]}, 'alarms': []}, [])       # and the public page knows as much
        self.assertNotIn(SECRET, json.dumps(sent))
        self.assertEqual([x.get('by_hand') for x in sent['farm']['machines']], [{'since': 5, 'why': '', 'only': False}, None])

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
REAL_ROUNDS, auth.ROUNDS = auth.ROUNDS, 1000        # a busy build machine took over ten seconds for the real number


NODE_LIMIT = 120        # seconds; its first start on a busy build machine took more than 30


@functools.lru_cache(None)
def node_starts():
    """Once, with nothing to do: the first start reads Node from the disk. A script that runs out of time after
    this is itself at fault."""
    subprocess.run(['node', '-e', '0'], stdin=subprocess.DEVNULL, capture_output=True, timeout=NODE_LIMIT, check=True)


def in_node(*lines):
    """What the page's own lines say in Node. They come by stdin, which ends, and none of them may leave a timer or the like behind."""
    node_starts()
    end = """{ const left = process.getActiveResourcesInfo().filter(x => /Timeout|Immediate/.test(x));
               if (left.length) { console.error('left behind: ' + left); process.exit(3); } }"""
    got = subprocess.run(['node', '-'], input='\n'.join([*lines, end]), capture_output=True, text=True, encoding='utf-8', timeout=NODE_LIMIT)
    if got.returncode:
        raise AssertionError(f'Node ended with {got.returncode}: {got.stderr[-2000:]}')
    return got.stdout


def serve(test, server):
    """Runs it until the test is over, and then waits for what it still answers: the folder goes only after that."""
    server.daemon_threads = False
    threading.Thread(target=server.serve_forever, daemon=True).start()
    test.addCleanup(server.server_close)
    test.addCleanup(server.shutdown)


class BothSides:
    """Where a request stood that got no answer: what the asker waited for, and what the server did with it."""

    def __init__(self, server):
        self.mine, self.taken, self.real = threading.local(), {}, socket.create_connection
        take = server.process_request

        def noted(request, address):
            self.taken[address[1]] = time.monotonic()
            take(request, address)
        server.process_request = noted

    def begin(self):
        self.mine.port, self.mine.began = None, time.monotonic()

    def connect(self, *args, **more):
        """A busy PC now and then lets a connection time out before the server hears of it. That is tried
        again, as nothing was asked yet; whatever goes wrong once connected is not."""
        for again in (True, True, False):
            try:
                c = self.real(*args, **more)
                break
            except TimeoutError:
                if not again:
                    raise
        self.mine.port = c.getsockname()[1]
        return c

    def tell(self, error):
        took, port = time.monotonic() - self.mine.began, self.mine.port
        asker = ' < '.join(f'{f.name}:{f.lineno}' for f in reversed(traceback.extract_tb(error.__traceback__)))
        server = 'no connection' if port is None else 'never taken' if self.taken.get(port, 0) < self.mine.began else 'taken and done with'
        for frame in sys._current_frames().values():
            stack = traceback.extract_stack(frame)
            while frame:
                if port and frame.f_code.co_name == 'process_request_thread' and frame.f_locals['client_address'][1] == port:
                    server = 'taken, now in ' + ' < '.join(f'{f.name}:{f.lineno}' for f in reversed(stack))
                frame = frame.f_back
        return f'{error!r} after {took:.1f} s, port {port}, the asker in {asker}; the server: {server}'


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
        self.board = Board()
        app = web.App(c, self.board, self.door, actions.Actions(c))
        self.server = web.Server(('127.0.0.1', 0), app)
        serve(self, self.server)
        self.host = '127.0.0.1:%d' % self.server.server_address[1]

    def ask(self, method, path, body=None, headers=None):
        with contextlib.closing(http.client.HTTPConnection(self.host, timeout=60)) as c:
            h = {'Host': self.host, **(headers or {})}
            c.request(method, path, None if body is None else json.dumps(body), h)
            r = c.getresponse()
            return r.status, r.read(), r.headers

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

    def test_the_passcode_is_hashed_at_full_cost(self):
        self.assertGreaterEqual(REAL_ROUNDS, 200_000)
        with unittest.mock.patch.object(auth, 'ROUNDS', REAL_ROUNDS):
            self.code = self.door.set_code()
            self.sign_in()
        self.assertIsNone(self.door.sign_in(self.code, 'x'))        # made at another cost: does not fit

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

    def test_a_refusal_arrives_whatever_was_sent_with_it(self):
        """Closing with something unread makes Windows reset the connection, and the answer is lost."""
        cookie, token = self.sign_in()
        ours = {'Origin': 'http://' + self.host, 'Content-Type': 'application/json'}
        signed = {**ours, 'Cookie': cookie, 'X-Token': token}
        long, short = {'fill': 'x' * 10000}, {'fill': 'x' * 3000}
        asks = {'name': ('POST', '/api/act', long, {**signed, 'Host': 'evil.example'}, 403),
                'origin': ('POST', '/api/act', long, {**signed, 'Origin': 'http://evil.example'}, 403),
                'type': ('POST', '/api/act', long, {**signed, 'Content-Type': 'text/plain'}, 403),
                'size': ('POST', '/api/act', long, signed, 400),
                'token': ('POST', '/api/act', short, {**signed, 'X-Token': 'no'}, 403),
                'sign-in': ('POST', '/api/act', short, ours, 403),
                'no such action': ('POST', '/api/none', short, signed, 404),
                'a page asked for with a body': ('GET', '/api/none', long, {}, 404),
                'another method': ('PUT', '/api/act', long, signed, 501)}

        def late(method, path, body, headers):
            """The body comes in two parts, some time after the head: the server must wait for it."""
            data = json.dumps(body).encode()
            head = {'Host': self.host, **headers, 'Content-Length': len(data)}
            with socket.create_connection(self.server.server_address, timeout=60) as c:
                c.sendall((f'{method} {path} HTTP/1.0\r\n' + ''.join(f'{k}: {v}\r\n' for k, v in head.items()) + '\r\n').encode())
                for part in (data[:900], data[900:]):
                    time.sleep(.03)
                    c.sendall(part)
                time.sleep(.03)
                return int(c.recv(100).split()[1])

        notes, sides = [], BothSides(self.server)

        def often(name):
            method, path, body, headers, want = asks[name]
            got = collections.Counter()
            for i in range(300):
                sides.begin()
                try:
                    got[late(method, path, body, headers) if i % 15 == 0 else self.ask(method, path, body, headers)[0]] += 1
                except OSError as e:
                    got[type(e).__name__] += 1
                    notes.append(f'{name} {i}: {sides.tell(e)}')
            return name, dict(got), {want: 300}
        with unittest.mock.patch('socket.create_connection', sides.connect), concurrent.futures.ThreadPoolExecutor(3) as pool:
            done = list(pool.map(often, asks))
        self.assertEqual({n: got for n, got, _ in done}, {n: want for n, _, want in done}, '\n'.join(notes[:12]))

    def test_a_refusal_arrives_however_late_the_body_comes(self):
        """The server waited 2 s for the body, then answered and closed: a body after that reset the
        connection, and the refusal was lost. A build machine that stood still for 3 s showed it."""
        head = b'POST /api/act HTTP/1.0\r\nHost: evil.example\r\nContent-Length: 10000\r\n\r\n'
        with socket.create_connection(self.server.server_address, timeout=60) as c:
            c.sendall(head)
            time.sleep(2.5)
            for part in (b'x' * 900, b'x' * 9100):
                c.sendall(part)
                time.sleep(.1)
            self.assertIn(b' 403 ', c.recv(100))
        with socket.create_connection(self.server.server_address, timeout=60) as c:
            c.sendall(head)
            self.assertIn(b' 403 ', c.recv(100))                        # before any of the body is sent

    def test_the_note_of_a_request_without_an_answer(self):
        """The test above failed now and then with one request unanswered, and nothing to say on which side."""
        came, held, sides = threading.Event(), threading.Event(), BothSides(self.server)
        self.addCleanup(held.set)
        address = self.server.server_address

        def hold(*a, **k):
            came.set()
            held.wait(60)

        def ask(address, wait=.5, until=None):
            sides.begin()
            try:
                with sides.connect(address, timeout=wait) as c:
                    c.sendall(b'GET /api/me HTTP/1.0\r\nHost: localhost\r\n\r\n')
                    if until:                                   # only then does the time for the answer run
                        until.wait(30)
                    return f'answered: {c.recv(100)}'
            except OSError as e:
                return sides.tell(e)
        with unittest.mock.patch.object(web.Handler, 'send', hold):
            self.assertRegex(ask(address, until=came), r'TimeoutError.* after \d+\.\d s, .*in ask:.*the server: taken, now in .*do_GET')
        with socket.create_server(('127.0.0.1', 0)) as nobody:      # connected, and never taken
            self.assertRegex(ask(nobody.getsockname()), 'in ask:.*the server: never taken')
        with unittest.mock.patch('socket.socket.connect', side_effect=TimeoutError('no')):
            self.assertRegex(ask(address), 'connect:.*no connection')
        real, late = socket.socket.connect, [TimeoutError('no'), TimeoutError('no')]

        def connect(c, to):
            if late:
                raise late.pop()
            return real(c, to)
        with unittest.mock.patch('socket.socket.connect', connect):     # the third time it comes about
            self.assertRegex(ask(address, 30), 'answered: .* 200 ')     # a busy machine may take its time

    def test_a_body_that_never_comes_holds_nobody_up(self):
        """The server would wait ten minutes for it here, so an answer within two shows that it answers
        first. How long it waits after that is the next test's."""
        with unittest.mock.patch.object(web.Handler, 'timeout', 600):
            for size in ('9999', '99999999999', '-5', 'x'):
                with self.subTest(size=size), socket.create_connection(self.server.server_address, timeout=120) as c:
                    c.sendall(f'POST /api/act HTTP/1.0\r\nHost: evil.example\r\nContent-Length: {size}\r\n\r\nabc'.encode())
                    self.assertIn(b' 403 ', c.recv(100))

    def test_how_long_a_body_is_waited_for(self):
        for each, reads in ((0.5, 60), (0, 1 << 20)):                   # a trickle: 30 s of it; a flood: a megabyte
            clock, waits, got = [100.0], [], []

            def read1(most):
                clock[0] += each
                got.append(1)
                return b'a'
            asker = unittest.mock.Mock(unread=99999999999, timeout=30)
            asker.connection.settimeout, asker.rfile.read1 = waits.append, read1
            with unittest.mock.patch.object(web.time, 'monotonic', lambda: clock[0]):
                web.Handler.drain(asker)
            self.assertEqual((len(got), asker.unread, waits[-1]), (reads, 0, 30))
            self.assertLessEqual(max(waits[:-1]), 30)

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

    def test_recordings_need_a_sign_in(self):
        self.board.evidence = type('E', (), {'step': lambda *a: {'n': 1}, 'file': lambda *a: {'text': 'x'},
                                             'outline': lambda *a: {'goal': 'g'}, 'check': lambda *a: None, 'run': lambda *a: {}})()
        for ask in ('step=0', 'file=steps.json&of=0'):
            self.assertEqual(self.ask('GET', '/api/evidence?check=A&run=b&' + ask)[0], 403)
        self.assertEqual(self.ask('GET', '/api/evidence')[0], 200)
        self.assertEqual(self.ask('GET', '/api/evidence?check=A')[0], 404)
        cookie, _ = self.sign_in()
        self.assertEqual(self.ask('GET', '/api/evidence?check=A&run=b&step=0', headers={'Cookie': cookie})[0], 200)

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

    def test_a_fight_beyond_the_seats_is_next_and_not_flying(self):
        jobs = [{'id': str(i), 'state': 'leased', 'runner': 'scene', 'started': 100 - i} for i in range(5)]
        jobs += [{'id': 'c', 'state': 'leased', 'runner': 'campaign'}, {'id': 'q', 'state': 'queued'}]
        self.assertEqual(flights.next_up(jobs, 3, {}), {'0', '1'})              # the last that came
        self.assertEqual(flights.next_up(jobs, 8, {}), set())
        self.assertEqual(flights.next_up(jobs, 0, {}), set())                   # a machine for drawn fights only
        self.assertEqual(len(flights.next_up(jobs, 9, {}, 1)), 4)

    def test_a_flight_that_has_ended_is_not_flying_until_its_recording_is_here(self):
        now = time.time()
        told = {'fly': {'stage': 'flying', 'since': now - 9000}, 'pack': {'stage': 'packing', 'since': now - 60},
                'wait': {'stage': 'waiting', 'since': now - 4000}, 'send': {'stage': 'sending', 'since': now - 60, 'sent': 30, 'bytes': 120},
                'held': {'stage': 'held', 'why': 'the disk is full'}, 'old': None, 'odd': {'stage': 'dancing'}, 'new': 'flying'}
        jobs = [{'id': f'{k}-0', 'name': k, 'state': 'leased', 'runner': 'scene', 'scene': 's', 'server': 'ours', 'machine': 'alpha', 'owner': 'me', 'build': 'b',
                 'submitted': now - 9100, 'started': now - (60 if k == 'new' else 9000), **({'stage': v} if v else {})} for k, v in told.items()]
        with tempfile.TemporaryDirectory() as d:
            c = config.Config({'shared': d, 'farm': d, 'state': d, 'trees': d, 'networks': []})
            with open(os.path.join(d, 'status.json'), 'w', encoding='utf-8') as f:
                json.dump({'written': now, 'machines': {'alpha': {'info': {'slots': 4}}}, 'jobs': jobs, 'room': {'drive': 'X:', 'free gb': 9, 'state': 'stop'}}, f)
            got = flights.Flights(c).look({}, [])
            farm = machines.farm(c)
        machine = farm['machines'][0]
        self.assertIn('farm:room', [a['key'] for a in alarms.of_machines({'farm': farm}, now)])
        self.assertNotIn('farm:room', [a['key'] for a in alarms.of_machines({'farm': dict(farm, room=None)}, now)])
        by = {j['name']: j for q in got['queues'] for j in q['jobs']}
        self.assertEqual({k: j['state'] for k, j in by.items()}, {'fly': 'run', 'pack': 'home', 'wait': 'home', 'send': 'home', 'held': 'home',
                                                                  'old': 'late', 'odd': 'late', 'new': 'run'})
        self.assertEqual({k for k, j in by.items() if j.get('stuck')}, {'wait', 'held'})
        self.assertEqual((by['send']['part'], by['held']['note'], by['held']['here']), (.25, 'the disk is full', None))
        self.assertAlmostEqual(by['pack']['elapsed'], 8940, delta=2)                # as long as the flight was, not the way home
        self.assertEqual((machine['flying'], machine['next'], machine['home']), (4, 0, 4))     # those on their way hold no seat
        self.assertEqual({a['key'] for a in alarms.of_flights({'flights': got, 'farm': {'written': now, 'machines': []}}, now)},
                         {'stuck:fly', 'stuck:old', 'stuck:odd', 'home:wait', 'home:held'})
        self.assertNotIn('disk', json.dumps(web.public({'flights': got})))          # a machine's own words are for those signed in
        self.assertEqual(flights.way_home({'state': 'leased', 'stage': {'stage': 'sending', 'since': 'x', 'sent': 5, 'bytes': 0}}, now),
                         {'stage': 'sending', 'here': None, 'part': None, 'stuck': False})

    def test_a_drawn_fight_takes_no_seat_of_the_others(self):
        jobs = [{'id': i, 'state': 'leased', 'runner': 'scene', 'started': n} for n, i in enumerate('abcd')]
        self.assertEqual(flights.next_up(jobs[:2], 1, {'a': False, 'b': True}), set())      # one of each: both fly
        self.assertEqual(flights.next_up(jobs, 1, {'b': True}), {'c', 'd'})
        self.assertEqual(flights.next_up(jobs, 1, {'d': True}, 2), {'b', 'c'})
        with tempfile.TemporaryDirectory() as d:
            c = config.Config({'shared': d, 'farm': d, 'state': d, 'trees': d, 'networks': []})
            for name, what in (('status.json', {'machines': {'alpha': {'info': {'slots': 1}}}, 'jobs': [dict(j, machine='alpha') for j in jobs[:2]]}),
                               ('queue.json', {'a': {'state': 'leased', 'job': {'draw': False}}, 'b': {'state': 'leased', 'job': {'draw': True}}})):
                with open(os.path.join(d, name), 'w') as f:
                    json.dump(what, f)
            m = machines.farm(c)['machines'][0]
            self.assertEqual((m['flying'], m['next']), (2, 0))

    def test_what_flies_on_this_pc(self):
        """The scheduler's worker here holds the shared slots or flies without them, and others fly too."""
        with tempfile.TemporaryDirectory() as d:
            c = config.Config({'shared': d, 'farm': d, 'state': d, 'trees': d, 'networks': []})
            os.makedirs(os.path.join(d, 'slots'))
            jobs = [{'id': f'a-{i}', 'name': f'x{i}', 'state': 'leased', 'runner': 'bots' if i > 2 else 'scene', 'scene': 'ram', 'server': 'ours',
                     'machine': 'this-pc', 'started': time.time() - 10 + i, 'speed': 1} for i in range(5)]
            for name, what in (('status.json', {'machines': {'this-pc': {'info': {'slots': 2}}}, 'jobs': jobs}),
                               ('queue.json', {j['id']: dict(j, job={'draw': False}) for j in jobs})):
                with open(os.path.join(d, name), 'w') as f:
                    json.dump(what, f)
            def process(pid, parent, cmd):
                return {'pid': pid, 'parent': parent, 'name': 'python.exe', 'cmd': cmd, 'since': 1.0}
            ps = {7: process(7, 1, 'python -B /x/farm.py work --dir /y'), 8: process(8, 7, 'python stock_controls.py --out /y/results/a-0/try1'),
                  9: process(9, 1, 'python stock_controls.py --scene ram --server ours --out /z/fights-a/byhand')}

            def seen():
                got = [j for q in flights.Flights(c).look(ps, [])['queues'] for j in q['jobs']]
                return sorted((j['name'], j['state'], j['kind']) for j in got)
            bots = [('x3', 'run', 'headless'), ('x4', 'run', 'headless')]
            self.assertEqual(seen(), [('byhand', 'run', ''), ('x0', 'run', 'headless'), ('x1', 'run', 'headless'), ('x2', 'wait', 'headless')] + bots)
            for slot, pid in ((0, 9), (20, 7)):
                with open(os.path.join(d, 'slots', str(slot)), 'w') as f:
                    f.write(str(pid))
            self.assertEqual(seen(), [('byhand', 'run', 'drawn'), ('x0', 'run', 'headless'), ('x1', 'wait', 'headless'), ('x2', 'wait', 'headless')] + bots)

    def test_what_the_scheduler_decides_last_is_how_it_flew(self):
        with tempfile.TemporaryDirectory() as d:
            def told(state, draw, started, queued=None):
                with open(os.path.join(d, 'queue.json'), 'w') as f:
                    json.dump({'a': {'state': queued or state, 'job': {'draw': draw}}}, f)
                return flights.drawn(d, [{'id': 'a', 'state': state, 'started': started}])['a']
            self.assertTrue(told('queued', True, None))
            self.assertTrue(told('leased', True, 5, 'queued'))          # the queue's file is older: not kept
            self.assertFalse(told('leased', False, 5))
            self.assertFalse(told('done', True, 5))                     # flown: read no more
            self.assertTrue(told('leased', True, 9))                    # it flies again
            told('queued', False, None)
            flights.KNOWN[d]['at'] -= 60
            self.assertFalse(told('queued', False, None))

    def test_how_a_fight_was_flown(self):
        self.assertEqual([flights.kind_of(*x) for x in ((True, 1), (False, None), (False, 4), (None, '4'), (None, 1))],
                         ['drawn', 'headless', 'accelerated', 'accelerated', ''])

    def test_a_modded_fight_says_nothing_about_the_stock_game(self):
        self.assertEqual([flights.modded(*x) for x in (('',), ('/t/OBC-wt-lab/build-win/fights-a/x',), ('C:\\t\\OBC-wt-modded\\build-win\\fights-a\\x',),
                          ('X:/openbc/modded/fights-a/x',), ('/t/OBC-wt-modded2/x',), ('', {'owner': 'Modded'}), ('', {'owner': 'ops', 'mod': 'bcr'}), ('', {'owner': 'ops'}))],
                         [False, False, True, True, False, True, True, False])
        self.assertEqual(flights.typical({'/t/OBC-wt-modded/build-win/fights-a/a1-ram-ours': (5, 60, False, True)}), {})
        with tempfile.TemporaryDirectory() as d:
            now = time.time()
            jobs = [{'id': f'a-{i}', 'name': f'x{i}-ram-ours', 'state': s, 'scene': 'ram', 'server': 'ours', 'started': now - 200, 'ended': now - 100 if s == 'done' else None, **more}
                    for i, (s, more) in enumerate((('done', {'mod': 'bcr'}), ('done', {}), ('queued', {'owner': 'modded'})))]
            with open(os.path.join(d, 'status.json'), 'w') as f:
                json.dump({'written': now, 'machines': {}, 'jobs': jobs}, f)
            of = flights.Flights(config.Config({'shared': d, 'farm': d, 'state': d, 'trees': d, 'networks': []}))
            of.ends = {'/t/OBC-wt-modded/build-win/fights-a/a1-ram-ours': (now - 90, 60, False, True)}
            got = of.look({}, [])
            self.assertEqual((got['per_hour'][-1], got['hour_modded']), ([3, 0], 2))
            self.assertEqual([j['modded'] for j in got['queues'][0]['jobs']], [True, False, True])

    def test_what_became_of_a_job(self):
        """The scheduler says "failed" of everything that did not end well; only its note tells them apart."""
        says = lambda note, rc=None, **more: flights.ending(dict({'state': 'failed', 'note': note, 'rc': rc}, **more))
        for note, how in (('cancelled', 'off'), ("refused: its pilot ab is not the references' cd: submit", 'refused'), ('Refused: the tools have no such scene, not x 1 ab', 'refused'),
                          ('refused: no such job', 'refused'), ('broken off: it was told to end, and did not end by itself', 'cut'), ('broken off: the worker was restarted', 'cut'),
                          ('broken off: less than 15 GB free', 'cut'), ('alpha was not heard from', 'cut'), ('broken off: the server ended with 3221225477', 'bad'),
                          ('broken off: 20 joins failed one after another', 'bad'), ('machine too slow: did not keep up', 'bad'), ('ended after too long', 'bad'), ('', 'bad')):
            self.assertEqual(says(note)[0], how, note)
        self.assertEqual((says('', 4), says('', 1)), (('bad', 'a game hung'), ('bad', 'the lab’s program ended with code 1')))
        secret = "broken off: PermissionError: [Errno 13] Permission denied: 'Q:/some/place'"
        self.assertEqual(says(secret), ('bad', 'a fault of the lab’s own'))       # everybody may read the reason
        self.assertIsNone(says('', state='queued'))
        self.assertEqual(says('the hours are up', 0, state='done'), ('done', ''))
        job = {'state': 'failed', 'note': 'cancelled', 'ended': NOW - 9, 'runner': 'scene'}
        refused = dict(job, note='refused: its pilot ab', ended=None, submitted=NOW - 50)
        jobs = [job, job, refused, dict(job, note=''), dict(job, state='done', note=''), dict(job, ended=NOW - 90000), dict(job, state='queued', ended=None)]
        self.assertEqual(flights.endings(jobs, NOW), {'count': {'done': 1, 'bad': 1, 'cut': 0, 'refused': 1, 'off': 2},
                         'why': [['bad', 'no reason on record', 1], ['refused', 'its pilot isn’t the one the comparisons use', 1], ['off', 'called off', 2]]})
        self.assertEqual([j['state'] for j in flights.ended_jobs(jobs + [dict(job, note='alpha was not heard from')])], ['failed', 'done'])

    def test_every_fight_that_ended_is_counted_once(self):
        """The scheduler's recordings may lie outside the trees, so its list is what counts for them."""
        with tempfile.TemporaryDirectory() as d:
            c = config.Config({'shared': d, 'farm': d, 'state': d, 'trees': d, 'networks': []})
            now = time.time()
            job = {'state': 'done', 'runner': 'scene', 'scene': 'ram', 'server': 'ours', 'machine': 'alpha', 'started': now - 200, 'ended': now - 100}
            jobs = [dict(job, id='a-0', name='x1-ram-ours'), dict(job, id='a-1', name='x2-ram-ours', state='failed'),
                    dict(job, id='a-2', name='x3-ram-ours', state='failed', note='cancelled'), dict(job, id='a-3', name='long', runner='campaign', rc=0),
                    dict(job, id='a-4', name='x4-ram-ours', state='leased', ended=None), dict(job, id='a-5', name='x5-ram-ours', state='leased', started=now - 50, ended=None)]
            with open(os.path.join(d, 'status.json'), 'w') as f:
                json.dump({'written': now, 'machines': {'alpha': {'heard': now, 'info': {'slots': 1}}}, 'jobs': jobs}, f)
            for j in jobs[:2] + jobs[4:]:
                j['speed'] = 1
            jobs[0]['speed'] = 4
            with open(os.path.join(d, 'status.json'), 'w') as f:
                json.dump({'written': now, 'machines': {'alpha': {'heard': now, 'info': {'slots': 1}}}, 'jobs': jobs}, f)
            with open(os.path.join(d, 'queue.json'), 'w') as f:
                json.dump({j['id']: dict(j, job={'draw': j['id'] == 'a-1'}, folders=['/t/fights-a/' + j['name'], '/t/fights-a/' + j['name'] + '-r2']) for j in jobs}, f)
            of = flights.Flights(c)
            of.ends = {'/t/fights-a/x1-ram-ours-r2': (now - 90, 60, False, False), '/t/fights-b/x2-ram-ours': (now - 85, 60, False, False), '/t/fights-a/by-hand': (now - 80, 60, False, False)}
            got = of.look({}, [])
            self.assertEqual((got['per_hour'][-1], got['on_record']), ([3, 1], 4))        # x2 of another folder is another fight
            self.assertEqual([j['state'] for j in got['queues'][0]['jobs']], ['done', 'bad', 'off', 'run', 'wait'])
            self.assertEqual(got['day_jobs']['count'], {'done': 2, 'bad': 1, 'cut': 0, 'refused': 0, 'off': 1})      # the long match is a job too
            self.assertEqual(got['hour_kinds'], {'accelerated': 1, '': 2})      # those by hand have no run.json
            self.assertEqual([j['kind'] for j in got['queues'][0]['jobs']][1:], ['drawn', 'headless', 'headless', 'headless'])
            m = machines.farm(c)['machines'][0]
            self.assertEqual((m['flying'], m['next'], m['done_hour'], m['failed_hour']), (1, 1, 1, 1))

    def test_pull_request_waits(self):
        waits, failed = repo.waits_for({'statusCheckRollup': [{'status': 'IN_PROGRESS'},
                                        {'status': 'COMPLETED', 'conclusion': 'FAILURE', 'name': 'Windows'}],
                                        'mergeable': 'CONFLICTING'})
        self.assertEqual(failed, ['Windows'])
        self.assertEqual(len(waits), 3)
        self.assertEqual(repo.waits_for({'statusCheckRollup': [{'conclusion': 'SUCCESS'}]}), ([], []))

    def test_a_pull_request_says_what_it_waits_for(self):
        self.assertEqual([repo.says(b) for b in ('x\n\nWaits for: #293\n\ny', '- **Waits for:** ten pairs of flights  ', 'It waits for: nothing', 'Waits for: nobody', 'Waits for:\nmore', None, 'Waits for: #1\r\nWaits for: someone (reads it)')],
                         ['#293', 'ten pairs of flights', '', '', '', '', '#1; someone (reads it)'])
        began = time.monotonic()
        self.assertEqual(repo.says('\n' * 60000 + 'waits for:' + ' ' * 60000 + 'x' + '*' * 60000 + '!'), 'x' + '*' * 60000 + '!')
        self.assertLess(time.monotonic() - began, 5)
        one = lambda n, says='', state='open': {'number': n, 'state': state, 'says': says}
        got = repo.chained([one(5, '#3, #4 and #5'), one(4, state='merged'), one(3), one(2, '#3'), one(9)])
        self.assertEqual([(p['number'], p['on'], p['past'], p['holds_up']) for p in got],
                         [(3, [], [], [2, 5]), (9, [], [], []), (5, [3], [4], []), (2, [3], [], []), (4, [], [], [])])
        long = repo.chained([one(1, 'x' * 198 + '#293'), one(2), one(293)])
        self.assertEqual([(p['number'], p['holds_up'], len(p['says'])) for p in long], [(293, [1], 0), (2, [], 0), (1, [], 200)])
        self.assertEqual(repo.waits_for({'baseRefName': 'pr/x'}, 1)[0], ['1 remark not answered', 'points at pr/x, not at main, so it gets no builds'])

    def test_an_open_pull_request_that_does_not_move_is_told(self):
        now = 1.8e9
        pull = lambda n, hours, **more: dict({'number': n, 'state': 'open', 'draft': False, 'failed': [], 'waits': ['still a draft'], 'holds_up': [7],
                                              'updated': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(now - hours * 3600))}, **more)
        told = list(alarms.of_code({'pulls': {'pulls': [pull(1, 5), pull(2, 7), pull(3, 15 * 24), pull(4, 7, state='merged'), pull(5, 7, updated=None)]}}, now))
        self.assertEqual([(a['kind'], a['key'], a['detail']) for a in told], [('watch', 'stuck-pr:2', 'still a draft; holds up #7')])

    def test_what_a_pull_request_says_stays_at_home(self):
        out = web.public({'pulls': {'pulls': [{'number': 1, 'says': 'Ann (reads it), #2', 'on': [2]}, {'number': 2, 'says': ''}]}})
        self.assertEqual([(p['says'], p.get('on')) for p in out['pulls']['pulls']], [(True, [2]), (False, None)])

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_the_line_of_a_pull_request(self):
        text = flights.read_text(os.path.join(web.STATIC, 'app.js'))
        said = in_node('const esc = String, now = () => 1.8e9, age = () => "age";', 'function prRow(' + text.split('function prRow(')[1].split('\n}\n')[0] + '\n}', """
            const plain = t => t.replace(/<[^>]+>/g, ' ').replace(/\\s+/g, ' ').trim();
            const row = p => console.log(plain(prRow({number: 1, title: 'T', state: 'open', failed: [], waits: [], on: [], past: [], holds_up: [], says: '', ...p})));
            row({}); row({says: '#3 and #4', on: [3], past: [4], holds_up: [8, 9]}); row({waits: ['still a draft']}); row({waits: ['4 of 5 builds running']}); row({says: true, on: [3]}); row({says: true}); row({state: 'merged'});""").splitlines()
        self.assertEqual(said, ['#1 T ready to merge', '#1 T waits for #3 and #4 (#4 is no longer open) holds up #8, #9 waits', '#1 T still a draft · doesn’t say for whom waits', '#1 T 4 of 5 builds running waits',
                                '#1 T waits for #3 waits', '#1 T waits for something it names waits', '#1 T merged'])

    def test_differences_stage(self):
        row = {'id': 'A', 'status': 'In progress', 'finding': 'checked'}
        self.assertTrue(records.stage(row, {'A': 'checked'})['in_main'])
        self.assertFalse(records.stage(row, {})['in_main'])
        self.assertIsNone(records.stage(dict(row, finding=''), {}))


class VanishedBranch(unittest.TestCase):
    def test_a_branch_deleted_meanwhile_is_left_out(self):
        where = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, where, True)

        def git(*args):
            return subprocess.run(['git', '-C', where, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid', *args], capture_output=True, text=True, check=True).stdout.strip()
        git('init', '-q', '-b', 'main')
        git('commit', '-q', '--allow-empty', '-m', 'a')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        git('commit', '-q', '--allow-empty', '-m', 'b')
        rows = [{'name': name, 'head': head, 'commit': head, 'ahead': 1, 'at': time.time(), 'unpushed': 1} for name, head in (('work/gone', '1' * 40), ('work/here', git('rev-parse', 'HEAD')))]
        of = type('C', (), {'repo': where})
        self.assertEqual([b['name'] for b in repo.unshipped(of, rows, [])], ['work/here'])
        self.assertEqual(clashes.Clashes(of).look([dict(b, tree='') for b in rows])['looked'], 0)      # nor does it stop the others; an empty commit changes nothing

    def test_what_each_branch_holds_is_asked_for_at_once(self):
        where = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, where, True)

        def git(*args):
            return subprocess.run(['git', '-C', where, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid', *args], capture_output=True, text=True, check=True).stdout.strip()

        def commit(name, *start):
            if start:
                git('checkout', '-q', '-b', *start)
            git('commit', '-q', '--allow-empty', '-m', name)
            return git('rev-parse', 'HEAD')
        git('init', '-q', '-b', 'main')
        base = commit('base')
        a, a2 = commit('a', 'x', 'main'), commit('a2')
        b = commit('b', 'y', a)
        git('merge', '-q', '--no-ff', '-m', 'both', 'x')
        both = git('rev-parse', 'HEAD')
        ids, held = repo.own([a2, b, both, base], [base], where)
        names = lambda bits: {c for n, c in enumerate(ids) if bits >> n & 1}
        self.assertEqual({h: names(v) for h, v in held.items()}, {a2: {a, a2}, b: {a, b}, both: {a, a2, b}, base: set()})      # the merge itself is no work
        self.assertEqual(repo.own([], [base], where), ([], {}))
        git('update-ref', 'refs/remotes/origin/main', base)
        of = repo.Branches(type('C', (), {'repo': where}))
        asked, run = [], repo.run
        with unittest.mock.patch.object(repo, 'run', lambda cmd, *more, **named: asked.append(cmd[1]) or run(cmd, *more, **named)):
            first = of.look()
            self.assertIn('rev-list', asked)
            asked.clear()
            self.assertEqual(of.look(), first)
            self.assertNotIn('rev-list', asked)             # nothing moved: nothing is reckoned
            git('update-ref', 'refs/remotes/origin/z', both)
            self.assertEqual({b_['unpushed'] for b_ in of.look()['local']}, {0})      # the server has it all now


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
        self.assertEqual((len(got), sum(p['state'] == 'open' for p in got), got[0]['number']), (55, 40, 40))      # the open ones first

    def test_one_head_not_fetched_hides_no_other(self):
        def git(*args):
            return subprocess.run(['git', '-C', self.dir, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid', *args],
                                  capture_output=True, text=True, check=True).stdout.strip()
        git('init', '-q', '-b', 'main')
        git('commit', '-q', '--allow-empty', '-m', 'a')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        git('checkout', '-q', '-b', 'work/x')
        git('commit', '-q', '--allow-empty', '-m', 'b')
        branch = {'name': 'work/x', 'head': git('rev-parse', 'HEAD'), 'ahead': 1, 'at': time.time(), 'unpushed': 1}
        pull = lambda head: {'state': 'open', 'head': head, 'branch': 'other'}
        config_ = type('C', (), {'repo': self.dir})
        self.assertEqual(repo.unshipped(config_, [branch], [pull('1' * 40), pull(git('rev-parse', 'HEAD'))]), [])
        self.assertEqual(len(repo.unshipped(config_, [branch], [pull('1' * 40)])), 1)

    def test_pushed_under_another_name_is_pushed(self):
        def git(*args):
            return subprocess.run(['git', '-C', self.dir, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid', *args],
                                  capture_output=True, text=True, check=True).stdout.strip()
        git('init', '-q', '-b', 'main')
        git('commit', '-q', '--allow-empty', '-m', 'a')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        git('checkout', '-q', '-b', 'fix/x')
        git('commit', '-q', '--allow-empty', '-m', 'b')
        git('update-ref', 'refs/remotes/origin/work/other', 'HEAD')
        git('commit', '-q', '--allow-empty', '-m', 'c')
        try:
            rows = repo.look(type('C', (), {'repo': self.dir}))['local']
        except subprocess.CalledProcessError as e:
            self.assertIn('ahead-behind', e.stderr)         # git before 2.41
            return
        self.assertEqual({b['name']: b['unpushed'] for b in rows}, {'main': 0, 'fix/x': 1})

    def test_two_branches_that_change_one_function(self):
        def git(*args):
            return subprocess.run(['git', '-C', self.dir, '-c', 'user.name=t', '-c', 'user.email=t@t.invalid',
                                   '-c', 'core.autocrlf=false', *args], capture_output=True, text=True, check=True).stdout.strip()
        base = ['int fly(int a)', '{', '    int x = 1;', '    int b = 2;', '    int c = 3;', '    int d = 4;',
                '    int e = 5;', '    return a;', '}', '', 'int land(int a)', '{', '    return a;', '}', '']

        def branch(name, start, *edits):
            git('checkout', '-q', '-b', name, start)
            text = flights.read_text(os.path.join(self.dir, 'ship.c'))
            for old, new in edits:
                self.assertIn(old, text)
                text = text.replace(old, new, 1)
            with open(os.path.join(self.dir, 'ship.c'), 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            git('commit', '-q', '-am', name)
            rows.append({'name': name, 'head': git('rev-parse', 'HEAD'), 'ahead': 1, 'at': time.time(), 'tree': name})
        rows = []
        git('init', '-q', '-b', 'main')
        with open(os.path.join(self.dir, 'ship.c'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(base))
        git('add', '.')
        git('commit', '-q', '-m', 'a')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        branch('top', 'main', ('x = 1', 'x = 10'))
        branch('top-more', 'top', ('int land(int a)\n{\n', 'int land(int a)\n{\n    a++;\n'))     # holds "top" whole
        branch('end', 'main', ('return a;', 'return a + 1;'))
        branch('same-line', 'main', ('x = 1', 'x = 20'))
        branch('same-change', 'main', ('x = 1', 'x = 10'))
        branch('new-one', 'main', ('int land', 'int hover(int a)\n{\n    return 0;\n}\n\nint land'))
        rows[1]['tree'] = rows[2]['tree'] = ''      # "top", which "top-more" holds, is open
        objects = git('count-objects')
        got = clashes.Clashes(type('C', (), {'repo': self.dir})).look(rows)
        self.assertEqual(objects, git('count-objects'))         # a trial merge leaves nothing behind
        pairs = {frozenset(p['branches']): p for p in got['pairs']}
        self.assertEqual(set(pairs), {frozenset(x) for x in (
            ('top-more', 'end'), ('top-more', 'same-line'), ('end', 'same-line'), ('end', 'same-change'),
            ('same-line', 'same-change'))})
        for p in pairs.values():
            self.assertEqual(p['functions'], [{'file': 'ship.c', 'name': 'fly'}])
        line, quiet = pairs[frozenset(('top-more', 'same-line'))], pairs[frozenset(('top-more', 'end'))]
        self.assertTrue(line['live'])
        self.assertFalse(quiet['live'])                         # nobody has "end" open
        if line['tried']:                                       # an older git has no trial merge
            self.assertEqual((line['stuck'], quiet['tried']), (['ship.c'], False))      # only those in work are tried
        # "same-line" as main took it: moved on around it, and with other line ends.
        self.assertFalse(any(p['superseded'] for p in got['pairs']))
        git('checkout', '-q', 'main')
        with open(os.path.join(self.dir, 'ship.c'), 'w', encoding='utf-8', newline='\r\n') as f:
            f.write('\n'.join(base).replace('x = 1', 'x = 20').replace('e = 5', 'e = 50'))
        git('commit', '-q', '-am', 'taken')
        git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        later = clashes.Clashes(type('C', (), {'repo': self.dir})).look(rows)
        for p in later['pairs']:
            self.assertEqual(p['superseded'], ['same-line'] if 'same-line' in p['branches'] else [])
            self.assertFalse(p['live'] and p['superseded'])
        self.assertTrue(any(p['superseded'] for p in later['pairs']))
        # What was read and tried is kept across a restart, and only what is new is asked of git.
        of = type('C', (), {'repo': self.dir, 'state': tempfile.mkdtemp(dir=self.dir)})
        first, asked, run = clashes.Clashes(of).look(rows), [], repo.run
        with unittest.mock.patch.object(repo, 'run', lambda cmd, *more, **named: asked.append(cmd) or run(cmd, *more, **named)):
            again = clashes.Clashes(of)
            self.assertEqual(again.look(rows)['pairs'], first['pairs'])
            self.assertFalse([c for c in asked if 'log' in c or 'merge-tree' in c])
            branch('late', 'top', ('b = 2', 'b = 20'))
            more_ = again.look(rows)
            self.assertEqual(sum('log' in c for c in asked), 1)
        self.assertEqual({len(p['branches']) for p in more_['pairs']}, {2})
        self.assertTrue(any('late' in p['branches'] for p in more_['pairs']))
        with unittest.mock.patch.object(clashes.Clashes, 'merge', lambda *a: None):     # no time left: it says so
            self.assertTrue(all(p['waits'] == p['live'] and not p['tried'] for p in clashes.Clashes(type('C', (), {'repo': self.dir})).look(rows)['pairs']))
        told = list(alarms.of_code({'clashes': got}, time.time()))
        self.assertEqual({a['kind'] for a in told}, {'watch'})
        self.assertEqual(len(told), sum(p['live'] for p in got['pairs']))
        many = [dict(line, branches=['a', str(n)]) for n in range(9)]
        self.assertEqual([(a['key'], a['title'].split()[0]) for a in alarms.of_code({'clashes': {'pairs': many, 'count': {'live': 40}}}, time.time())], [('clash:many', '40')])
        # Open, but untouched for more than a day: nobody works on it now. And only the newest are told one by one.
        of = clashes.Clashes(type('C', (), {'repo': self.dir}))
        self.assertEqual(of.look([dict(b, at=b['at'] - 90000) for b in rows])['count']['live'], 0)
        with unittest.mock.patch.object(clashes.Clashes, 'TOLD', 1):
            few = of.look(rows)
        self.assertLess(len(few['pairs']), sum(few['count'].values()))
        self.assertEqual(few['old'], ['same-line'])

    def test_what_many_trial_merges_answer(self):
        self.assertEqual(clashes.trials('1\0' + 'a' * 40 + '\0\0' + '0\0' + 'b' * 40 + '\0x.c\0y z.c\0\0' + '1\0' + 'c' * 40 + '\0\0'), [[], ['x.c', 'y z.c'], []])
        self.assertEqual(clashes.trials(''), [])

    def test_a_hunks_lines_without_white_space(self):
        patch = 'diff --git a/x.c b/x.c\n--- a/x.c\n+++ b/x.c\n@@ -1,2 +1 @@\n-  a  b;\r\n-\n+\tc d;\n@@ -9 +8,0 @@\n--- x;\n'
        self.assertEqual(clashes.blocks(patch), [('x.c', ['a b;'], ['c d;']), ('x.c', ['--x;'], [])])
        only = 'diff --git a/x.%s b/x.%s\n@@ -1 +1 @@\n-  a = 1;\n+      a  =  1;\n'
        self.assertEqual(clashes.blocks(only % ('c', 'c')), [])
        self.assertEqual(len(clashes.blocks(only % ('py', 'py'))), 1)       # there it means something

    def test_two_methods_of_one_name(self):
        lines = ['class A:', '    def go(self):', '        return 1', '', 'class B:', '    def go(self):', '        return 2', 'def go():', '    pass']
        self.assertEqual([clashes.class_at(lines, n) for n in (1, 3, 7, 9)], ['', 'A.', 'B.', ''])
        self.assertEqual(clashes.class_at(lines[:2] + ['# at the edge', ''] + lines[2:], 5), 'A.')
        patch = ('commit ' + 'a' * 40 + '\ndiff --git a/x.py b/x.py\n@@ -3 +3 @@ def go(self):\n-        return 0\n+        return 1\n'
                 '@@ -7 +7 @@ def go(self):\n-        return 0\n+        return 2\n@@ -9 +9 @@ def go():\n-    x\n+    pass\n')
        got = clashes.changes(patch, lambda commit, path: lines if (commit, path) == ('a' * 40, 'x.py') else [])
        self.assertEqual(set(got), {('x.py', 'A.go'), ('x.py', 'B.go'), ('x.py', 'go')})

    def test_a_method_taken_out_is_looked_up_as_it_was(self):
        """One branch takes A.go out, another changes it: the same function."""
        before = ['class A:', '    def go(self):', '        return 1', '', '    def stay(self):', '        pass']
        texts = {('a' * 40 + '^', 'x.py'): before, ('a' * 40, 'x.py'): ['class A:', '    def stay(self):', '        pass']}
        head = 'commit ' + 'a' * 40 + '\ndiff --git a/x.py b/x.py\n--- a/x.py\n+++ b/x.py\n'
        gone = clashes.changes(head + '@@ -2,3 +1,0 @@ class A:\n-    def go(self):\n-        return 1\n-\n', lambda *of: texts.get(of, []))
        edited = clashes.changes(head + '@@ -3 +3 @@ def go(self):\n-        return 1\n+        return 2\n',
                                 lambda c, path: before if c.endswith('^') else before[:2] + ['        return 2'] + before[3:])
        self.assertEqual((set(gone), set(edited)), ({('x.py', 'A.go')}, {('x.py', 'A.go')}))

    def test_what_stands_in_quotes_keeps_its_spaces(self):
        self.assertEqual(clashes.bare('  x = a +  b;', 'x.c'), clashes.bare('x=a+b;', 'x.c'))
        self.assertNotEqual(clashes.bare('return "a b";', 'x.c'), clashes.bare('return "ab";', 'x.c'))

    def test_a_change_counts_as_taken_only_at_its_place(self):
        old = ['int fly()', '{', 'return 1;', '}']
        new = ['int fly()', '{', 'return 2;', '}']
        land = '\nint land()\n{\nreturn 2;\n}\n'
        self.assertFalse(clashes.taken(land + '\n'.join(old) + '\n', old, new))
        self.assertTrue(clashes.taken(land + '\n'.join(new) + '\n', old, new))
        same = ['{', 'return 1;', '}'], ['{', 'return 2;', '}']             # neighbours that are alike everywhere
        self.assertFalse(clashes.taken(land + '\n'.join(old) + '\n', *same))
        self.assertTrue(clashes.taken('\na\nb\nc\n', ['a', 'b'], ['a', 'b', 'c']))      # put in at the end
        self.assertFalse(clashes.taken('\na\nb\n', ['a', 'b'], ['a', 'b', 'c']))
        self.assertFalse(clashes.taken('\na\nb\n', ['a', 'b'], ['a']))    # taken out, but still there
        self.assertTrue(clashes.taken('\na\n', ['a', 'b'], ['a']))

    def test_the_function_a_change_is_in(self):
        patch = ('diff --git a/x.py b/x.py\n--- a/x.py\n+++ b/x.py\n@@ -1,0 +2 @@\n+import os\n'
                 '@@ -9 +10 @@ def old(self):\n-    a = 1\n+    a = 2\n@@ -20,0 +22,2 @@ def old(self):\n+    def new(self):\n+        pass\n'
                 'diff --git a/y.md b/y.md\n--- a/y.md\n+++ b/y.md\n@@ -1 +1 @@ def no():\n-a\n+b\n')
        self.assertEqual(set(clashes.changes(patch)), {('x.py', 'old'), ('x.py', 'new')})


class Waiting(unittest.TestCase):
    def test_waiting_for_another_source_is_not_a_fault(self):
        def not_yet():
            raise board.NotYet()
        source = board.Source('x', 'x', 90, not_yet)
        source.turn()
        self.assertIsNone(source.error)
        self.assertEqual(source.at, 0.0)
        self.assertLess(source.every - source.took, 5)


class HowItEnded(unittest.TestCase):
    """A flight's outcome is more than its exit code."""

    def kind(self, run, answers=(), looked_into=False):
        return outcomes.told(run, [{'what': f'do {i}', 'answer': a} for i, a in enumerate(answers, 1)], looked_into)

    def test_the_labs_word_on_a_hang_counts_and_older_files_need_three_signs(self):
        got = self.kind({'games hung': ['client'], 'halt ms': {'client': 20400}}, ['done', 'no answer'])
        self.assertEqual((got['kind'], got['who'], got['step'], got['seconds'], got['why']), ('hang', 'client', 2, 20, 'client hung, silent for 20 s'))
        old = {'halt ms': {'alpha': 76035, 'beta': 38}}
        self.assertEqual(self.kind(old, ['done', 'no answer'], True)['who'], 'alpha')
        for run, answers, looked in ((old, ['no answer'], False), (old, ['done'], True), ({'halt ms': {'alpha': 900}}, ['no answer'], True), ({}, ['no answer'], True),
                                     (dict(old, **{'games hung': []}), ['no answer'], True)):      # the lab looked and found none
            self.assertEqual(self.kind(run, answers, looked)['kind'], 'clean', (run, answers, looked))

    def test_a_crash_wins_over_a_hang_and_a_hang_over_a_miss(self):
        everything = {'games crashed': 2, 'games hung': ['beta']}
        self.assertEqual(self.kind(everything, ['no ship'])['why'], '2 games crashed')
        self.assertEqual(self.kind(dict(everything, **{'server stopped': True}))['who'], 'server')
        self.assertEqual(self.kind({'games hung': ['beta'], 'games crashed': 0}, ['no ship'])['kind'], 'hang')
        got = self.kind({}, ['done', 'no ship'])
        self.assertEqual((got['kind'], got['step'], got['why']), ('missed', 2, 'step 2, \u201cdo 2\u201d, found no ship'))
        self.assertEqual(self.kind({}, ['never lost', 'never over', 'failed', 'disabled'])['kind'], 'clean')       # only the scene knows what it wanted
        self.assertEqual(outcomes.told({'halt ms': None}, None, True)['kind'], 'clean')

    def test_a_server_that_refused_to_start_did_not_crash(self):
        run = {'server': 'ours', 'server stopped': True}
        for log, why in (('a\n[00:00:00.353] [ERROR] [init] --x: needs --y\n\n', '--x: needs --y'), ('a\n==== 2026-12-31 22:55:03 not starting: cannot play this ====\n', 'cannot play this')):
            got = outcomes.told(run, [], False, log)
            self.assertEqual((got['kind'], got['why']), ('broke', 'our server didn’t start: ' + why))
        for where in ('Q:\\some\\place\\data/modes/', '/some/place/data/modes/', '.\\place\\'):
            self.assertEqual(outcomes.refused(f'==== not starting: cannot play this: {where}four.json: it is odd ===='), 'cannot play this: four.json: it is odd')
        self.assertEqual(outcomes.refused('[0] [ERROR] [init] Cannot use the scripts of that game: The script Some/Mod.py is odd'), 'it can’t use the scripts of that game')
        for log in ('', '[00:00:00.353] [ERROR] [init] x\n[00:01:00.000] [INFO ] [net] y'):        # it ran
            self.assertEqual(outcomes.told(run, [], False, log)['kind'], 'crash')
        self.assertEqual(outcomes.told(dict(run, server='stock'), [], False, '[1] [ERROR] [init] x')['kind'], 'crash')

    def test_what_is_read_of_a_recording(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertIsNone(outcomes.of(d))
            for name, body in (('run.json', {'server': 'ours', 'openbc_build': 'abcdef12 99', 'machine': 'alpha', 'machine trusted': True, 'halt ms': {'a': 60000}}), ('steps.json', [{'answer': 'no answer'}])):
                with open(os.path.join(d, name), 'w') as f:
                    json.dump(body, f)
            self.assertEqual(outcomes.of(d)['kind'], 'clean')
            open(os.path.join(d, 'hang.txt'), 'w').close()
            got = outcomes.of(d)
            self.assertEqual((got['kind'], got['trusted'], got['machine'], got['build'], got['ours']), ('hang', True, 'alpha', 'abcdef12', True))

    def test_a_day_is_counted_and_each_recording_read_once(self):
        said, asked = {'a': {'kind': 'clean'}, 'b': {'kind': 'hang'}, 'c2': {'kind': 'missed'}, 'd': {'kind': 'clean'}, 'e': {'kind': 'crash'}}, []
        o = outcomes.Outcomes(lambda d: asked.append(d) or said.get(d))
        ended = [(NOW - 10, ['a'], False), (NOW - 20, ['b'], False), (NOW - 30, ['c1', 'c2'], False), (NOW - 40, ['d'], True), (NOW - 50, ['e'], True),
                 (NOW - 60, ['gone'], False), (NOW - 60, [], True), (NOW - 90000, ['old'], False)]
        known, tally = o.look(ended, NOW)
        self.assertEqual(tally, {'clean': 1, 'hang': 1, 'missed': 1, 'broke': 2, 'crash': 1, 'unread': 1})
        self.assertNotIn('old', known)
        del asked[:]
        o.look(ended, NOW)
        self.assertEqual(asked, ['c1', 'gone'])                 # not here yet, perhaps on their way
        o.look(ended, NOW + 7200), asked.clear(), o.look(ended, NOW + 7200)
        self.assertEqual(asked, [])                             # two hours later they will not come any more
        with unittest.mock.patch.object(outcomes, 'AT_ONCE', 2):
            fresh = outcomes.Outcomes(lambda d: said.get(d))
            self.assertEqual([fresh.look(ended[:5], NOW)[1]['unread'] for _ in range(3)], [1, 0, 0])


class AskedFor(unittest.TestCase):
    """What a scene asked for, beside what happened: by the lab's own judge."""
    SCENE = {'players': ['Alpha', 'Beta'], 'steps': [
        {'do': 'fire', 'look': 'hurt', 'events': ['Beta shield 1 falls', 'Alpha target=Beta']},
        {'do': 'end', 'look': 'lost', 'events': ['Beta deaths +1', 'round over']}]}

    def step(self, shield, target, deaths, state='flying'):
        ship = lambda gear, shields: {'gear': gear, 'hull': '*', 'shields': shields, 'at': [0, 0, 0], 'id': '5', 'player': None, 'age': 0.1, 'dead': '0'}
        side = {'ships': {'Alpha': ship('target=' + target, '100,100'), 'Beta': ship('target=Alpha', f'100,{shield}')}, 'scores': f'2:0,3:0 2:0,3:{deaths} ', 'state': state, 'players': '2:Alpha,3:Beta', 'messages': []}
        return {'alpha': side, 'beta': json.loads(json.dumps(side))}

    def judge(self, steps):
        import stock_controls
        return [(x['what'], x['met']) for x in asked.judged(self.SCENE, steps, stock_controls)]

    def test_the_labs_judge_says_what_happened(self):
        what = ['Beta’s rear shield is hit', 'Alpha targets Beta', 'Beta is destroyed', 'the round ends']
        self.assertEqual(self.judge([self.step(60, 'Beta', 0), self.step(60, 'Beta', 1, 'round over')]), list(zip(what, [True] * 4)))
        self.assertEqual(self.judge([self.step(100, '-', 0), self.step(100, '-', 0)]), list(zip(what, [False] * 4)))
        self.assertEqual(self.judge([self.step(60, 'Beta', 0)]), list(zip(what, [True, True, False, False])))         # it ended before
        unknown = self.step(60, 'Beta', 0)
        for side in unknown.values():
            side['ships']['Beta']['shields'] = None
        self.assertEqual(self.judge([unknown])[0], (what[0], None))

    def test_a_run_that_says_it_itself_is_believed(self):
        rows = [{'what': 'the towed ship moves', 'wanted': 'at least 20', 'happened': '0.0', 'met': False, 'step': 5}, {'what': 'a', 'met': True}, {'what': 'b', 'met': None}]
        got = asked.of({'scene': 'tow 1 ab', 'asked': rows}, None)
        self.assertEqual(got, {'scene': 'tow', 'of': 3, 'met': 1, 'unknown': 1, 'unmet': [rows[0] and {k: rows[0][k] for k in ('what', 'wanted', 'happened', 'step')}]})
        for run in ({}, {'asked': []}, {'asked': ['x'], 'scene': 'nosuch 1 abcdef12'}):
            self.assertIsNone(asked.of(run, [{}]))
        one = dict(got, unmet=[]), dict(got)
        self.assertEqual(asked.table([(one[1], True, False), (one[0], True, False), (one[1], False, False)]),
                         [{'scene': 'tow', 'what': 'the towed ship moves', 'wanted': 'at least 20', 'step': 5, 'modded': False, 'ours': [1, 2], 'original': [1, 1]}])

    def test_every_event_of_every_scene_can_be_said(self):
        import scenes
        said = {asked.words(e) for versions in scenes.SCENES.values() for v in versions for s in v['steps'] for e in s.get('events', ())}
        self.assertTrue(said)
        self.assertEqual([x for x in said if '{}' in x or not x.strip()], [])
        self.assertEqual([asked.words('Alpha ' + x) for x in ('phasers=1/1', 'tractor=2/0', 'hears 44', 'kills +2')], ['Alpha’s phasers are on', 'Alpha’s tractor beam is off', 'Alpha’s game gets message 44', 'Alpha: kills +2'])
        name, version = next((n, v[-1]) for n, v in scenes.SCENES.items())
        self.assertEqual(asked.scene_of(scenes.name_of(name, version)), version)
        self.assertIsNone(asked.scene_of(name + ' 1 00000000'))


class Handover(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)

    def write(self, name, text):
        with open(os.path.join(self.dir, name), 'w', encoding='utf-8') as f:
            f.write(text)
        return os.path.join(self.dir, name)

    def test_every_waiting_line_is_read_and_none_guessed(self):
        self.write('ladder.md', '')
        path = self.write('takeover.md', 'now: x\nnext: y\nwaiting for: Ladder: a cell\nwaiting for: owner: D-02\nwaiting for: the flights: all\n')
        got = sessions.status_file(path)
        self.assertEqual([(w['on'], w['what']) for w in got['waits']], [('ladder', 'a cell'), ('owner', 'D-02'), ('', 'the flights: all')])
        self.assertEqual(sessions.status_file(self.write('a.md', 'waiting for: nothing\n'))['waits'], [])
        self.assertEqual(sessions.status_file(self.write('b.md', 'waiting for:\nnow: z\n'))['waits'], [])

    def test_a_visit_lasts_until_half_an_hour_without_a_look(self):
        path = os.path.join(self.dir, 'looks.json')
        looks = handover.Looks(path)
        looks.look(100000)
        looks.look(101000)
        self.assertEqual(looks.since, 0)          # nothing to count from yet, and none made up
        again = handover.Looks(path)            # the server was started again
        again.look(110000)
        again.look(110100)
        self.assertEqual(again.since, 101000)

    def test_what_changed(self):
        self.write('2026-01-02-combat-hull-shape.md', 'saw: too thin\nsure: likely\n')
        self.write('2026-01-02-sweeps-repair.md', 'saw: no repair\ntaken back: it was the scene\n')
        self.write('notes.md', 'saw: not one\n')
        step = lambda at, status: {'at': at, 'status': status, 'why': 'w'}
        changes = {'A': [step(1, 'Open'), step(20, 'Matched')], 'B': [step(1, 'Matched'), step(20, 'In progress')],
                   'C': [step(1, 'Matched')], 'D': [step(20, 'Matched'), step(30, 'Open')]}
        events = [{'kind': 'cleared', 'key': k, 'text': 'Cleared: ' + k} for k in ('pairs', 'pairs', 'stuck:x', 'lost:y')]
        got = handover.summary(10, events + [{'kind': 'code', 'key': 'pr:1', 'text': 'PR #1 merged: z'}], changes,
                               handover.findings(self.dir), {'lost:y'})
        self.assertEqual(([c['id'] for c in got['closed']], [c['id'] for c in got['again']]), (['A'], ['B']))
        self.assertEqual(([f['from'] for f in got['found']], [f['taken_back'] for f in got['withdrawn']]), (['combat'], ['it was the scene']))
        self.assertEqual((got['over'], got['merged']), (['pairs'], ['PR #1 merged: z']))

    def test_strangers_read_no_findings(self):
        self.assertEqual(web.public({'findings': [{'saw': 'x'}], 'alarms': []})['findings'], [])


class Telemetry(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.path = os.path.join(self.dir, 'reader.json')
        with open(self.path, 'w', encoding='utf-8') as f:
            json.dump({'url': 'http://store.invalid:1', 'user': 'r', 'password': 'hidden-word'}, f)

    def test_a_full_store_is_an_alarm(self):
        row = {'room_bytes': '5', 'ours_bytes': '99', 'cap_bytes': '100', 'stopped': 1, 'over_cap': 1, 'hours_left': 5.5}
        got = telemetry.look(self.path, lambda request, timeout: io.BytesIO(json.dumps({'data': [row]}).encode()))
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:stopped'])
        self.assertTrue(web.public({'telemetry': got, 'alarms': []})['telemetry']['full'])    # also signed out
        got['full'] = False
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:cap'])
        got['over_cap'] = False
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:room'])
        got['hours_left'] = None
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:full'])
        got['ours_bytes'] = 1
        self.assertEqual(list(alarms.of_telemetry({'telemetry': got}, 0)), [])

    def test_a_store_without_the_newest_views_is_read_all_the_same(self):
        def ask(code):
            def answer(request, timeout):
                q = request.data.decode()
                if 'store_forecast' in q or 'lost_by_session' in q:
                    raise urllib.error.HTTPError('http://store.invalid', code, 'no', {}, None)
                row = {'room_bytes': '5', 'ours_bytes': '99', 'cap_bytes': '100', 'stopped': 1, 'over_cap': 0, 'kept': '0', 'damaged': '0', 'checked': 0}
                return io.BytesIO(json.dumps({'data': [] if q in (telemetry.SENDERS, telemetry.FILED, telemetry.TALLY, telemetry.WATCH, telemetry.LACKING) else [row]}).encode())
            return answer
        got = telemetry.look(self.path, ask(404))
        self.assertIsNone(got['hours_left'])
        self.assertEqual([a['key'] for a in alarms.of_telemetry({'telemetry': got}, 0)], ['telemetry:stopped'])
        self.assertEqual(telemetry.health(self.path, ask(404))['lost'], [])
        for read in (telemetry.look, telemetry.health):         # any other trouble is told
            with self.assertRaisesRegex(RuntimeError, '^the store answered 500$'):
                read(self.path, ask(500))

    def test_what_arrived_is_told_by_run(self):
        def sender(run, **more):
            return dict({'run': run, 'source': 'bot', 'server': 'ours', 'machine': 'm', 'build': 'b', 'scene': 's', 'first': 0,
                         'last': 90, 'ended': 1, 'connected': 0, 'told': '100', 'missing': '0', 'lost': 0, 'buffer_worst': 0,
                         'buffer': 0, 'delay_ms': 0, 'delay_worst_ms': 0, 'rate': 0, 'ahead': -1}, **more)
        answers = {telemetry.SENDERS: [sender('good'), sender('torn', missing='26'), sender('torn'),
                                       sender('flying', ended=0, connected=1, missing='3', buffer=0.9), sender('gone', ended=0)],
                   telemetry.LOST: [], telemetry.FILED: [], telemetry.GROWTH: [{'ours_bytes': '1', 'days_of_room': None}], telemetry.KEPT: [{'kept': '2', 'damaged': '1', 'checked': 50}],
                   telemetry.TALLY: [{'state': 4, 'runs': '5700', 'newest': 95}, {'state': 1, 'runs': '7', 'newest': 40}],
                   telemetry.WATCH: [sender('flying', ended=0, connected=1, missing='3', buffer=0.9), sender('gone', ended=0)],
                   telemetry.LACKING: [{'run': 'torn', 'source': 'bot', 'told': '200', 'missing': '26', 'lost': '0', 'away': '26', 'last': 90}]}

        def ask(request, timeout):
            got = answers[request.data.decode()]
            if got is None:
                raise urllib.error.HTTPError('http://store.invalid', 500, 'no', {}, None)
            return io.BytesIO(json.dumps({'data': got}).encode())
        got = telemetry.health(self.path, ask)
        self.assertEqual(got['tally'], {'whole': 5700, 'gaps': 7})          # of the whole day, not of those listed
        runs = {r['run']: r for r in got['runs']}
        self.assertEqual({k: r['state'] for k, r in runs.items()}, {'good': 'whole', 'torn': 'gaps', 'flying': 'sending', 'gone': 'silent'})
        self.assertAlmostEqual(runs['torn']['arrived'], 0.87)
        self.assertIsNone(got['growth']['days_of_room'])
        self.assertEqual([a['key'] for a in alarms.of_sending({'sending': got}, 100)], ['sending:kept', 'sending:silent', 'sending:lost', 'sending:buffer'])
        self.assertEqual([a['key'] for a in alarms.of_sending({'sending': got}, 9999)], ['sending:kept', 'sending:unchecked', 'sending:buffer'])
        self.assertEqual(list(alarms.of_sending({}, 0)), [])
        # The list for the page is full of old flights with holes: neither the alarms nor the newest word go by it.
        answers[telemetry.SENDERS] = [sender(f'old{i}', missing='9', last=5) for i in range(telemetry.SHOWN)]
        full = telemetry.health(self.path, ask)
        self.assertEqual([a['key'] for a in alarms.of_sending({'sending': full}, 100)], ['sending:kept', 'sending:silent', 'sending:lost', 'sending:buffer'])
        self.assertEqual((full['newest'], full['runs'][0]['last']), (95, 5))
        answers[telemetry.TALLY] = []
        self.assertIsNone(telemetry.health(self.path, ask)['newest'])
        answers[telemetry.KEPT] = None                                      # one question too big for the store: the rest is told
        got = telemetry.health(self.path, ask)
        self.assertEqual((got['kept'], got['damaged'], len(got['runs'])), (None, None, telemetry.SHOWN))
        self.assertIn('sending:kept', [a['key'] for a in alarms.of_sending({'sending': got}, 100)])

    def test_rows_lost_and_rows_not_arrived_are_two_things(self):
        def sender(run, **more):
            return dict({'run': run, 'source': 'bot', 'told': 100, 'missing': 0, 'lost': 0, 'ahead': 0, 'ended': 0,
                         'connected': 1, 'last': 90, 'buffer': 0}, **more)
        senders = [sender('quiet', missing=20), sender('quiet', missing=5), sender('told', missing=30, lost=12), sender('good')]
        told = [{'run': 'told', 'source': 'bot', 'lost': '10', 'last': 80}, {'run': 'old', 'source': 'server', 'lost': '7', 'last': 5}]
        got = {x['run']: (x['lost'], x['away'], x['share']) for x in telemetry.losses(senders, told)}
        self.assertEqual(got, {'quiet': (0, 25, .125), 'told': (12, 18, .3), 'old': (7, 0, None)})
        two = [sender('two', lost=20), sender('two', missing=20)]           # one lost its last rows, the other has a hole
        self.assertEqual([(x['lost'], x['away']) for x in telemetry.losses(two, [])], [(20, 20)])
        self.assertEqual([(x['lost'], x['away']) for x in telemetry.losses(two, [{'run': 'two', 'source': 'bot', 'lost': '25', 'last': 1}])], [(25, 15)])

        filed = telemetry.losses(senders, told, [{'run': 'quiet', 'source': 'bot', 'filed': '20'}])
        self.assertEqual({x['run']: x['filed'] for x in filed}, {'quiet': 20, 'told': None, 'old': None})       # not told is not nought

        def keys(now):
            runs = [{'run': p['run'], 'last': p['last'], 'senders': [dict(p, state=telemetry.state_of(p))]} for p in senders]
            return [a['key'] for a in alarms.of_sending({'sending': {'runs': runs, 'watch': [p for r in runs for p in r['senders']], 'lost': telemetry.losses(senders, told)}}, now)]
        self.assertEqual((keys(100), keys(9999)), (['sending:lost'], []))
        senders[-1]['ahead'] = 4500                                    # it cannot be known whether it still sends
        self.assertEqual(keys(9999), ['sending:clock'])
        self.assertEqual(telemetry.state_of(sender('x', ahead=4500, ended=1)), 'whole')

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
        for read in (telemetry.look, telemetry.health):
            asked.clear()
            with self.assertRaises(RuntimeError) as caught:
                read(self.path)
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
        ends = {os.path.join(state, 'f'): (100.0, 30.0, False, False)}
        jobs = {'jobs': [{'build': 'next 8f663ba', 'server': 'ours', 'state': 'leased', 'machine': 'alpha'},
                         {'build': 'next 8f663ba', 'server': 'stock', 'state': 'leased', 'machine': 'gamma'},
                         {'build': 'next 8f663ba', 'server': 'stock', 'state': 'done', 'machine': 'alpha', 'ended': 9},
                         {'build': 'next 8f663ba', 'server': 'ours', 'runner': 'campaign', 'live': {'server': 'original'}, 'state': 'failed', 'machine': 'gamma', 'ended': 9},
                         {'build': 'next 8f663ba', 'server': 'ours', 'runner': 'campaign', 'live': {'server': 'ours'}, 'state': 'failed', 'machine': 'delta', 'ended': 9}]}
        check = {'name': 's', 'checks': [{'at': time.time(), 'ok': True}]}
        got = b.look([check], ends, jobs, {'beta': 'camp-1'})
        self.assertEqual((got['machines'].get('gamma'), got['machines']['alpha']['last']), (None, ''))   # the original's
        one = next(u for u in got['used'] if u['build'] == 'next 8f663ba')
        self.assertEqual((one['flying'], one['done'], one['broke'], one['recorded'], one['machines']), (1, 0, 1, 1, ['alpha']))     # broke: the original's crash is not ours
        self.assertEqual(got['machines']['beta']['now'], ['camp-1'])
        self.assertEqual(len(builds.Builds(type('C', (), {'state': state, 'shared': state})).checks), 1)    # kept

    def test_a_broken_main_is_an_alarm(self):
        snap = {'main': {'commits': [{'sha': 'abc', 'at': 1, 'checks': [{'name': 'Linux', 'state': 'failure'}]}]}}
        self.assertIn('main:abc', [a['key'] for a in alarms.of_code(snap, time.time())])

    def test_why_a_check_failed_is_not_told_without_sign_in(self):
        snap = {'alarms': [], 'builds': {'checks': [{'ok': False, 'lines': ['secret words']}]},
                'telemetry': {'builds': [{'said': 'secret words'}]}}
        self.assertNotIn('secret', json.dumps(web.public(snap)))

    def test_the_way_to_main_is_not_shown_without_sign_in(self):
        snap = {'alarms': [dict(kind='watch', key='clash:security/leak-fix:b', title='security/leak-fix and b change the same function', detail='bc_secret', since=0, view='code'),
                           dict(kind='broken', key='lost:alpha', title='alpha is not heard from', detail='', since=0, view='fleet')],
                'thought of later': ['security/leak-fix'], 'now': 5,
                'repo': {'local': [{'name': 'security/leak-fix', 'commit': 'abc'}]},
                'unshipped': [{'name': 'security/leak-fix', 'ahead': 3}],
                'clashes': [{'branches': ['a', 'b'], 'function': 'bc_secret'}]}
        out = web.public(snap)
        self.assertNotIn('repo', out)
        self.assertNotIn('unshipped', out)
        self.assertNotIn('clashes', out)
        self.assertNotIn('security', json.dumps(out))
        self.assertNotIn('bc_secret', json.dumps(out))
        self.assertEqual((set(out), [a['key'] for a in out['alarms']]), ({'alarms', 'now'}, ['lost:alpha']))      # only what is named goes out


class Campaign(unittest.TestCase):
    TEXT = ('start\tpair\tscene\tverdict\n1\tp1\tkill\tDIFFERENT\n2\tp2\tkill\tNO COMPARISON\n# refused\tp2\n'
            '# 3 stopped: x\nstart\tscene\tpair\tverdict\tverdict_all\n4\tram\tp3\tINCONCLUSIVE\tMATCHED\n')

    def test_refused_pairs_are_no_results_and_each_part_has_its_columns(self):
        rows, refused = machines.pairs_of(self.TEXT)
        self.assertEqual([(r['pair'], r['scene'], r['verdict']) for r in rows], [('p1', 'kill', 'DIFFERENT'), ('p3', 'ram', 'INCONCLUSIVE')])
        self.assertEqual((refused, rows[1]['verdict_all']), (1, 'MATCHED'))

    def test_as_the_campaigns_own_reader(self):
        try:
            import campaign
        except ImportError:
            self.skipTest('campaign.py cannot be loaded here')
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'campaign.tsv')
            with open(path, 'w', encoding='utf-8') as f:
                f.write(self.TEXT)
            self.assertEqual(machines.pairs_of(self.TEXT)[0], campaign.rows(path))


class Views(unittest.TestCase):
    def make(self, text):
        d = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, d)
        for name, what in (('view.py', text), ('a.js', 'x')):
            with open(os.path.join(d, name), 'w', encoding='utf-8') as f:
                f.write(what)
        return os.path.join(d, 'view.py')

    def test_a_view_and_the_limits_of_one(self):
        good = "ID='extra'\nLABEL='Extra'\nROUTES={'/api/extra/x': lambda q, s: {'s': s}}\nSTATIC={'/extra.js': 'a.js'}\n"
        self.assertEqual(views.load(self.make(good))['id'], 'extra')
        for bad in (good.replace('/api/extra/x', '/api/state'), good.replace("'a.js'", "'../a.js'"), good.replace("'/extra.js'", "'/app.js'"),
                    good.replace("'a.js'", "'view.py'")):
            with self.assertRaises(ValueError):
                views.load(self.make(bad))

    def test_a_broken_one_hides_no_other(self):
        good = "ID='extra'\nLABEL='Extra'\n"
        c = type('C', (), {'views': [self.make('1/0'), self.make(good.replace('extra', 'state')), self.make(good)]})
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertIn('extra', views.find(c, web.OWN))
            self.assertNotIn('state', views.find(c, web.OWN))

    def test_a_view_with_a_dataclass(self):
        text = ("from __future__ import annotations\nimport dataclasses\nID='extra'\nLABEL='Extra'\n"
                "@dataclasses.dataclass\nclass Row:\n    name: str\n    more: dataclasses.KW_ONLY = None\n")
        path = self.make(text)
        self.assertEqual(views.load(path)['id'], 'extra')
        name = next(n for n, m in sys.modules.items() if getattr(m, '__file__', None) == path)
        self.addCleanup(sys.modules.pop, name)
        with open(path, 'w', encoding='utf-8') as f:
            f.write('1/0  # broken now')
        with self.assertRaises(ZeroDivisionError):
            views.load(path)
        self.assertEqual(sys.modules[name].ID, 'extra')                     # the one that works is left

    def test_a_view_is_told_where_the_store_is(self):
        text = "import os\nID='extra'\nLABEL=os.environ.get('OPENBC_TELEMETRY_STORE', 'none')\n"
        was = os.environ.pop('OPENBC_TELEMETRY_STORE', None)
        try:
            for named, label in ((None, 'none'), ('login.json', 'login.json')):
                c = type('C', (), {'views': [self.make(text)], 'telemetry': named})
                self.assertEqual(views.find(c, web.OWN)['extra']['label'], label)
        finally:
            os.environ.pop('OPENBC_TELEMETRY_STORE', None)
            if was is not None:
                os.environ['OPENBC_TELEMETRY_STORE'] = was


class RealGames(unittest.TestCase):
    """tools/real_games: what is said of each original game, from the files its pilot and the server leave."""
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location('real_games_view', os.path.join(ROOT, 'tools', 'real_games', 'view.py'))
        cls.view = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.view)

    def write(self, folder, name, joined, counts, extra=(), handlers=None, frames=()):
        """A game that begins at 1000, comes in at `joined` and counts every 10 s from then on."""
        rows = [(1000, 'state', 'started'), (1001, 'nonerefs', 7446), *extra]
        if joined:
            rows += [(joined - 1, 'network', 'status 2, host 1'), (joined, 'told', 'Connection completed.  Loading...'), (joined + 1, 'state', 'flying')]
            rows += [(joined + 2 + 10 * i, 'nonerefs', n, *(() if handlers is None else (handlers, 1))) for i, n in enumerate(counts)]
            rows += [(joined + 3, 'message', 25, ''), (joined + 4, 'message', 26, ''), (joined + 5, 'message', 26, ''), (joined + 5, 'message', 7, '')]
        with open(os.path.join(folder, name + '.log'), 'w') as f:
            f.write(''.join('\t'.join(map(str, (i, *r))) + '\n' for i, r in enumerate(sorted(rows, key=lambda r: r[0]))) + '99\t12')
        with open(os.path.join(folder, name + '.frames'), 'w') as f:
            f.write(''.join(f'1000\t60\t0\t60\t0\t900\t{n}\n' for n in frames))

    def record(self, folder, **more):
        with open(os.path.join(folder, 'run.json'), 'w') as f:
            json.dump(dict({'scene': 'three 1 abc', 'server': 'ours', 'began': 990, 'ended': 1330, 'openbc_build': 'b1', 'no_draw': '64'}, **more), f)

    def test_three_games_side_by_side(self):
        with tempfile.TemporaryDirectory() as d:
            falls = [10000 - 100 * i for i in range(31)]
            self.write(d, 'alpha', None, (), [(1004, 'network', 'status 2, host 1'), (1005, 'dialog', 'pressed', 'Cancel')], frames=(5000, 4000, 20, 25))
            self.write(d, 'alpha2', 1020, falls, [(1100, 'state', 'dead'), (1110, 'state', 'flying')], handlers=0, frames=(5000, 4000, 20, 2600, 30))
            self.write(d, 'beta', 1020, [10459] * 31, [(1005, 'dialog', 'pressed', 'OK')], handlers=4)
            self.write(d, 'gamma', 1020, [300, 200, 5])
            open(os.path.join(d, 'gamma.rpt'), 'w').close()
            with open(os.path.join(d, 'server.log'), 'w') as f:
                for who, n in (('Alpha', 1), ('Alpha', 3), ('Captain4', 9), ('Beta', 2)):
                    f.write(f'[1] [INFO ] [net] slot=1 player name: {who}\n' + f'[1] [INFO ] [combat] {who} fired pulse -> Captain7\n' * n)
                f.write('[1] [INFO ] [combat] Beta fired torpedo (no lock)\n')
            self.record(d)
            run = self.view.read(d)
            refused, falling, kept, gone = run['games']
            self.assertEqual([g['why'] for g in run['games']], ['refused', 'stayed', 'stayed', 'crashed'])
            self.assertEqual([g['fix'] for g in run['games']], [None, False, True, None])     # nobody looked: not known
            self.assertEqual((refused['joined'], refused['line'], refused['seen']), (None, [], None))
            self.assertEqual(falling['line'][-1][1], 7000)
            self.assertAlmostEqual(falling['left'], 700, delta=5)                             # 10 a second
            self.assertEqual((falling['deaths'], falling['stall']), (1, [2.6, 3.0]))           # not the seconds of its start
            self.assertAlmostEqual(sum(b - a for a, b in falling['aboard']), 291, delta=2)
            self.assertIsNone(kept['left'])
            self.assertEqual(gone['line'][-1][1], 5)
            self.assertEqual(kept['seen'], {'torpedo': 1, 'pulse': 2})
            self.assertEqual([refused['shots'], falling['shots'], kept['shots'], gone['shots']], [{'torpedo': 0, 'pulse': 1}, {'torpedo': 0, 'pulse': 3}, {'torpedo': 1, 'pulse': 2}, None])
            self.assertIsNone(run['quiet'])
            self.record(d, **{'server args': ['--named-shots-after', '2000']})
            self.assertTrue(self.view.read(d)['quiet'])

    def test_a_count_that_falls_only_with_its_own_ships(self):
        with tempfile.TemporaryDirectory() as d:
            self.write(d, 'beta', 1020, [10000] * 10 + [9910] * 11 + [9820] * 10, [(1120, 'state', 'dead'), (1125, 'state', 'flying'), (1230, 'state', 'dead'), (1235, 'state', 'flying')], handlers=4)
            self.write(d, 'gamma', 1020, [10000 - 90 * i for i in range(31)], [(1120, 'state', 'dead'), (1125, 'state', 'flying')], handlers=0)
            self.record(d)
            beta, gamma = self.view.read(d)['games']
            self.assertEqual(beta['falls'], [180, 0])
            self.assertEqual((beta['left'], round(beta['ships_left'])), (None, 109))
            self.assertGreater(gamma['falls'][1], 2000)
            self.assertIsNone(gamma['ships_left'])
            self.assertGreater(gamma['left'], 0)
        with tempfile.TemporaryDirectory() as d:                                               # the reserve without the handlers
            self.write(d, 'beta', 1020, [4010000 - 170 * i for i in range(31)], handlers=0)
            self.write(d, 'gamma', 1020, [10000] * 31, handlers=4)
            self.record(d)
            self.assertEqual([(g['fix'], g['reserve']) for g in self.view.read(d)['games']], [(False, True), (True, False)])
        close = [[t, 1000 - 10 * (t > 50) - 10 * (t > 60)] for t in range(100)]
        self.assertEqual(self.view.falls(close, [50, 60], 0), [20, 0])                         # none counted twice

    def test_a_recording_is_read_once_and_again_when_it_grew(self):
        with tempfile.TemporaryDirectory() as d:
            one, keep = os.path.join(d, 'runs', 'a', 'one'), os.path.join(d, 'state', 'kept.json')
            os.makedirs(one)
            self.record(one)
            runs = self.view.Runs([os.path.join(d, 'runs')], keep)
            runs.load()
            self.assertEqual([r for _, r in runs.known.values()], [None])                      # no game in it counted
            self.write(one, 'beta', 1020, [10459] * 4, handlers=4)
            runs.load()
            self.assertEqual(len(runs.known[one][1]['games']), 1)
            again = self.view.Runs([os.path.join(d, 'runs')], keep)
            with open(keep) as f:
                again.known = json.load(f)
            with unittest.mock.patch.object(self.view, 'read', side_effect=AssertionError('read again')):
                again.load()
                self.assertEqual([r['id'] for r in again.look()['runs']], ['a/one'])
                for _ in range(200):
                    if not again.busy:
                        break
                    time.sleep(.05)
            self.assertFalse(again.busy)
            self.assertEqual(len(again.known), 1)
            told = self.view.Runs([os.path.join(d, 'runs')], told={os.path.join(d, 'runs', 'a'): False})
            for quiet, says in ((None, {'quiet': False, 'quiet_told': True}), (True, {})):         # a recording's own word goes first
                self.assertEqual(told.by_hand(one, {'quiet': quiet}), says)
            self.assertEqual(told.by_hand(one.replace('one', 'two') + 'b', {'quiet': None}), {'quiet': False, 'quiet_told': True})
            self.assertEqual(told.by_hand(os.path.join(d, 'runs', 'ab', 'one'), {'quiet': None}), {})


class SeenBy(unittest.TestCase):
    """A ship flies 10 units a second along x; what is seen of it lies half a second behind."""

    def rows(self, holes=(), late=.5):
        view, true = [], []
        for b in range(100):
            at, x = b * 200 + 190, (b * .2 + .19) * 10
            true.append([7, b, 70, at, 100 + at / 1000, 1, 0, 0, 10, x, 0, 0, 1, 0, 0])
            if b not in holes:
                view.append([7, b, 0, 0, x - 10 * late, 0, 0, 1, 0, 0])
        return view, true, [[b] for b in range(100) if b not in holes]

    def test_the_distance_is_taken_at_one_moment(self):
        ships, holes, game = seen.compare(*self.rows(), 200)
        self.assertEqual((list(ships), holes, game(1000)), ([70], [], 101.0))
        self.assertTrue(all(abs(r[7] - 5.1) < .02 for r in ships[70][:-1]), ships[70][:3])
        s = seen.summary(ships, [], [])
        self.assertAlmostEqual(s['behind'], .51, 2)

    def test_what_is_not_on_record_is_no_difference(self):
        """Rows that wait in a file must not look like lag."""
        view, true, heard = self.rows(holes=range(40, 60))
        ships, holes, _ = seen.compare(view, true, heard, 200)
        self.assertEqual(holes, [[108.0, 112.0]])
        self.assertFalse([r for r in ships[70] if 108.1 < r[0] < 111.9])
        self.assertLess(max(r[7] for r in ships[70] if r[7] is not None), 5.2)
        ships, _, _ = seen.compare(self.rows()[0], [r for r in true if not 40 <= r[1] < 60], self.rows()[2], 200)
        self.assertTrue(all(r[7] is None for r in ships[70] if 108.3 < r[0] < 111.9))      # the server's side is missing
        self.assertLess(max(r[7] for r in ships[70] if r[7] is not None), 7.2)
        self.assertEqual(seen.compare([], [], [], 200)[:2], ({}, []))

    def test_a_ship_that_is_gone_or_burns_is_not_compared(self):
        view, true, heard = self.rows()
        for r in view[50:]:
            r[2:] = [1, 0, 0, 0, 0, 0, 0, 0]
        for r in true[30:]:
            r[6] = 1
        ships, _, _ = seen.compare(view, true, heard, 200)
        self.assertEqual((len(ships[70]), sum(r[7] is not None for r in ships[70])), (50, 30))

    def test_between_two_rounds_nothing_is_compared(self):
        """Players stop telling where they are there, and drift on: no lag."""
        rounds = [['round.start', '0'], ['round.end', '5000'], ['round.start', '9000'], ['round.end', '15000']]
        pauses = seen.between(rounds, 20000)
        self.assertEqual(pauses, [[5000, 9000], [15000, 20000]])
        ships, holes, _ = seen.compare(*self.rows(), 200, pauses)
        self.assertEqual([r[0] for r in ships[70] if r[7] is not None][24:26], [105.0, 110.2])
        self.assertEqual((holes, max(r[0] for r in ships[70] if r[7] is not None)), ([], 115.0))

    def test_a_player_is_found_by_ship_and_time(self):
        ships = [[1, 7, 0, 100, 11, 1, 'm'], [2, 7, 200, 300, 12, 1, 'm'], [3, 8, 0, 300, 13, 2, 'm']]     # number 7 is used again
        own = [['90', 0, 7, 5, 95, ''], ['91', 0, 7, 205, 290, 'm'], ['92', 1, 8, 0, 300, 'other']]
        got = seen.watchers(own, ships)
        self.assertEqual({c: [(w[0], w[4]) for w in l] for c, l in got.items()}, {11: [(90, True)], 12: [(91, True)], 13: [(92, False)]})

    def test_slowness_is_told_beside_the_moment(self):
        server = [[t, 1.0, 31.0, 0.0, 'ships'] for t in range(20)]
        server[9] = [9, 2.0, 3844.0, 0.0, 'flush']
        line = [[t, 30, 0] for t in range(20)]
        self.assertEqual(seen.was_slow(seen.slow(server, line, 10.5)), (True, False))
        self.assertEqual(seen.was_slow(seen.slow(server, line, 15)), (False, False))
        self.assertEqual(seen.slow([], [], 5), [None] * 6)
        rows = {70: [[t + .5, 0, 0, 0, 1, 0, 0, 9.0 if t == 10 else 5.0 if t == 11 else .2, 6, 0] for t in range(20)]}
        s = seen.summary(rows, server, line)
        self.assertEqual([(m['at'], m['far'], m['was']) for m in s['moments']], [(10.5, 9.0, (True, False))])       # one moment, not its neighbour too

    def test_when_no_phaser_could_fire(self):
        def row(at, bank, why, ship=1):
            return [str(at), ship, bank, f'Phaser {bank}', why, 1, 3, 20, 700]
        rows = [row(0, 0, 'outside arc'),                                       # the other one was not asked yet
                row(100, 0, 'may'), row(100, 1, 'outside arc'),
                row(5000, 0, 'charging'), row(7000, 1, 'may'),                  # nothing for two seconds
                row(9000, 1, 'charging'), row(9100, 0, 'may'),                  # too short to be one
                row(12000, 0, 'outside arc'), row(15000, 0, 'may'),
                row(20000, 0, 'charging')]                                      # and never told how it went on
        self.assertEqual(seen.waits(rows), [[5000, 7000, {'charging': 1, 'outside arc': 1}], [12000, 15000, {'outside arc': 1, 'charging': 1}]])
        self.assertEqual([w[0] for w in seen.waits(rows, [[13000, 13200]])], [5000])       # a yes may be missing there
        self.assertEqual(seen.waits(rows + [row(20500, 0, 'may', ship=2)])[-1][0], 12000)       # another ship's phaser is no answer
        self.assertEqual(seen.silences([1, 2, 4], 0, 6000), [[3000, 4000], [5000, 6000]])
        self.assertEqual(seen.firing([], [], None), {'told': [], 'waits': []})

    def test_an_answer_does_not_outlast_a_gap(self):
        def row(at, bank, why):
            return [str(at), 1, bank, f'Phaser {bank}', why, 1, 3, 20, 700]
        rows = [row(0, 0, 'charging'), row(0, 1, 'may'), row(9000, 1, 'outside arc'), row(12000, 1, 'may'),
                row(13000, 0, 'charging'), row(13000, 1, 'charging'), row(15000, 0, 'may')]
        self.assertEqual([w[:2] for w in seen.waits(rows)], [[9000, 12000], [13000, 15000]])
        self.assertEqual([w[:2] for w in seen.waits(rows, [[4000, 5000]])], [[13000, 15000]])       # what the first one said since is not known

    def test_a_number_that_is_another_ships_now_brings_no_old_place_along(self):
        view, true, heard = self.rows()
        view = [r for r in view if not 50 <= r[1] < 60]            # nobody saw the new ship for two seconds
        for r in true[50:]:
            r[2] = 71
            r[9] += 500
        for r in view[50:]:
            r[4] += 500
        ships, _, _ = seen.compare(view, true, heard, 200)
        self.assertEqual((len(ships[70]), len(ships[71])), (50, 40))
        self.assertLess(max(r[7] for l in ships.values() for r in l if r[7] is not None), 6)

    def test_without_the_servers_rows_there_is_an_empty_answer(self):
        self.assertEqual(seen.compare(self.rows()[0], [], self.rows()[2], 200), ({}, [], None))
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'reader.json')
            with open(path, 'w') as f:
                json.dump({'url': 'http://store.invalid:1', 'user': 'r', 'password': 'p'}, f)

            def ask(request, timeout):
                q = request.data.decode()
                rows = ([{'server': 'ours', 'game': 9, 'first': 0}] if 'AS game' in q else
                        [['9', 1, 7, 1000, 9000, 'm']] if "event = 'bot.ship'" in q and 'any(machine)' in q else
                        [[70, 7, 1000, 9000, 11, 1, 'm']] if 'any(conn)' in q else
                        [[2]] if "'bot.view')" in q else [['3', 9, 9, 9] + [1] * 20] if 'took_us' in q else [])
                return io.BytesIO(json.dumps({'data': rows}).encode())
            got = seen.Seen(path, ask).get('run-1', 70)
            self.assertEqual((got['ships'], got['others']['n'], got['fire']['pilot']['waits']), ([], 0, []))

    def test_the_worst_moments_are_those_of_the_part_shown(self):
        """Six bad moments in the first part, a lesser one in the fourth: that one has to be told there."""
        bad = {**{100 + 50 * i: 9.0 for i in range(6)}, 2000: 5.0}
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'reader.json')
            with open(path, 'w') as f:
                json.dump({'url': 'http://store.invalid:1', 'user': 'r', 'password': 'p'}, f)

            def ask(request, timeout):
                q = request.data.decode()
                span, ms = re.search(r'BETWEEN (-?\d+) AND (\d+)', q), re.search(r'intDiv\(toUnixTimestamp64Milli\(ts\), (\d+)\)', q)
                edge = re.search(r'game_time > ([\d.-]+) AND game_time <= ([\d.e+]+)', q)
                ms = int(ms[1]) if ms else 0
                steps = [b for b in range(0, 7200000 // ms) if int(span[1]) <= b * ms <= int(span[2])] if span and ms else []
                rows = ([{'server': 'ours', 'game': 7200, 'first': 0, 'last': 7200}] if 'AS game' in q else
                        [[int(max(0, float(edge[1])) * 1000), int(min(7200, float(edge[2])) * 1000)]] if edge else
                        [['9', 1, 7, 0, 7200000, 'm']] if "event = 'bot.ship'" in q and 'any(machine)' in q else
                        [[70, 7, 0, 7200000, 11, 1, 'm']] if 'any(conn)' in q else
                        [[b] for b in steps] if "'bot.view')" in q else
                        [[7, b, 0, 0, bad.get(b * ms // 1000, 0) if b * ms % 1000 == 0 else 0, 0, 0, 1, 0, 0] for b in steps] if "event = 'bot.view'" in q else
                        [[7, b, 70, (b + 1) * ms - 1, ((b + 1) * ms - 1) / 1000, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0] for b in steps] if "argMax(ship, ts)" in q else [])
                return io.BytesIO(json.dumps({'data': rows}).encode())
            of = seen.Seen(path, ask)
            first, fourth = (of.get('run-1', 70, p) for p in (0, 3))
            self.assertEqual(([m['far'] for m in first['own']['moments']], [m['far'] for m in fourth['own']['moments']]), ([9.0] * 5, [5.0]))
            at = [r[0] for s in fourth['ships'] for r in s['rows']]
            self.assertTrue(1800 < min(at) < 1805 and 2395 < max(at) <= 2400, (min(at), max(at)))

    def test_the_original_goes_by_the_wall_clock(self):
        """Its watcher tells no game time that could be used; the battle beside it goes by the wall clock too."""
        view, true, heard = self.rows()
        for r in true:
            r[4] = 0
        ships, _, game = seen.compare(view, true, heard, 200, first_word=.19)
        self.assertEqual((game(1190), [r[0] for r in ships[70][:3]]), (1.0, [.01, .21, .41]))
        self.assertTrue(battle.by_wall({'server': 'stock', 'game': 3}) and battle.by_wall({'server': 'ours', 'game': 0}))
        self.assertFalse(battle.by_wall({'server': 'ours', 'game': '3.5'}))

    def test_nobody_asks_with_other_words(self):
        s = seen.Seen('nowhere', None)
        for run in ("x' OR 1", '', None, 'a b'):
            self.assertIsNone(s.get(run))
        self.assertTrue(battle.NAME.fullmatch('c-host-3/try1'))          # flights of the farm


class CaptainNames(unittest.TestCase):
    def test_the_captains_names_are_the_bots_and_no_person_is_taken_for_one(self):
        source = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'bot', 'bot_mind.c')
        with open(source, encoding='utf-8') as f:
            names = re.findall(r'"(Captain [A-Z][a-z]+)"', f.read())
        self.assertEqual(names, ['Captain ' + n for n in battle.CAPTAINS_NAMES])
        for name in names + ['Captain', 'Captain2', 'Cap7']:
            self.assertTrue(battle.PILOT.fullmatch(name), name)
        for name in ('Captain Kirk', 'Captain Arden Smith', 'Arden', 'John Doe'):
            self.assertIsNone(battle.PILOT.fullmatch(name), name)


class Battle(unittest.TestCase):
    """A store that answers each kind of question with what is written here."""

    def setUp(self):
        self.asked, self.last, self.ended, self.name, self.hits = [], 1000.0, 1, '', None
        self.akiras = (2, 2)                # the connection of each of the two
        self.mod, self.game, self.bots = '', 100.0, False
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.path = os.path.join(self.dir, 'reader.json')
        with open(self.path, 'w') as f:
            json.dump({'url': 'http://store.invalid:1', 'user': 'r', 'password': 'p'}, f)

    def ask(self, request, timeout):
        q = request.data.decode()
        self.asked.append(q)
        ship = [1, 0, 1, 'Galaxy', self.name, 2, 1, 0] + [0.0] * 9
        akira = [[2, '' if self.mod else 'Akira', '', 3, conn, 3] + [0.0] * 9 + [80.0] * 8 for conn in self.akiras]
        found = (
            ('max(game_time) AS game', [{'server': 'ours', 'scene': 's', 'machine': 'm', 'build': 'b',
                                         'first': 900.0, 'last': self.last, 'game': self.game}]),
            ("argMin(n['x'], ts) AS x", [ship + [500.0] + [100.0] * 6 + [50.0],
                                         [1, 5] + ship[2:] + [250.0, 0.0] + [100.0] * 5 + [50.0],
                                         [2, 0] + akira[0], [3, 5] + akira[1]]),
            ('openbc.modded', [{'run': 'run-1', 'mod': self.mod}] if self.mod else []),
            ("event = 'bot.ship'", [[70, 'Cap1', 1000, 9000]] if self.bots else []),
            ("AND conn > 0 GROUP BY 1, 2", [[1, 70, 1000, 9000], [2, 71, 1000, 2000], [7, 70, 9500, 9900]]),
            ('maxMap(n)', [[1, {'Hull': 1000.0, 'Bridge': 40.0}]]),
            ("max(if(mapContains(n, 'hull')", [[1] + [1000.0] * 8]),
            ('producer_health', [{'run': 'run-1', 'last': self.last, 'ended': self.ended}]),
            ("s['weapon']", self.hits or [[1.0, 1, 2, 'phasers', 30.0, 30.0, 0.0, 4, 0, 0, 0, 0],
                             [2.0, 1, 3, 'torpedo', 70.0, 20.0, 50.0, 0, 0, 0, 0, 9]]),
            ("event = 'shot.end'", [[2.0, 9, 1.0, 0, 0, 0], [3.0, 10, 0.0, 0, 0, 0]]),
            ("'player.leave', 'round.start'", [[50.0, 'ship.lost', 2, 1, '', 0, 'Akira'],
                                               [99.0, 'player.leave', 1, -1, '', 0, ''],
                                               [99.0, 'ship.lost', 1, -1, '', 0, 'Galaxy']]),
            ('AS health', [[1, 0, {'object': 7, 'Hull': 500.0}, 'Galaxy'], [1, 0, {'Bridge': 40.0}, 'Galaxy'],
                           [1, 2, {'Bridge': 10.0, 'Hull': 500.0}, 'Galaxy']]),
            ("event = 'player.leave'", [[1, 'Ann'], [7, 'Bert']]),
            ("event IN ('net.packet.in'", [[1, 'net.packet.in', 500, 5], [1, 'net.packet.out', 900, 5]]),
            ("event = 'phaser.damage'", [[1, 10, 3]]),
            ('quantile(0.99)', [[3000, 170.0, 700.0, 40000.0, 12.0]]))
        rows = next((r for key, r in found if key in q), [])
        return io.BytesIO(json.dumps({'data': rows}).encode())

    def test_a_flight_is_put_together(self):
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertEqual([p['key'] for p in d['players']], [1, 2])          # the third ship is the second player's next
        self.assertEqual(d['ships'][0]['rows'][1][10:12], [50.0, 0.0])      # per cent of the most it had
        self.assertEqual(d['systems'][1], [[0.0, {'Hull': 100.0, 'Bridge': 100.0}], [2.0, {'Bridge': 25.0}]])
        self.assertEqual(d['tally']['pairs'], [[1, 2, 2, 100, 50, 50]])
        self.assertEqual(d['tally']['torpedoes'], [2, 1])
        self.assertEqual([m[1] for m in d['marks']], ['ship.lost', 'player.leave', 'ship.left'])
        said = ' '.join(f[0] for f in d['findings'])
        for part in ('Ann (Galaxy) did the most damage: 100, 100 %', '1 ship lost, the first after 50 s: Player 2 (Akira)',
                     '1 of 2 torpedoes', 'worst took 40 ms'):
            self.assertIn(part, said)

    def test_a_battle_from_the_track_file_alone(self):
        """No seats, no hits, no headings: names tell the ships apart, and what is not known is not said to be none."""
        def row(key, name):
            return [key, 0, -1, 'Galaxy', name, 0, 0, 3] + [1.0, 2.0, 3.0, 0, 0, 0, 5.0, 0, 0] + [100.0] * 7 + [-1]
        asked = []

        def ask(request, timeout):
            q = request.data.decode()
            asked.append(q)
            mine = "source = 'server track'" in q
            found = (('max(game_time) AS game', [{'server': 'ours' if mine else '', 'scene': 's', 'machine': '', 'build': 'b', 'first': 900.0, 'last': 990.0, 'game': 0}]),
                     ("argMin(n['x'], ts) AS x", [row(11, 'Captain2'), row(12, 'John Doe'), row(13, 'Captain2')]),
                     ("event = 'track.death'", [[40.0, 'ship.lost', 11, 0, '', 0, 'Galaxy']]), ('quantile(0.5)(n[\'took_us\'])', [[0, None, None, 0, 0]]),
                     ('producer_health', [{'run': 'run-1', 'last': 990.0, 'ended': 1}]))
            return io.BytesIO(json.dumps({'data': next((r for key, r in found if key in q), [])}).encode())
        d = battle.Battles(self.path, ask).get('run-1')
        self.assertEqual((d['track'], d['live'], d['clock'], d['spread'], d['hits']), (True, False, 'wall', None, []))
        self.assertEqual([(p['who'], p['key']) for p in d['players']], [('Captain2', 11), ('John Doe', 12)])
        self.assertEqual([m[:3] for m in d['marks']], [[40.0, 'ship.lost', 11]])
        self.assertTrue(any("cityHash64(n['object'], s['name'])" in q and "n['dead']" in q for q in asked))
        self.assertEqual([p['who'] for p in battle.public(d)['players']], ['Captain2', 'Player 1'])
        self.assertNotIn('John', json.dumps(battle.public(d)))
        own = battle.Battles(self.path, self.ask).get('run-1')          # a server that told by itself is read as before
        self.assertFalse(own['track'])
        self.assertFalse(any("source = 'server track'" in q or 'cityHash64(n[' in q for q in self.asked))

    def test_the_list_marks_what_a_track_file_told(self):
        def ask(request, timeout):
            q = request.data.decode()
            found = ((battle.RUNS, [{'run': r, 'server': 'ours', 'scene': 's', 'machine': 'm', 'build': 'b', 'started': 5, 'track': t} for r, t in (('a', 0), ('b', 1), ('c', 1))]),
                     (battle.TRACKED % "'b', 'c'", [{'run': 'b', 'ships': 3, 'lost': 1}]), ('uniqIf(slot', [{'run': 'a', 'event': 'ship.state', 'n': 9, 'slots': 2}]),
                     ('uniqExact(run, ship)', [{'n': 0}]), ('sum(ticks)', [{'ticks': 0, 'took': 0, 'worst': 0, 'late': 0}]))
            return io.BytesIO(json.dumps({'data': next((r for key, r in found if key in q), [])}).encode())
        got = [(r['run'], r.get('track', False), r['ships'], r['hits'], r['lost'], r['live']) for r in battle.look(self.path, ask)['runs']]
        self.assertEqual(got, [('a', False, 2, 0, 0, False), ('b', True, 3, None, 1, False), ('c', True, None, None, None, False)])

    def test_a_modded_ship_is_never_a_stock_one(self):
        self.mod = 'A Mod 1.0'
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertEqual((d['modded'], [p['classes'] for p in d['players']]), ('A Mod 1.0', [['Galaxy'], ['ship type 3']]))
        self.assertTrue(d['systems'])
        shown = battle.public(d)
        self.assertEqual((shown['modded'], shown['systems']), ('A Mod 1.0', None))        # the mod's names of parts stay here
        self.assertEqual(battle.Battles(self.path, self.ask).get('run-1', 0.0)['ships'][1]['class'], 'ship type 3')
        self.mod = ''
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertEqual((d['modded'], d['players'][1]['classes']), ('', ['Akira']))
        self.assertTrue(battle.public(d)['systems'])

    def test_a_long_flight_is_read_in_parts(self):
        self.game = 7300.0
        b = battle.Battles(self.path, self.ask)
        d = b.get('run-1', -1.0, 3)
        self.assertEqual((d['parts'], d['part'], d['long'], d['whole']), (12, 3, 600, 7300.0))      # the short rest is in the last
        self.assertTrue(any("event = 'hit'" in q and 'game_time > 1800.0 AND game_time <= 2400.0' in q for q in self.asked))
        self.assertEqual(d['ships'][0]['rows'][0][10], 50.0)                # hurt already, and 100 % is of the whole flight
        self.assertEqual(d['systems'][1][0], [0.0, {'Hull': 50.0, 'Bridge': 100.0}])
        self.assertEqual([b.get('run-1', -1.0, p)['part'] for p in (None, 0, 99)], [0, 0, 11])
        self.assertEqual(b.get('run-1', -1.0, 11)['long'], 700)
        self.last, self.ended, self.asked[:] = time.time(), 0, []
        d = battle.Battles(self.path, self.ask).get('run-1')                # live: the last minutes
        self.assertEqual((d['live'], d['part'], d['long']), (True, None, 600))
        self.assertTrue(any("event = 'hit'" in q and 'game_time > 6700.0' in q for q in self.asked))
        self.assertEqual([web.part_of(x) for x in ('3', '', '-1', 'x', '1234567')], [3, None, None, None, None])

    def test_people_are_numbered_and_captains_named(self):
        self.assertEqual(battle.crew([[1, 70, 0, 50], [2, 71, 0, 50], [7, 70, 60, 90], [9, 72, 60, 90]],
                                     [[70, 'Cap1', 0, 55], [72, '#0123456789abcdef', 60, 90]], {2: 'Ann', 7: 'Ann'}),
                         {1: ('Cap1', 0), 2: ('', 1), 7: ('', 1), 9: ('Captain 1', 0)})
        # the same captain twice in the same ship number, and a person in between
        self.assertEqual(battle.crew([[1, 70, 0, 50], [2, 70, 60, 90], [3, 70, 100, 150]], [[70, 'Cap1', 0, 55], [70, 'Cap1', 98, 150]], {}),
                         {1: ('Cap1', 0), 2: ('', 1), 3: ('Cap1', 0)})
        self.assertIn('GROUP BY 1, 2, proc, slot', battle.CAPTAINS)
        # names kept back: two captains stay two, one who comes back stays one, and nobody is called like another
        a, b = '#' + 'a' * 16, '#' + 'b' * 16
        self.assertEqual(battle.crew([[n, 70 + n, 0, 50] for n in range(4)], [[70, a, 0, 50], [71, b, 0, 50], [72, a, 0, 50], [73, 'Captain 1', 0, 50]], {}),
                         {0: ('Captain 2', 0), 1: ('Captain 3', 0), 2: ('Captain 2', 0), 3: ('Captain 1', 0)})
        ships = {1: {'player': 1}, 2: {'player': 2}, 3: {'player': 3}}
        men = [{'key': k, 'slot': k, 'classes': [c], 'captain': who, 'person': 0} for k, who, c in ((1, 'Cap1', 'Akira'), (2, '', 'Akira'), (3, 'Cap1', 'Galaxy'))]
        got = battle.together(men, ships)
        self.assertEqual([(p['key'], p['slot'], p['classes']) for p in got], [(1, 3, ['Akira', 'Galaxy']), (2, 2, ['Akira'])])
        self.assertEqual(ships[3]['player'], 1)

    def test_a_persons_name_leaves_the_scoreboard_for_everybody(self):
        path = os.path.join(os.path.dirname(self.path), 'server.log')
        with open(path, 'w', encoding='utf-8') as f:
            f.write('\n'.join('[00:00:%02d.0] [INFO] [%s] %s' % x for x in (
                (1, 'handshake', 'slot=12 player name: John Doe'), (2, 'game', 'slot=12 ship initialized: Galaxy (species=3)'),
                (3, 'game', 'slot=15 player name: Cap14'), (4, 'game', 'slot=15 ship initialized: Akira (species=1)'),
                (5, 'combat', 'John Doe fired torpedo -> Cap14 (ammo 9)'), (6, 'combat', 'torpedo hit: John Doe -> Cap14, 50.0 dmg'),
                (7, 'combat', 'Cap14 destroyed by torpedo from John Doe'))) + '\n')
        c = scoreboard.by_server_log(scoreboard.Logs(os.path.dirname(path), 'server.log'))
        self.assertEqual((c['who']['John Doe']['kills'], c['who']['John Doe']['hits'], c['who']['John Doe']['shots']), (1, 1, 1))
        shown = web.public({'scoreboard': {'sessions': [{'count': c}]}})['scoreboard']['sessions'][0]['count']
        self.assertNotIn('Doe', json.dumps(shown))
        self.assertIn('Cap14', shown['who'])
        self.assertIn('Player 1 in a Galaxy on Cap14', json.dumps(shown))

    def test_public_games_name_captains_only(self):
        said = lambda rows: '\n'.join('[00:%02d:00.0] [INFO ] [%s] %s' % r for r in rows) + '\n'
        with open(os.path.join(self.dir, 'g1.log'), 'w', encoding='utf-8') as f:
            f.write(said([(0, 'handshake', 'slot=1 player name: Captain2'), (0, 'game', 'slot=1 ship initialized: Akira (species=1)'),
                          (1, 'handshake', 'slot=2 player name: Cap7'), (1, 'game', 'slot=2 ship initialized: Galaxy (species=3)'),
                          (2, 'handshake', 'slot=3 player name: John Doe'), (2, 'game', 'slot=3 ship initialized: Galaxy (species=3)'),
                          (5, 'combat', 'Captain2 destroyed by torpedo from John Doe'), (9, 'combat', 'Cap7 fired torpedo (no lock)')]))
        with open(os.path.join(self.dir, 'g1-bots.log'), 'w', encoding='utf-8') as f:
            f.write(said([(0, 'bot', 'Captain2: joining'), (0, 'bot', 'Captain2: in game')]))
        got = scoreboard.Games(self.dir).look()
        g = got['games'][0]
        self.assertEqual((len(got['games']), g['captains'], g['long'], g['live'], g['count']['who']['John Doe']['kills']), (1, ['Captain2'], 540, True, 1))
        self.assertIsNone(scoreboard.Games('').look())
        snap = {'games': got, 'alarms': [], 'sources': {'games': {}}}
        shown = web.public(snap)['games']
        self.assertEqual(list(shown['games'][0]['count']['who']), ['Captain2', 'Player 1', 'Player 2'])     # Cap7 is a person here
        for name in ('Doe', 'Cap7', 'g1'):
            self.assertNotIn(name, json.dumps(shown))
        self.assertNotIn('games', json.dumps(public.outside(snap, [])))
        self.assertIn('Player 2', json.dumps(public.outside(snap, [], True)))

    def test_one_that_is_over_is_asked_for_once_and_a_live_one_again(self):
        b = battle.Battles(self.path, self.ask)
        b.get('run-1')
        n = len(self.asked)
        b.get('run-1')
        self.assertEqual(len(self.asked), n)
        self.last, self.ended = time.time(), 0
        self.assertTrue(b.get('run-2')['live'])
        n = len(self.asked)
        self.assertNotIn('tally', b.get('run-2', 40.0))
        self.assertTrue(any('game_time > 40.0' in q for q in self.asked[n:]))

    def test_the_days_totals_leave_modded_flights_out(self):
        asked, old, none = [], [], []

        def ask(request, timeout):
            q = request.data.decode()
            asked.append(q)
            if old and ('openbc.modded' in q or 'openbc.unmodded' in q):
                raise urllib.error.HTTPError('http://store.invalid', 404, 'no', {}, None)
            some = 'unmodded' in q
            found = ((battle.RUNS, [{'run': r, 'server': 'ours', 'scene': 's', 'machine': 'm', 'build': 'b', 'started': 5} for r in ('a', 'b')]),
                     (battle.MODDED % "'a', 'b'", [{'run': 'b', 'mod': 'A Mod 1.0'}]), ('uniqIf(slot', [{'run': r, 'event': 'ship.state', 'n': 9, 'slots': 2} for r in ('a', 'b')]),
                     ('uniqExact(run, ship)', [{'n': 3 if some else 5}]), ('sum(ticks)', [{'ticks': 10 if some else 20, 'took': 0, 'worst': 0, 'late': 0}]),
                     ('SELECT event, server', [{'event': 'hit', 'server': 'ours', 'n': 7 if some else 8}][:0 if some and none else 1]))
            return io.BytesIO(json.dumps({'data': next((r for key, r in found if key in q), [])}).encode())
        got = battle.look(self.path, ask)
        self.assertEqual([(r['run'], r['modded']) for r in got['runs']], [('a', ''), ('b', 'A Mod 1.0')])
        self.assertEqual((got['lost_day'], got['ticks']['n'], got['day']), (3, 10, {'ours': {'hit': 7}}))
        self.assertTrue(any('openbc.event_minute' in q and 'GROUP BY minute' in q for q in asked))      # what comes in is counted whole
        none.append(1)                                                     # a day of nothing but modded flights
        self.assertEqual(battle.look(self.path, ask)['day'], {})
        old.append(1)                                                      # a store from before it could tell
        got = battle.look(self.path, ask)
        self.assertEqual([r['modded'] for r in got['runs']], ['', ''])
        self.assertEqual((got['lost_day'], got['ticks']['n'], got['day']), (5, 20, {'ours': {'hit': 8}}))

    def test_no_name_from_a_page_gets_into_a_question(self):
        b = battle.Battles(self.path, self.ask)
        for bad in ("x' OR 1=1", '', None, 'a b', 'a;b', "a'"):
            self.assertIsNone(b.get(bad))
        self.assertEqual(self.asked, [])
        self.assertEqual(battle.quoted(['good-1', "b'ad"]), "'good-1'")

    def test_a_flight_that_only_went_silent_is_asked_for_again(self):
        self.last, self.ended = time.time() - 300, 0
        b = battle.Battles(self.path, self.ask)
        self.assertEqual([b.get('run-1')[k] for k in ('live', 'over')], [False, False])
        b.kept = type(b.kept)((k, (at - 20, d)) for k, (at, d) in b.kept.items())
        n, self.ended = len(self.asked), 1
        self.assertTrue(b.get('run-1')['over'])
        self.assertGreater(len(self.asked), n)

    def test_a_seat_taken_by_somebody_else_is_another_player(self):
        self.akiras = (2, 7)
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertEqual([p['key'] for p in d['players']], [1, 2, 3])
        self.assertEqual({(p[0], p[1]) for p in d['tally']['pairs']}, {(1, 2), (1, 3)})

    def test_a_system_first_seen_hurt(self):
        rows = [[1, t, {'Bridge': v}, 'Galaxy'] for t, v in ((0, 40.0), (2, 80.0), (4, 40.0))]
        self.assertEqual(battle.changes(rows), {1: [[0.0, {'Bridge': 50.0}], [2.0, {'Bridge': 100.0}], [4.0, {'Bridge': 50.0}]]})

    def test_what_is_cut_short_is_said(self):
        self.assertEqual(battle.Battles(self.path, self.ask).get('run-1')['cut'], [])
        full = {k: (1 if k in ('marks', 'flying') else most, what) for k, (most, what) in battle.LIMITS.items()}
        old, battle.LIMITS = battle.LIMITS, full
        self.addCleanup(setattr, battle, 'LIMITS', old)
        self.assertEqual(battle.Battles(self.path, self.ask).get('run-1')['cut'], ['comings and goings'])
        for name in ('TRACK', 'HITS', 'SHOTS', 'FLYING', 'LANDED', 'MARKS', 'SYSTEMS'):
            key = {'TRACK': 'track'}.get(name, name.lower())
            self.assertIn(f'LIMIT {old[key][0]} ', getattr(battle, name))   # the limit asked for is the one looked at

    def test_who_flew_and_what_the_line_carried(self):
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertEqual([p['who'] for p in d['players']], ['Ann', 'Player 2'])
        self.assertEqual([p['who'] for p in battle.public(d)['players']], ['Player 1', 'Player 2'])
        self.bots = True
        self.assertEqual([p['who'] for p in battle.public(battle.Battles(self.path, self.ask).get('run-1'))['players']], ['Cap1', 'Player 1'])
        for shown in (d, web.scrub(battle.public(d))):
            self.assertEqual((shown['net'][0]['bytes_in'], shown['net'][0]['bytes_out']), (500.0, 900.0))
        self.assertNotIn('Ann', json.dumps(battle.public(d)))
        self.assertIn('3 of 10 phaser hits met nothing or another ship', json.dumps(d['findings']))

    def test_hits_too_small_to_count(self):
        self.hits = [[1.0, 1, 2, 'phasers', 0.25, 0.25, 0.0, 4, 0, 0, 0, 0]]
        d = battle.Battles(self.path, self.ask).get('run-1')
        self.assertNotIn('most damage', json.dumps(d['findings']))

    def test_names_of_players_need_a_sign_in(self):
        self.name = 'Someone'
        b = battle.Battles(self.path, self.ask)
        d = b.get('run-1')
        self.assertIn('Ann (Galaxy) did the most damage', d['findings'][0][0])
        self.assertIn('Player 1 (Galaxy) did the most damage', battle.public(d)['findings'][0][0])
        self.assertNotIn('Someone', json.dumps(battle.public(d)))
        report = {'run': 'run-1', 'findings': d['findings'], 'plain': battle.public(d)['findings']}
        snap = {'battles': {'runs': [], 'report': report}}
        self.assertNotIn('Ann', json.dumps(web.public(snap)))
        self.assertIn('Ann', json.dumps(snap))                          # the board's own copy is left alone


class Designs(unittest.TestCase):
    HERE = os.path.join(ROOT, 'tools', 'mission_control', 'static', 'designs')

    def test_everything_of_the_design_is_there_and_served(self):
        for name in ('dauntless.js', 'dauntless.css', 'antonio-latin.woff2', 'antonio-OFL.txt'):
            self.assertIn('/designs/' + name, web.FILES)
        self.assertEqual(web.FILES['/designs/antonio-latin.woff2'][1], 'font/woff2')
        for name, _ in web.FILES.values():
            self.assertTrue(os.path.isfile(os.path.join(web.STATIC, name)), name)
        with open(os.path.join(self.HERE, 'antonio-latin.woff2'), 'rb') as f:
            self.assertEqual(f.read(4), b'wOF2')

    def test_every_display_has_its_colours_and_its_key(self):
        script, style = (flights.read_text(os.path.join(self.HERE, 'dauntless' + end)) for end in ('.js', '.css'))
        eras = re.findall(r"\['(\w+)', '", script.split('const ERAS = ')[1].split('];')[0])
        self.assertEqual(eras, ['tng', 'contact', 'nemesis'])
        names = [set(re.findall(r'(--lc-\w+):', b)) for b in re.findall(r'html\[data-design="dauntless"\](?:\[data-era="\w+"\])? \{(.*?)\n\}', style, re.S)]
        self.assertEqual(len(names), 3)
        for more in names[1:]:                      # the first block is what the others are laid over
            self.assertLessEqual(more, names[0])
            self.assertLessEqual({'--lc-a', '--lc-t', '--lc-fg', '--lc-dim', '--lc-off'}, more)

    def test_the_captains_log_can_be_read_by_the_page(self):
        """Written by hand, so what the page relies on is checked here (static/log.js, readLog)."""
        text = flights.read_text(os.path.join(web.STATIC, 'captains-log.md'))
        text = re.sub(r'<!--.*?-->', '', text, flags=re.S)
        chapters = re.split(r'(?m)^# ', text)[1:]
        names, prs = [], []
        for chapter in chapters:
            self.assertRegex(chapter.split('\n')[0], r'^[a-z]+ \| [^|]+ \| [^|]+$')
            names.append(chapter.split(' | ')[0])
            entries = re.split(r'(?m)^## ', chapter)[1:]
            self.assertTrue(entries)
            for e in entries:
                head, *lines = [x for x in e.split('\n') if x]
                m = re.fullmatch(r'(?:pr (\d+(?: \d+)*) \| (?:merged|open|closed)|milestone ([a-z][a-z-]+)) \| (\d{4}-\d\d-\d\dT\d\d:\d\dZ) \| \S.*', head)
                self.assertTrue(m, head)
                time.strptime(m[3], '%Y-%m-%dT%H:%MZ')
                prs += (m[1] or '').split()
                names += [m[2]] if m[2] else []
                self.assertEqual([x[:2] for x in lines].count('= '), 1, head)
                self.assertTrue(lines[0].startswith('= ') and len(lines) > 1, head)
                self.assertFalse([x for x in lines if x[0] in '#*|<'], head)
                for x in lines:
                    if x.startswith('! '):
                        files, says = x[2:].split(' | ')
                        self.assertTrue(says)
                        for name in files.split(' '):
                            self.assertEqual(web.FILES['/log/' + name], ('log/' + name, 'image/svg+xml'))
        self.assertEqual(len(set(names)), len(names))
        self.assertEqual(len(set(prs)), len(prs))
        self.assertGreater(len(prs), 90)

    def test_every_page_has_a_key(self):
        views = re.findall(r"\['(\w+)', '", flights.read_text(os.path.join(web.STATIC, 'app.js')).split('const VIEWS = ')[1].split(';')[0])
        decks = flights.read_text(os.path.join(self.HERE, 'dauntless.js')).split('const DECKS = ')[1].split('\nconst ')[0]
        self.assertEqual(sorted(views), sorted(re.findall(r"\['([a-z]+)', '", decks)))
        self.assertLessEqual(set(views), web.OWN)

    def test_the_plain_page_needs_no_design(self):
        """It has to work without this folder: the one name of the design is asked for only where it is there."""
        script = flights.read_text(os.path.join(self.HERE, 'dauntless.js'))
        self.assertRegex(script, r'(?m)^const Dauntless = \(\(\) => \{$')
        self.assertRegex(script, r'(?m)^\}\)\(\);$')
        for name in ('app.js', 'battle.js', 'dolls.js', 'seen.js', 'log.js'):
            for line in flights.read_text(os.path.join(web.STATIC, name)).split('\n'):
                if 'Dauntless' in line:
                    self.assertIn("typeof Dauntless !== 'undefined'", line, name)

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_a_script_that_would_not_end_is_named(self):
        self.assertEqual(in_node("console.log('a');", "console.log('é');"), 'a\né\n')
        for script, says in (('setInterval(() => {}, 1000);', 'left behind: Timeout'), ("throw new Error('no such line');", 'no such line')):
            with self.assertRaisesRegex(AssertionError, says):
                in_node(script)
        with unittest.mock.patch(f'{__name__}.NODE_LIMIT', 1), self.assertRaises(subprocess.TimeoutExpired):
            in_node('for (;;) {}')

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_a_name_with_markup_in_it_is_shown_as_text(self):
        """A scene's name is whatever somebody started the server with; the front page and the list of battles show it."""
        def line(name, start):
            return next(x for x in flights.read_text(os.path.join(web.STATIC, name)).split('\n') if x.startswith(start))
        script = '\n'.join([line('app.js', 'const esc = '), line('app.js', 'const det = '), line('designs/dauntless.js', 'const kind = '),
                            'const evil = \'"><b>x</b>\';', "console.log(kind({scene: evil}) + det(evil, 'sess ' + evil, '', ''));"])
        said = in_node(script)
        self.assertIn('&lt;b&gt;x', said)
        self.assertNotIn('<b>', said)

    def test_no_two_files_of_a_page_have_the_same_name_for_something(self):
        """They share one scope, the evidence tool's page at home too: a second const of one name, and that file does not run at all."""
        told = {}
        for folder in (web.STATIC, os.path.join(web.STATIC, 'designs'), os.path.join(web.STATIC, '..', '..', 'evidence', 'static')):
            for name in sorted(x for x in os.listdir(folder) if x.endswith('.js')):
                text = flights.read_text(os.path.join(folder, name))
                if not re.search(r'^(\w[\w. ]* = )?\(\(\) => \{', text, re.M):               # one with a scope of its own
                    for kind, word in re.findall(r'^(const|let|class|(?:async )?function) (\w+)', text, re.M):
                        told.setdefault(word, []).append((name, kind))
        self.assertGreater(len(told), 100)
        self.assertEqual({k: v for k, v in told.items() if len(v) > 1}, {})

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_the_closed_checks_are_two_numbers_and_the_build_can_be_chosen(self):
        def part(name, start, end='\n}\n'):
            text = flights.read_text(os.path.join(web.STATIC, name))
            return text[text.index(start):].split(end)[0] + end
        said = in_node('const me = {}, esc = String, pct = () => "", det = (k, c, s, b) => `[${k}] ${b}`, age = () => "", panel = (a, b, c, body) => body, toCheck = c => c, out = (a, b) => b, repoUrl = () => "", CLOSED = ["Proven"];',
                       part('app.js', 'const HOLD_WORDS = [', "function standingPanel("), part('app.js', 'function standingPanel(').replace('function standingPanel(', '', 1), part('dolls.js', 'function holdWords('), """
            const build = (commit, n) => ({commit, pr: null, title: '', frozen: false, main: false, holding: 0, holds: 0, ground: 0, old: 0, differs: 0, unknown: 0, unsaid: 0, which: {}, ...n});
            const S = {sources: {standing: {}}, standing: {closed: 5, checks: 9, partly: 0, different: 0, open: 4, approved: 0, commit: 'a', frozen: 'f', days: [{net: 0}],
              on: {commit: 'f', backed: 3, waiting: 2, unsaid: 0, itself: 0, old: [], alone: [], screen: [], proof: []}}};
            const plain = t => t.replace(/<[^>]+>/g, '').replace(/\\s+/g, ' ').trim(), first = () => console.log(plain(standingPanel().split('</p>')[0]));
            const two = () => console.log([...standingPanel().matchAll(/<b class="num">(.*?)<.b><span>(.*?)<.span>/g)].map(m => plain(m[1]) + ' ' + m[2]).join(', '));
            first(); two();
            S.standing.builds = [build('f', {frozen: true, holding: 3, holds: 2, ground: 1, old: 2, which: {old: ['X-1', 'X-2']}}),
              build('a', {main: true, pr: 9, title: 'Nine', holding: 1, holds: 1, old: 1, differs: 1, unknown: 1, unsaid: 1, which: {old: ['X-1'], differs: ['D-1']}}), build('b', {pr: 8, holding: 5, holds: 5})];
            first(); two();
            console.log([...standingPanel().matchAll(/aria-pressed="(\\w+)"[^>]*>(.*?)</g)].map(m => m[2] + ' ' + m[1]).join(', '));
            buildShown = 'a'; first(); two();
            buildShown = 'b'; first(); console.log(/not what this board showed back then/.test(standingPanel()));
            buildShown = 'gone'; two();
            console.log(/broken/.test(standingPanel()), /doesn’t mean it’s broken/.test(standingPanel()));
            console.log(plain(standingPanel()).match(/Today: [^.]*/)[0]);
            S.standing.days = [{new: 2, reopened: 1, again: 0, renewed: 20, net: 1}]; console.log(plain(standingPanel()).match(/Today: [^.]*/)[0]);
            S.standing.wrong = 'names no commit'; console.log(/names the frozen build names no commit/.test(standingPanel()));
            const t = {held: {date: 'd', commit: 'c'}}, cells = [['A', 'M1', 'Proven', '', '', '', '', 0, 'Final']];
            console.log(/panel above/.test(holdWords(t, cells, true)), /1 of the 1 closed/.test(holdWords(t, cells)));
            S.standing.failed = 'RuntimeError: MemoryError'; S.standing.on.made = 1e9; S.standing.newest = {commit: 'm'}; buildShown = 'b';
            console.log(plain(standingPanel()).match(/The last try.*?with main at m, /)[0], /5 of them still hold for main after change #8/.test(standingPanel()), standingPanel().match(/MemoryError/g).length);
            S.standing.failed = null; S.standing.paused = true; console.log(/is paused, because it took too much memory[.] Which checks still hold is as of .*, with main at m[.]/.test(plain(standingPanel())));
            me.public = true; console.log(standingPanel() === '');""").splitlines()
        self.assertEqual(said, ['5 of 9 checks have been shown once. How many still hold is being worked out; that takes some minutes.', '5 shown once, on some build, not known still hold for this build',
                                '5 of 9 checks have been shown once. 3 of them still hold for the frozen build. 2 need another look, because code they judge is different there. That doesn’t mean they’re broken.',
                                '5 shown once, on some build, 3 still hold for this build', 'Frozen build true, Newest false, #8 false',
                                '5 of 9 checks have been shown once. 1 of them still holds for main’s newest version. 1 needs another look, because code it judges is different there. That doesn’t mean it’s broken. 1 no longer matches the original. For 1, the record names no build. 1 is not worked out yet.',
                                '5 shown once, on some build, 1 still hold for this build', '5 of 9 checks have been shown once. 5 of them still hold for main after change #8.', 'true',
                                '5 shown once, on some build, 3 still hold for this build', 'true true', 'Today: not known newly closed, not known renewed, not known reopened',
                                'Today: 2 newly closed, 20 renewed, 1 reopened', 'true', 'true true',
                                'The last try to work this out again failed (RuntimeError: MemoryError). The numbers here, for whichever build, rest on the last try that worked: with main at m,  true 1', 'true', 'true'])

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_this_pc_has_one_row_of_what_flies_here(self):
        text = flights.read_text(os.path.join(web.STATIC, 'app.js'))
        script = [next(x for x in text.split('\n') if x.startswith(start)) for start in ('const esc = ', 'const jobs = ', 'const staleFarm = ', 'const staleLine = ', 'const isOff = ', 'const heldWord = ', 'const silentFarm = ', 'const kindLines = ',
                                                                                            'const det = ', 'const plural = ', 'const modTag = ', 'const ON_WAY = ', 'const homeOf = ')]
        script += [text[text.index('const homeLines = '):].split('\n};\n')[0] + '\n};']
        script += [text[text.index(start):].split('\n}\n')[0] + '\n}' for start in ('function dur(', 'function cells(', 'function seatsOf(', 'function seatsMore(', 'function seatCells(', 'function drawnHint(', 'function stuckLines(', 'function capPanel(')]
        script.append("""
            const now = () => 1000, spark = () => '', btn = () => '', panel = (a, b, c, body) => body;
            const job = (state, kind, more) => ({name: 'x', state, kind, machine: 'this-pc', ...more});
            const pc = {name: 'this-pc', heard: 999, slots: 10, flying: 2, next: 0, campaign: {}}, far = {...pc, name: 'alpha'};
            const show = (machines, jobs) => { S = {farm: machines && {written: 999, machines}, flights: {queues: [{jobs}], slots: {drawn: {limit: 7, taken: 0}, undrawn: {limit: 12, taken: 0}}, per_hour: [[0, 0]], hour_kinds: {}, on_record: 0}};
              console.log([...capPanel().matchAll(/title="([^"]+)">[^<]*<.span>.*?<span class="num dim">([^<]+)<.span><.span>(?:<span class="why dim">([^<]*))?/g)].map(m => m.slice(1).join(' ')).join('; ')); };
            let S;
            show([pc], [job('run', 'headless'), job('run', 'headless')]);
            show([pc], [job('run', 'drawn'), job('wait', 'headless', {note: 'next there'}), job('wait', 'headless')]);
            show([far], [job('run', 'drawn')]);
            show([far], []);
            show(null, []);
            const gone = {machine: 'alpha', scene: 'ram', elapsed: 60};
            show([{...far, home: 1}], [job('run', 'headless', gone), job('late', 'headless', gone), job('home', 'headless', {...gone, stage: 'sending', part: .256, here: 30, stuck: false})]);
            const words = () => console.log(capPanel().replace(/<[^>]+>/g, '|').replace(/\\s+/g, ' ').replace(/[| ]*[|][| ]*/g, '|'));
            words();
            const held = {since: 1, why: 'x'};
            S.farm.machines = [{...far, name: 'beta', flying: 0, heard: 1, by_hand: held}, {...far, name: 'gamma', flying: 1, by_hand: held}, {...far, name: 'delta', by_hand: {...held, only: 'one'}}]; words();
            S.farm.machines = [{...far, slots: 0, flying: 1, drawn: {on: 1, of: 4}, paused: 'x'}, {...far, name: 'beta', flying: 3, drawn: {on: 1, of: null}}, {...far, name: 'gamma', drawn: {on: 0, of: null}}];
            S.flights.queues = [{jobs: [job('wait', 'drawn'), job('wait', 'headless')]}]; words();
            S.flights.queues = [{jobs: []}]; words();""")
        said = in_node(*script)
        *said, words, away, seats, none = said.strip().split('\n')
        self.assertEqual([x.strip() for x in said],
                         ['here 2/10', 'here 1/10 1 of them drawn, 1 next', 'here 1/19 1 of them drawn; alpha 2/10', 'alpha 2/10', 'here 0/19',
                          'alpha 1/10 1 ended, recording on its way, 1 should be over'])       # neither holds a seat as flying
        self.assertIn('|1|flying|2|ended or overdue, recording not here|', words)
        self.assertIn('its recording is being sent, 25 % there', words)
        self.assertIn('|Off on purpose: beta.|', away)
        self.assertIn('|‖ takes nothing new, finishes what flies|', away)
        self.assertIn('|‖ lent for one piece of work|', away)
        self.assertNotIn('not heard from', away)
        self.assertIn('|alpha|1/4 drawn|', seats)               # no 0/0 for the seats it does not have
        self.assertIn('|beta|2/10|1/? drawn|', seats)
        self.assertIn('|gamma|2/10|', seats)
        self.assertIn('|3 drawn seats stand free (alpha, paused) while 1 drawn flight waits.|', seats)
        self.assertNotIn('stand free', none)

    @unittest.skipUnless(shutil.which('node'), 'runs the page\'s own lines in Node')
    def test_fights_that_cannot_start_are_told_by_cause(self):
        text = flights.read_text(os.path.join(web.STATIC, 'app.js'))
        script = [next(x for x in text.split('\n') if x.startswith(start)) for start in ('const esc = ', 'const det = ')]
        script += [text[text.index('const STUCK = '):].split('\n}\n')[0] + '\n}', r"""
            const show = (...list) => console.log(stuckLines(list.map(([owner, why, jobs]) => ({owner, why, jobs}))).replace(/<[^>]+>/g, '|').replace(/[|]+/g, '|'));
            const gone = 'only this-pc could take it: not heard from, or paused';
            show(['a', gone, 8], ['b', gone, 3], ['a', 'waits: ram is not proven undrawn', 9], ['b', 'no machine takes it: x', 2], ['b', 'for y, which has not joined', 1]);
            show(['a', '<i>held</i>', 1]);
            show();
            show(['a', 'refused: its <pilot>', 4], ['b', gone, 1]);"""]
        said = in_node(*script).split('\n')
        self.assertIn("|23 waiting fights can't start right now|9| waiting for proof", said[0])
        self.assertIn('|11| waiting for a machine that is paused or silent|3| no machine takes them as things are|', said[0])
        self.assertIn('not heard from, or paused: 8 of a, 3 of b|', said[0])
        self.assertIn("|1 waiting fight can't start right now|1| held back|&lt;i&gt;held", said[1])
        self.assertEqual(said[2], '')
        self.assertIn('4 fights were refused and will not fly|its &lt;pilot&gt;: 4 of a|', said[3])
        self.assertIn("|1 waiting fight can't start right now|", said[3])

    def test_no_added_view_can_take_a_place_of_the_page(self):
        text = flights.read_text(web.__file__)
        self.assertLessEqual(set(re.findall(r"'/api/(\w+)", text)), web.OWN)

    def test_nothing_is_fetched_from_outside(self):
        for name in os.listdir(self.HERE):
            if not name.endswith(('.js', '.css')):
                continue
            text = flights.read_text(os.path.join(self.HERE, name))
            self.assertNotRegex(text, r'(?:@import|url\(|src=|href=|fetch\()\s*["\'`]?(?:https?:)?//', name)

    def test_scripts_only_from_here(self):
        rule = dict(web.HEADERS)['Content-Security-Policy']
        self.assertIn("script-src 'self';", rule)
        self.assertNotIn("'unsafe-eval'", rule)


class Dolls(unittest.TestCase):
    """Goal, milestone, area, check, run, step: each with its words and its evidence."""

    def setUp(self):
        self.trees = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.trees)
        base = os.path.join(self.trees, 'OBC-wt-lab', 'build-win', 'fights-x')
        ship = {'hull': '*', 'shields': '100,90', 'at': [1, 2.04, 3], 'dead': '0', 'gear': 'alert=2'}
        for name, hull in (('a1-kill-stock-client', '*'), ('a1-kill-ours-client', '95')):
            os.makedirs(os.path.join(base, name))
            with open(os.path.join(base, name, 'steps.json'), 'w', encoding='utf-8') as f:
                json.dump([{'what': 'fire', 'answer': 'done', 'began': 1.0, 'ended': 3.5,
                            'alpha': {'ships': {'Beta': dict(ship, hull=hull)}, 'scores': '2:1', 'state': 'flying'}}], f)
        with open(os.path.join(self.trees, 'secret.txt'), 'w', encoding='utf-8') as f:
            f.write(SECRET)
        self.of = evidence.Evidence(type('C', (), {'trees': self.trees, 'repo': '.'}))
        row = {'id': 'END-1', 'milestone': 'M5', 'group': 'Death, scoring and next round', 'action': 'Kill', 'grade': 'Same points',
               'status': 'In progress', 'finding': 'fixed', 'build': 'abc', 'evidence': 'Known. To do: more', 'note': 'a remark'}
        one = {'case_id': 'END-1', 'run_id': 'a1', 'key': 'a1', 'variant': 'v', 'date': 'd', 'status': 'Matched', 'openbc_build': 'abc',
               'actual': 'same', 'first_difference': '', 'scene': 'kill 2 aa', 'evidence': 'lab: fights-x/a1-kill-stock-client and -ours-client'}
        self.of.data = {'commit': 'abcdef012', 'rows': {'END-1': row}, 'runs': {'END-1': [one]}, 'closures': {}, 'main': {},
                        'rules': {'END-1': [{'rule': 'r', 'source': '', 'decides': 'same', 'there': 'yes', 'ours': '', 'proof': '',
                                             'flown': '', 'note': 'n'}]}, 'reference': '', 'changes': {}, 'held': {}, 'pages': set(), 'now': {},
                        'words': evidence.words_of('| Status | Meaning |\n|---|---|\n| In progress | Part of it, [see](x.md) |\n| M5 | T | Every mode |'),
                        'scenes': {'kill': [{'version': 2, 'about': 'One kill'}]}}

    def test_every_level_has_its_words(self):
        top = self.of.outline()
        self.assertEqual(top['done_when'], {'M5': 'Every mode'})
        self.assertEqual(top['say'], {})
        self.assertEqual(top['meaning'], {'In progress': 'Part of it, see'})
        self.assertTrue(top['areas']['Death, scoring and next round'])
        self.assertIn('Not yet tested against the original', top['cells'][0][6])
        self.assertEqual(self.of.run('END-1', 'a1', True)['scene_about'], 'One kill')

    def test_why_for_each_state(self):
        row = lambda **k: dict({'status': 'Open', 'finding': '', 'evidence': '', 'build': ''}, **k)
        self.assertIn('Not started', evidence.why(row(), [], None))
        self.assertIn('messages of both servers', evidence.why(row(status='Proven'), [], {'way': 'packets'}))
        read = {'status': 'Inconclusive', 'evidence': 'lab: x; read from the logs, not by the grader'}
        self.assertIn('was graded', evidence.why(row(status='In progress'), [read], None))
        for status in ('Matched', 'Excluded', 'Deviation', 'Inconclusive', 'Different', 'In progress'):
            self.assertTrue(evidence.why(row(status=status), [{'status': 'Matched'}], None), status)

    def test_a_closed_check_says_whether_it_still_holds(self):
        rows = [dict({k: '' for k in ('summary', 'action', 'grade', 'finding')}, id=i, status=s, group='g', milestone='M1')
                for i, s in (('A-1', 'Matched'), ('A-2', 'Matched'), ('A-3', 'Excluded'), ('A-4', 'Proven'), ('A-5', 'Open'))]
        standing = [{'check': i, 'state': s, 'commit': 'c' * 12, 'date': '2026-01-02', 'changes': w}
                    for i, s, w in (('A-1', 'holds', ''), ('A-2', 'old', 'abcdef12 A change'), ('A-4', 'differs', ''))]
        now = evidence.holding(rows, [], [], [], standing)
        self.assertEqual(now, {'A-1': 'Prefinal', 'A-2': 'To renew', 'A-3': 'Prefinal', 'A-4': 'Different', 'A-5': 'Open'})
        self.assertEqual(evidence.holding(rows, [], [], [], []), {})        # records from before it was asked
        self.assertEqual((self.of.outline()['held'], self.of.outline()['cells'][0][8], self.of.check('END-1')['held']), (None, '', None))
        self.of.data.update(held={'END-1': dict(standing[1], check='END-1')}, now={'END-1': 'To renew'}, pages={'docs/validation/pages/checks/END-1.md'})
        self.assertEqual(self.of.outline()['held'], {'commit': 'ccccccc', 'date': '2026-01-02'})
        got = self.of.check('END-1')
        self.assertEqual((got['now'], got['held']['state'], got['page']), ('To renew', 'old', 'docs/validation/pages/checks/END-1.md'))

    def test_down_to_the_step(self):
        got = self.of.run('END-1', 'a1', True)
        self.assertEqual([o['server'] for o in got['of']], ['stock', 'ours'])
        self.assertEqual(got['steps'], [{'what': 'fire', 'answers': ['done', 'done']}])
        step = self.of.step('END-1', 'a1', 0)
        self.assertIn(['Beta: hull', '100', '95'], step['screens'][0]['rows'])
        self.assertIsNone(self.of.step('END-1', 'a1', 1))

    def test_a_star_names_several_and_nothing_outside_is_read(self):
        self.assertEqual(len(self.of.folders('lab: fights-x, a1-kill-*')), 2)
        self.assertEqual(self.of.folders('fights-x/../../../..'), [])
        os.makedirs(os.path.join(self.trees, 'OBC-wt-modded', 'build-win', 'fights-x', 'a1-kill-ours-client'))      # a modded run of the same name
        beside = os.path.join(self.trees, 'OBC-wt-lab', 'build-win', 'fights-x', 'a1-kill-0-ours-client')           # and one among the stock ones
        os.makedirs(beside)
        with open(os.path.join(beside, 'run.json'), 'w', encoding='utf-8') as f:
            json.dump({'mod': 'bcr'}, f)
        self.assertEqual(len(self.of.folders('lab: fights-x, a1-kill-*')), 2)
        self.assertIsNone(self.of.file('END-1', 'a1', 0, '../../../../secret.txt'))
        self.assertIsNone(self.of.file('END-1', 'a1', 9, 'steps.json'))
        self.assertIn('fire', self.of.file('END-1', 'a1', 0, 'steps.json')['text'])

    def test_links_to_github_stay_whole_and_nothing_else_does(self):
        link = 'https://github.com/a/b/pull/7'
        self.assertEqual(web.scrub({'url': link, 'l': [f'see {link}.']}), {'url': link, 'l': [f'see {link}.']})
        for hidden in ('https://store.invalid/x', 'http://github.com/x', 'https://github.com.invalid/x', 'C:/Users/x', 'xC:/Users/x', 's://github.com/x', '/home/x/y'):
            self.assertIn('(a path)', web.scrub(hidden), hidden)
        self.assertEqual(web.scrub(link + '?C:/Users/x'), link + '?(a path)')

    def test_what_a_stranger_gets(self):
        got = web.scrub(self.of.run('END-1', 'a1', False))
        self.assertNotIn('steps', got)
        self.assertNotIn('folders', got)
        self.assertEqual(web.scrub(self.of.check('END-1'))['rules'][0]['remark'], 'n')
        self.assertIsNone(self.of.check('nobody'))

    def test_what_the_recording_could_not_see_is_empty(self):
        got = evidence.seen_by({'ships': {'a': {'hull': None, 'shields': None, 'gear': None, 'dead': None, 'at': None}}, 'scores': None, 'state': None})
        self.assertEqual(set(got.values()), {''})

    def test_the_plain_sentence_where_there_is_one(self):
        self.assertEqual(self.of.check('END-1')['summary'], '')         # records from before the column
        self.of.data['rows']['END-1']['summary'] = 'Kills score alike.'
        got = self.of.check('END-1')
        self.assertEqual((got['summary'], got['known']), ('Kills score alike.', 'Known. To do: more'))


class Public(unittest.TestCase):
    """The page for everybody: nothing to sign in to, nothing to do, nothing anybody wrote."""

    SNAP = {'now': 5, 'starting': [], 'sources': {'farm': {'label': 'f', 'at': 1, 'error': 'C:\\Users\\x broke'}},
            'sessions': [{'id': 'long-id', 'name': 'OpenBC a', 'short': 'a', 'stream': 'a', 'alive': True, 'said': 'SECRET', 'now': 'SECRET', 'file': {'waits': ['SECRET']}}],
            'findings': [{'text': 'SECRET'}], 'decisions': {'open': [{'id': 'D-1', 'since': 'x', 'question': 'SECRET'}], 'off': [], 'answered': [], 'at': 1},
            'farm': {'machines': [{'name': 'big', 'system': 'SECRET 10', 'waits': 'asked 192.168.7.9, mail a.b@c.org'}]},
            'flights': {'loose': [{'pid': 77, 'name': 'game.exe'}]},
            'alarms': [{'kind': 'you', 'key': 'ask:a', 'title': 'a asks', 'detail': 'SECRET', 'since': 0, 'view': 'now'}]}

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.of = public.Everybody(self.dir.name, hosts=['open.example'])
        self.server = public.Server(('127.0.0.1', 0), self.of)
        serve(self, self.server)

    def ask(self, path, method='GET', host='open.example', who='1'):
        c = http.client.HTTPConnection('127.0.0.1', self.server.server_address[1], timeout=60)
        self.addCleanup(c.close)
        c.request(method, path, headers={'Host': host, 'X-Client-Ip': who})
        r = c.getresponse()
        return r.status, r.read()

    def send(self, *frames):
        public.receive(self.dir.name, io.BytesIO(b''.join(json.dumps(f).encode() + b'\n' for f in frames)))

    def test_what_leaves_holds_nothing_anybody_wrote(self):
        got = public.outside(self.SNAP, [{'kind': 'session', 'text': 'SECRET'}, {'kind': 'code', 'text': 'merged'}])
        text = json.dumps(got)
        for word in ('SECRET', 'long-id', '192.168', 'a.b@c', 'Users', '77', 'sign in'):
            self.assertNotIn(word, text)
        self.assertEqual((got['farm']['machines'][0]['name'], got['sessions'][0]['name']), ('big', 'OpenBC a'))
        self.assertEqual(([e['text'] for e in got['events']], got['alarms']), (['merged'], []))

    def test_what_the_checks_are_worth_is_told_at_home_alone(self):
        snap = dict(self.SNAP, standing={'closed': 7})
        self.assertNotIn('standing', public.outside(snap, []))
        self.assertNotIn('standing', public.outside(dict(snap, sources={'standing': {'at': 1}}), [])['sources'])
        app = types.SimpleNamespace(lock=threading.Lock(), kept={}, board=types.SimpleNamespace(snapshot=lambda: snap))
        self.assertEqual(json.loads(web.App.state(app, False))['standing'], {'closed': 7})
        snap['standing'], app.kept = {'failed': "PermissionError: [Errno 13] Permission denied: 'C:\\\\Users\\\\ann\\\\x.json'"}, {}
        self.assertEqual(json.loads(web.App.state(app, False))['standing'], {'failed': "PermissionError: [Errno 13] Permission denied: '(a path)'"})

    def test_what_is_not_announced_yet_stays_at_home(self):
        """Work that no one may hear of yet, by words of the private configuration: here and in what the page reads itself."""
        runs = [{'run': 'r1', 'scene': 'harbour2 1', 'senders': [{'build': 'a'}]}, {'run': 'r2', 'scene': 'duel', 'senders': [{'build': 'b Harbour'}]},
                {'run': 'r3', 'scene': 'duel', 'senders': [{'build': 'b'}, {'build': 'harbour'}]}, {'run': 'r4', 'scene': 'duel', 'senders': []}]
        got = public.without({'runs': runs, 'last': 'harbour', 'harbour': 1, 'tally': {'whole': 4}}, ['harbou?r', 'pier [0-9]'])
        self.assertEqual(got, {'runs': [{'run': 'r3', 'scene': 'duel', 'senders': [{'build': 'b'}]}, {'run': 'r4', 'scene': 'duel', 'senders': []}],
                               'last': 'not shown here', 'tally': {'whole': 4}})
        self.assertEqual(public.without({'a': 'harbour'}, []), {'a': 'harbour'})
        self.assertNotIn('harbour', json.dumps(got))

        board = types.SimpleNamespace(snapshot=lambda: dict(self.SNAP, flights={'recent': [{'name': 'x1-harbour'}, {'name': 'x2-duel'}]}),
                                      history=types.SimpleNamespace(events=lambda n, kinds=None: [{'kind': 'code', 'text': 'Harbour merged'}]),
                                      evidence=types.SimpleNamespace(data=None))
        sender, state = public.Sender(board, {'command': [], 'hold': ['harbour']}), {}
        frames = list(sender.frames(state))
        self.assertEqual([f['kind'] for f in frames], ['hold', 'state'])        # the words come first
        self.assertEqual((frames[1]['body']['flights']['recent'], frames[1]['body']['events']), ([{'name': 'x2-duel'}], []))
        self.assertEqual([f['kind'] for f in sender.frames(state)], ['state'])
        self.send(*frames)
        self.of.own['battles'] = (1, {'at': 1, 'runs': [{'run': 'r1/try1', 'scene': 'harbour2 1'}, {'run': 'r2/try1', 'scene': 'duel'}]}, None)
        self.assertEqual([r['run'] for r in self.of.state()['battles']['runs']], ['r2/try1'])
        self.assertEqual([self.of.listed(r) for r in ('r1/try1', 'r2/try1', 'r3/try1')], [False, True, False])

    def test_the_tables_too_keep_what_is_not_announced_and_every_place_of_a_row(self):
        rows = {'cells': [['A-1', 'M1', 'Open', 'dock at the harbour', 3], ['A-2', 'M1', 'Open', 'duel', 0]], 'say': {'A-1': 'harbour'}}
        check = {'id': 'A-1', 'build': 'b harbour', 'runs': [{'variant': 'harbour'}, {'variant': 'duel'}]}
        want = {'cells': [['A-1', 'M1', 'Open', 'not shown here', 3], ['A-2', 'M1', 'Open', 'duel', 0]], 'say': {'A-1': 'not shown here'}}
        board = types.SimpleNamespace(snapshot=lambda: self.SNAP, history=types.SimpleNamespace(events=lambda n, kinds=None: []),
                                      evidence=types.SimpleNamespace(data={'rows': {'A-1': {}}}, outline=lambda: rows, check=lambda k: check))
        frames = list(public.Sender(board, {'command': [], 'hold': ['harbour']}).frames({}))
        self.assertEqual(frames[2]['body']['outline'], want)
        self.assertNotIn('harbour', json.dumps(frames[1:]))
        self.send(frames[0], {'kind': 'evidence', 'body': {'outline': rows, 'checks': {'A-1': check}}})      # a file from before the words
        self.assertEqual(json.loads(self.ask('/api/evidence')[1]), want)
        self.assertEqual(json.loads(self.ask('/api/evidence?check=A-1')[1]), {'id': 'A-1', 'build': 'not shown here', 'runs': [{'variant': 'duel'}]})

    def test_until_the_board_has_said_what_is_held_nothing_unseen_is_shown(self):
        self.of.own['battles'] = (1, {'at': 1, 'runs': [{'run': 'r2/try1', 'scene': 'duel'}]}, None)
        self.send({'kind': 'evidence', 'body': {'outline': {'goal': 'g'}}})
        self.assertEqual(('battles' in self.of.state(), self.of.listed('r2/try1'), self.ask('/api/evidence')[0]), (False, False, 404))
        self.send({'kind': 'hold', 'body': {'words': []}})                       # nothing is held: that is an answer
        self.assertEqual(('battles' in self.of.state(), self.of.listed('r2/try1'), self.ask('/api/evidence')[0]), (True, True, 200))

    def test_only_the_labs_own_flights_are_for_everybody(self):
        yes = ('j6b33a2bc3fcf-0/try1', 'c-alpha-11/try12', 'us-065100-map2-ours-client', 'rf-05507-starbasefull-stock-client-again1', 'sa1-stopat1-ours-client-slow1-again2', 'pd0-warpmp1-ours-bot')
        no = ('', None, 'evening', 'server-7', 'ours', '/try1', 'a/try1/b', 'a/try1\n', 'a b/try1', 'x/try', 'my-ours-client-of-mine', 'ä/try1')
        self.assertEqual([telemetry.lab(r) for r in yes + no], [True] * len(yes) + [False] * len(no))
        # One that is on the list all the same, by whatever way, is not opened.
        self.send({'kind': 'hold', 'body': {'words': []}})
        self.of.own['battles'] = (1, {'at': 1, 'runs': [{'run': 'evening', 'scene': 'x'}]}, None)
        self.assertFalse(self.of.listed('evening'))

    def test_every_question_for_everybody_is_about_the_labs_flights_alone(self):
        # What tells of flights, their numbers or their rows, and is asked without naming the flights it is about.
        for q in (battle.RUNS, battle.DAY, battle.TICKS, battle.LOST_DAY, battle.PULSE, telemetry.LOST, telemetry.FILED, telemetry.KEPT):
            self.assertEqual(telemetry.narrowed(q).count(telemetry.LAB_ONLY), 1)
            self.assertNotRegex(q, r'!= +[A-Z]')        # quotation marks lost between two pieces of text
        for q in (telemetry.TALLY, telemetry.WATCH, telemetry.LACKING, telemetry.SENDERS):
            self.assertEqual(telemetry.for_lab(q).count(telemetry.LAB_ONLY), 1)
        with self.assertRaises(ValueError):
            telemetry.narrowed('SELECT 1')
        path = os.path.join(self.dir.name, 'store.json')
        with open(path, 'w') as f:
            json.dump({'url': 'http://127.0.0.1:1', 'user': 'u', 'password': 'p'}, f)
        small = {'n': 0, 'ticks': 0, 'took': 0, 'worst': 0, 'late': 0, 'kept': 0, 'damaged': 0, 'checked': 0}

        def questions(read):
            said = []

            def ask(request, timeout):
                q = request.data.decode()
                said.append(q)
                one = any(w in q for w in ('uniqExact(run, ship)', 'sum(took_us) AS took', 'openbc.growth', 'openbc.kept_check'))
                return contextlib.nullcontext(io.StringIO(json.dumps({'data': [small] if one else []})))
            read(ask)
            return said
        for read in (lambda ask, **k: battle.look(path, ask, **k), lambda ask, **k: telemetry.health(path, ask, **k)):
            for q in questions(lambda ask: read(ask, everybody=True)):
                named = re.search(r"run IN \((''|'[^)]*)\)", q)        # about flights chosen before
                self.assertTrue(telemetry.LAB_ONLY in q or named or 'openbc.growth' in q, q)
            self.assertFalse([q for q in questions(read) if telemetry.LAB_ONLY in q])          # at home all are told

    def test_what_is_sent_tells_nothing_of_the_store_and_alarms_name_the_labs_flights_alone(self):
        silent = lambda run: {'run': run, 'state': 'silent', 'last': 4.0, 'ahead': 0, 'buffer': 0}
        snap = dict(self.SNAP, battles={'runs': [{'run': 'evening'}]}, telemetry={'full': False}, sending={'watch': [silent('evening'), silent('a/try1')], 'lost': [
            {'run': 'evening', 'heard': 4, 'share': 1}], 'kept': 9, 'damaged': 2, 'checked': 0}, sources={k: {'at': 1, 'error': None} for k in ('battles', 'sending', 'farm')})
        snap['alarms'] = [*self.SNAP['alarms'], *alarms.of_sending(snap, 5)]
        self.assertIn('evening', json.dumps(snap['alarms']))
        got = public.outside(snap, [])
        self.assertNotIn('evening', json.dumps(got))
        self.assertIn('sending:kept', [a['key'] for a in snap['alarms']])          # counted over all flights: told at home only
        self.assertEqual(([(a['key'], a['title'][:10], a['detail']) for a in got['alarms']], list(got['sources'])), ([('sending:silent', '1 programs', 'a/try1')], ['farm']))

    def test_a_word_held_later_is_gone_from_what_was_sent_before(self):
        self.send({'kind': 'hold', 'body': {'words': []}},
                  {'kind': 'state', 'body': {'now': 5, 'alarms': [], 'note': 'harbour', 'events': [{'text': 'harbour'}, {'text': 'x'}]}},
                  {'kind': 'hold', 'body': {'words': ['harbour']}})
        self.of.made.clear()
        self.assertEqual(json.loads(self.ask('/api/state')[1])['note'], 'not shown here')
        self.assertEqual(json.loads(self.ask('/api/events')[1]), [{'text': 'x'}])

    def test_any_address_is_taken_out(self):
        said = ['from 203.0.113.9:22101', '192.168.7.9', '10.1.2', 'build 1.1 of 10.0.26300', 'mod 1.2.3', '1.2.3.4.5', '300.1.1.1', '127.0.0.1']
        self.assertEqual(public.clean(said), ['from (an address):22101', '(an address)', '(an address)', *said[3:]])

    def test_the_names_in_a_map_are_words_too(self):
        """Whoever hands work in is a key in some maps, and may have used an address as a name."""
        snap = copy.deepcopy(self.SNAP)
        snap['farm']['queued_by'] = {'a.b@c.org': {'x': 1}}
        snap['farm']['stuck'] = [{'owner': 'a.b@c.org', 'why': 'held', 'jobs': 1}]
        snap['builds'] = {'machines': {'a.b@c.org': {'now': []}, 'd.e@f.org': {'now': ['C:\\Users\\x']}, '(an address)': {'now': [7]}, 3: 4, 'C:\\Users\\x\\y': 1}}
        got = public.outside(snap, [])
        self.assertNotIn('queued_by', got['farm'])
        self.assertNotIn('stuck', got['farm'])
        self.assertEqual(got['builds']['machines'], {'(an address) 2': {'now': []}, '(an address) 3': {'now': ['(a path)']}, '(an address)': {'now': [7]}, 3: 4, '(a path)': 1})
        self.assertNotRegex(json.dumps(got), r'@|Users')

    def test_what_the_board_sent_is_shown_with_its_age(self):
        self.assertEqual(json.loads(self.ask('/api/state')[1])['heard'], 0)
        self.send({'kind': 'hold', 'body': {'words': []}}, {'kind': 'state', 'body': {'now': 5, 'alarms': [], 'events': [{'text': 'x'}]}},
                  {'kind': 'evidence', 'body': {'outline': {'goal': 'g'}, 'checks': {'A-1': {'id': 'A-1'}}}},
                  {'kind': '../out', 'body': {}}, {'kind': 'state', 'body': 'no object'})
        self.of.made.clear()
        got = json.loads(self.ask('/api/state')[1])
        self.assertEqual(got['heard'], 5)
        self.assertGreater(got['now'], 1e9)
        self.assertEqual(json.loads(self.ask('/api/events')[1]), [{'text': 'x'}])
        self.assertEqual(json.loads(self.ask('/api/evidence')[1]), {'goal': 'g'})
        self.assertEqual(json.loads(self.ask('/api/evidence?check=A-1')[1]), {'id': 'A-1'})
        self.assertEqual(self.ask('/api/evidence?check=A-1&run=x')[0], 404)
        self.assertEqual(sorted(os.listdir(self.dir.name)), ['evidence.json', 'hold.json', 'state.json'])

    def test_nothing_can_be_done_there(self):
        for path in ('/api/act', '/api/signin'):
            self.assertEqual(self.ask(path, 'POST')[0], 501)
            self.assertEqual(self.ask(path)[0], 404)
        self.assertEqual(self.ask('/../config.py')[0], 404)
        self.assertEqual(self.ask('/', host='other.example')[0], 421)
        self.assertEqual(self.ask('/')[0], 200)
        self.assertIs(json.loads(self.ask('/api/me')[1])['signed_in'], False)

    def test_a_cache_between_keeps_the_packed_and_the_plain_apart(self):
        for coding in ('gzip', 'identity'):
            c = http.client.HTTPConnection('127.0.0.1', self.server.server_address[1], timeout=60)
            self.addCleanup(c.close)
            c.request('GET', '/app.js', headers={'Host': 'open.example', 'Accept-Encoding': coding})
            r = c.getresponse()
            self.assertEqual((r.getheader('Vary'), r.getheader('Content-Encoding', 'identity')), ('Accept-Encoding', coding))
            r.read()

    def test_who_asks_too_much_waits_and_others_do_not(self):
        rate = public.Rate(2, 1)
        self.assertEqual([rate.allows('a', 0), rate.allows('a', 0), rate.allows('a', 0), rate.allows('b', 0), rate.allows('a', 1.5)], [True, True, False, True, True])

    def test_only_flights_of_the_list_are_asked_of_the_store(self):
        asked = []
        of = public.Everybody(self.dir.name, 'store.json', ask=lambda *a, **k: asked.append(a) or [])
        self.send({'kind': 'hold', 'body': {'words': []}})
        of.own['battles'] = (0, {'runs': [{'run': 'a/try1'}]}, None)
        self.assertTrue(of.listed('a/try1'))
        self.server.of = of
        self.assertEqual(self.ask('/api/battle?run=other')[0], 404)
        self.assertEqual(asked, [])

    def test_a_store_that_refuses_is_asked_again_and_then_the_last_answer_serves(self):
        said, self.of.pause = [RuntimeError('no'), {'a': 1}, RuntimeError('no'), RuntimeError('no'), RuntimeError('no'), RuntimeError('no')], 0

        def make():
            got = said.pop(0)
            if isinstance(got, Exception):
                raise got
            return got
        with contextlib.redirect_stdout(io.StringIO()):
            first = self.of.once('k', 0, make)
            self.assertEqual(json.loads(gzip.decompress(first)), {'a': 1})
            self.assertEqual(self.of.once('k', 0, make), first)
            self.of.made.clear()
            with self.assertRaises(RuntimeError):
                self.of.once('k', 0, make)

    def test_the_board_sends_the_tables_once_and_the_state_each_time(self):
        class Board:
            history = type('H', (), {'events': staticmethod(lambda n, kinds=None: [])})
            evidence = type('E', (), {'data': {'rows': {'A-1': {}}}, 'outline': staticmethod(lambda: {'goal': 'g'}), 'check': staticmethod(lambda k: {'id': k})})
            snapshot = staticmethod(lambda: Public.SNAP)
        sender, state = public.Sender(Board, {'command': []}), {}
        self.assertEqual([f['kind'] for f in sender.frames(state)], ['hold', 'state', 'evidence'])
        self.assertEqual([f['kind'] for f in sender.frames(state)], ['state'])


if __name__ == '__main__':
    done = unittest.main(exit=False).result
    good = done.testsRun - len(done.failures) - len(done.errors) - len(done.skipped)
    print(f'{good}/{done.testsRun} passed')
    sys.exit(good != done.testsRun)
