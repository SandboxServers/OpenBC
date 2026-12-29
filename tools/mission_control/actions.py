"""The only things the page can do. Each has a name, checked values and nothing else: no
command, path or text of the page ever becomes a command. Every attempt is written to
actions.log in the state folder.

Not here, on purpose: merging, deleting recordings, anything on a machine beyond our own
worker, permission settings."""
import json
import os
import re
import secrets
import subprocess
import sys
import time

from .flights import read_json
from .records import decisions


class Refused(ValueError):
    pass


def need(ok, why):
    if not ok:
        raise Refused(why)


def line(value, limit=300):
    need(isinstance(value, str), 'text expected')
    text = ' '.join(value.split())
    need(0 < len(text) <= limit, f'1 to {limit} characters expected')
    return text


def whole(value, low, high):
    need(isinstance(value, int) and not isinstance(value, bool) and low <= value <= high,
         f'a whole number from {low} to {high} expected')
    return value


def flag(value):
    need(isinstance(value, bool), 'yes or no expected')
    return value


class Actions:
    def __init__(self, config):
        self.config = config
        # name -> (function, the arguments it takes)
        self.table = {
            'decision_note': (self.decision_note, ('id', 'answer')),
            'slots': (self.slots, ('kind', 'value')),
            'pairs_campaign': (self.pairs_campaign, ('on',)),
            'machine_pause': (self.machine_pause, ('machine', 'on', 'why')),
            'campaign_host': (self.campaign_host, ('machine', 'on')),
            'priority': (self.priority, ('what', 'priority')),
            'again': (self.again, ('id',)),
            'cancel': (self.cancel, ('what',)),
        }

    def run(self, name, args, who):
        outcome = 'refused'
        try:
            need(name in self.table, 'no such action')
            function, takes = self.table[name]
            need(isinstance(args, dict) and set(args) == set(takes), 'wrong arguments')
            result = function(**args)
            outcome = 'done: ' + result
            return result
        except Refused as e:
            outcome = f'refused: {e}'
            raise
        except Exception as e:
            outcome = f'failed: {type(e).__name__}: {e}'
            raise
        finally:
            self.log(who, name, args, outcome)

    def log(self, who, name, args, outcome):
        os.makedirs(self.config.state, exist_ok=True)
        with open(os.path.join(self.config.state, 'actions.log'), 'a', encoding='utf-8') as f:
            f.write(json.dumps({'at': round(time.time()), 'who': who, 'action': str(name)[:40],
                                'args': json.dumps(args)[:600], 'outcome': outcome[:300]}) + '\n')

    # The scheduler's folder: what it knows, and its inbox.

    def farm_status(self):
        d = read_json(os.path.join(self.config.farm, 'status.json')) if self.config.farm else None
        need(d, 'there is no scheduler to tell')
        need(time.time() - d.get('written', 0) < 180, 'the scheduler has stopped; it would not read this')
        return d

    def inbox(self, ending, body):
        folder = os.path.join(self.config.farm, 'inbox')
        name = f'mc-{secrets.token_hex(8)}'
        with open(os.path.join(folder, name + '.tmp'), 'w', encoding='utf-8') as f:
            json.dump(body, f)
        os.replace(os.path.join(folder, name + '.tmp'), os.path.join(folder, name + ending))

    def decision_note(self, id, answer):
        need(any(r.get('id') == id for r in decisions(self.config)['open']), 'no such open decision')
        answer = line(answer)
        with open(os.path.join(self.config.shared, 'decisions-from-page.tsv'), 'a', encoding='utf-8') as f:
            f.write(f'{time.time():.0f}\t{id}\t{answer}\tfrom the mission control page\n')
        return f'noted for the coordinator: {id}: {answer}'

    def slots(self, kind, value):
        names = {'drawn': 'slots-limit', 'undrawn': 'slots-limit-undrawn'}
        need(kind in names, 'drawn or undrawn')
        value = whole(value, 0, self.config.slot_max)
        path = os.path.join(self.config.shared, names[kind])
        with open(path, 'w', encoding='ascii') as f:
            f.write(f'{value}\n')
        return f'{kind} fights at once on this PC: {value}'

    def pairs_campaign(self, on):
        path = os.path.join(self.config.shared, 'campaign.stop')
        if flag(on):
            if os.path.exists(path):
                os.remove(path)     # our own mark, empty; the campaign's records are elsewhere
            return 'the stop mark of the pairs campaign is gone; if it had ended, it has to be started again'
        with open(path, 'a', encoding='utf-8'):
            pass
        return 'the pairs campaign stops after the pairs in the air'

    def machine(self, name):
        need(isinstance(name, str) and name in self.farm_status().get('machines', {}), 'no such machine')
        return name

    def machine_pause(self, machine, on, why):
        machine, on = self.machine(machine), flag(on)
        why = line(why, 200) if on else ''
        self.inbox('.pause', {'machine': machine, 'on': on, 'why': why and why + ' (from mission control)'})
        return f'{machine}: ' + ('takes nothing new' if on else 'takes work again')

    def campaign_host(self, machine, on):
        machine, on = self.machine(machine), flag(on)
        tool = os.path.join(self.config.farm_tools, 'farm.py')
        need(self.config.farm_tools and os.path.isfile(tool), 'the farm\u2019s tools are not set up for this page')
        done = subprocess.run(
            [self.config.python or sys.executable, '-B', tool, 'campaign', 'start' if on else 'stop', machine,
             '--state', self.config.farm], capture_output=True, text=True, timeout=60,
            creationflags=0x08000000 if os.name == 'nt' else 0)
        need(done.returncode == 0, 'the farm refused: ' + (done.stderr or done.stdout).strip()[-200:])
        return f'{machine}: campaign ' + ('on' if on else 'off after its session')

    def jobs_of(self, what):
        """The queued or flying jobs that "what" means to the scheduler: an owner, or how a
        folder's name begins."""
        need(isinstance(what, str) and re.fullmatch(r'[\w. -]{2,80}', what), 'an owner or a name')
        jobs = [j for j in self.farm_status().get('jobs', [])
                if j['state'] in ('queued', 'leased') and j.get('runner') != 'campaign'
                and (j.get('owner') == what or j['name'].startswith(what))]
        need(jobs, 'nothing queued or flying is meant by that')
        return jobs

    def priority(self, what, priority):
        n = len(self.jobs_of(what))
        priority = whole(priority, -1000, 1000)
        self.inbox('.priority', {'what': what, 'priority': priority})
        return f'priority {priority} for {n} jobs of {what}'

    def again(self, id):
        job = next((j for j in self.farm_status().get('jobs', []) if j['id'] == id), None)
        need(job and job['state'] in ('done', 'failed') and job.get('runner') != 'campaign',
             'only an ended fight can be flown again')
        self.inbox('.again', {'id': id})
        return f'{job["name"]} is queued once more'

    def cancel(self, what):
        n = len(self.jobs_of(what))
        self.inbox('.cancel', what)         # the bare text, as farm.py hands it in
        return f'cancelling {n} jobs of {what}'
