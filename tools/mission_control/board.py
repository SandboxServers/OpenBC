"""Reads every source on its own thread and at its own pace, and keeps for each what it read,
when, and what went wrong. A page is never better than its oldest number, so every number
travels with its age."""
import os
import threading
import time

from . import alarms, battle, builds, clashes, evidence, flights, handover, history, machines, procs, records, telemetry, repo, scoreboard, seen, sessions, standing


class NotYet(Exception):
    """What this source builds on is not read yet: no fault, look again shortly."""


class Source:
    def __init__(self, name, label, every, read, stale=None):
        self.name, self.label, self.every, self.read = name, label, every, read
        self.stale = stale or max(3 * every, 30)
        self.data, self.at, self.error, self.took = None, 0.0, None, 0.0

    def turn(self):
        began = time.time()
        try:
            data = self.read()
            self.data, self.at, self.error = data, time.time(), None
        except NotYet:
            self.took = self.every - 2.0        # try again in two seconds, not in a whole turn
            return
        except Exception as e:      # shown on the page; what was read before stays, with its age
            said = f'{type(e).__name__}: {e} {getattr(e, "stderr", "") or ""}'.strip()[:300]
            if said != self.error:  # the log keeps what the page forgets once it reads again
                print(time.strftime('%Y-%m-%d %H:%M:%S'), 'cannot read', self.label, '-', said, flush=True)
            self.error = said
        self.took = time.time() - began

    def state(self):
        return {'label': self.label, 'at': self.at, 'error': self.error, 'stale': self.stale,
                'every': self.every, 'took': round(self.took, 3)}


class Board:
    def __init__(self, config):
        self.config = config
        self.processes = {}
        self.unshipped_of = (None, [])
        self.clashes = clashes.Clashes(config)
        self.host = machines.Host(config)
        self.sessions = sessions.Sessions(config)
        self.flights = flights.Flights(config)
        self.builds = builds.Builds(config)
        self.evidence = evidence.Evidence(config)
        self.history = history.History(config)
        self.looks = handover.Looks(os.path.join(config.state, 'looks.json'))
        self.sources = [Source(*a) for a in (
            ('processes', 'the running programs', 5, self.read_processes),
            ('host', 'this PC\u2019s load', 5, self.host.look),
            ('sessions', 'the Claude sessions', 6, self.read_sessions, 45),
            ('flights', 'the test flights', 6, self.read_flights, 45),
            ('recordings', 'the recordings', 30, self.flights.look_recordings, 180),
            ('farm', 'the scheduler', 10, lambda: machines.farm(config), 90),
            ('campaign', 'the campaign', 30, lambda: machines.campaign(config, self.processes), 150),
            ('lanes', 'the build lanes', 10, lambda: machines.lanes(config), 90),
            ('repo', 'the branches', 60, repo.Branches(config).look, 300),
            ('pulls', 'the pull requests', 120, lambda: repo.pulls(config), 600),
            ('unshipped', 'the work not in a pull request', 90, self.read_unshipped, 450),
            ('clashes', 'the changes that meet', 120, self.read_clashes, 600),
            ('records', 'the validation tables', 120, lambda: records.look(config, self.evidence), 600),
            ('standing', 'what the closed checks are worth today', 120, standing.Standing(config).look, 600),
            ('scoreboard', 'the campaign scoreboard', 60, scoreboard.Scoreboard(config).look, 400),
            ('games', 'the public games', 30, scoreboard.Games(config.public_games).look, 200),
            ('decisions', 'the decisions', 15, lambda: records.decisions(config), 90),
            ('findings', 'the findings', 20, lambda: handover.findings(os.path.join(config.shared, 'findings')), 120),
            ('main', 'the builds of main', 180, lambda: builds.main_branch(config), 900),
            ('builds', 'the builds', 15, self.read_builds, 120),
        )]
        if config.farm:
            self.sources.append(Source('campaign_build', 'the age of the campaign\u2019s build', 300, lambda: builds.campaign_build(config), 1500))
            self.sources.append(Source('ages', 'the age of what is shown', 300, self.read_ages, 1500))
        self.battles = battle.Battles(config.telemetry) if config.telemetry else None
        self.seen = seen.Seen(config.telemetry) if config.telemetry else None
        if config.telemetry:
            self.sources.append(Source('telemetry', 'the telemetry store', 60,
                                       lambda: telemetry.look(config.telemetry), 300))
            self.sources.append(Source('battles', 'the flights in the telemetry', 10, self.battles.look, 60))
            self.sources.append(Source('sending', 'what the flights send', 60,
                                       lambda: telemetry.health(config.telemetry), 300))
        self.by_name = {s.name: s for s in self.sources}

    def read_processes(self):
        self.processes = procs.processes()
        return len(self.processes)

    def read_sessions(self):
        return self.sessions.look(self.processes or None)

    def read_flights(self):
        if not self.processes:
            raise NotYet()
        return self.flights.look(self.processes, self.by_name['sessions'].data or [])

    def read_builds(self):
        sessions, farm = self.by_name['sessions'].data, self.by_name['farm'].data
        if sessions is None or not self.by_name['recordings'].at:
            raise NotYet()
        live = {m['name']: (m.get('campaign') or {}).get('live') or {} for m in (farm or {}).get('machines', [])}
        live = {name: s.get('build') for name, s in live.items() if flights.server_of({'live': s}) != 'original'}
        jobs = (flights.read_json(os.path.join(self.config.farm, 'status.json')) if self.config.farm else None) or {}
        return self.builds.look(sessions, self.flights.ends, jobs, live)

    def read_ages(self):
        if not self.by_name['farm'].data:           # what the long matches fly
            raise NotYet()
        return builds.ages(self.config, self.by_name['farm'].data)

    def read_unshipped(self):
        branches, listed = self.by_name['repo'].data, self.by_name['pulls'].data
        if not branches or not listed:
            raise NotYet()
        # Only again when a branch or a pull request's head has moved.
        key = (tuple((b['name'], b['commit']) for b in branches['local']),
               tuple((p['number'], p['state'], p['head']) for p in listed['pulls']), int(time.time() // 3600))
        if key != self.unshipped_of[0]:
            self.unshipped_of = (key, repo.unshipped(self.config, branches['local'], listed['pulls']))
        return self.unshipped_of[1]

    def read_clashes(self):
        branches = self.by_name['repo'].data
        if not branches:
            raise NotYet()
        return self.clashes.look(branches['local'])

    def handover(self):
        """What changed since the owner last looked."""
        since = self.looks.since or time.time() - 6 * 3600
        return dict(handover.summary(since, self.history.since(since), (self.evidence.data or {}).get('changes', {}),
                                self.by_name['findings'].data or [], {a['key'] for a in self.snapshot()['alarms']}), known=bool(self.looks.since))

    def once(self):
        for s in self.sources:
            s.turn()

    def start(self):
        def keep(source):
            while True:
                source.turn()
                time.sleep(max(1.0, source.every - source.took))

        def note():
            while True:
                time.sleep(20)
                try:
                    self.history.note(self.snapshot())
                except Exception as e:
                    print('history:', repr(e), flush=True)

        # In this order, each after what it builds on has had a moment.
        for i, s in enumerate(self.sources):
            threading.Thread(target=keep, args=(s,), daemon=True).start()
            if s.name in ('processes', 'sessions', 'recordings', 'pulls'):
                time.sleep(3.0 if s.name == 'pulls' else 0.0)
                time.sleep(1.0)
        threading.Thread(target=note, daemon=True).start()

    def snapshot(self):
        now = time.time()
        snap = {'now': now, 'sources': {s.name: s.state() for s in self.sources}}
        for s in self.sources:
            if s.name not in ('processes', 'recordings'):
                snap[s.name] = s.data
        # A source not read yet is not an alarm in the first moments.
        snap['starting'] = [s.label for s in self.sources if not s.at and not s.error]
        snap['alarms'] = alarms.look(snap, now)
        return snap
