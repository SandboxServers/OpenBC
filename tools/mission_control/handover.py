"""What changed since the owner last looked, and the findings the sessions leave for
each other in shared/findings. Reads and sorts; it judges nothing itself."""
import glob
import json
import os
import re
import threading
import time

from .records import CLOSED

AWAY = 1800         # not seen for this long: the next look begins a new visit
FIELDS = ('saw', 'build', 'evidence', 'sure', 'repeat', 'next', 'touches', 'taken back')


def findings(folder):
    """shared/findings/<date>-<session>-<short-name>.md, newest first; the form is in RULES.md."""
    out = []
    for path in glob.glob(os.path.join(folder, '*.md')):
        name = os.path.basename(path)[:-3]
        m = re.fullmatch(r'(\d{4}-\d\d-\d\d)-([^-]+)-(.+)', name)
        if not m:
            continue
        try:
            with open(path, encoding='utf-8', errors='replace') as f:
                text = f.read(8000)
            changed = os.path.getmtime(path)
        except OSError:
            continue
        row = {'id': name, 'from': m[2], 'name': m[3].replace('-', ' '), 'at': changed}
        for field in FIELDS:
            got = re.search(rf'(?im)^{field}[ \t]*:[ \t]*(.*)$', text)
            row[field.replace(' ', '_')] = got[1].strip() if got else ''
        out.append(row)
    return sorted(out, key=lambda r: -r['at'])


class Looks:
    """When the owner was here. A visit goes on until AWAY passes without a look; until it
    does, "since you last looked" keeps meaning the end of the visit before."""

    def __init__(self, path):
        self.path, self.lock = path, threading.Lock()
        try:
            with open(path, encoding='utf-8') as f:
                d = json.load(f)
            self.last, self.since = float(d['last']), float(d['since'])
        except (OSError, ValueError, KeyError, TypeError):
            self.last = self.since = 0.0

    def look(self, now=None):
        now = now or time.time()
        with self.lock:
            if now - self.last > AWAY:
                self.since = self.last      # 0: nobody was seen before
            self.last = now
            with open(self.path + '.new', 'w', encoding='utf-8') as f:
                json.dump({'last': self.last, 'since': self.since}, f)
            os.replace(self.path + '.new', self.path)


def checks_since(changes, since):
    """(closed, opened again) since then: [{id, why}], from each check's changes of state."""
    closed, again = [], []
    for case, steps in changes.items():
        before = [s for s in steps if s['at'] <= since]
        was, now = before[-1]['status'] if before else 'Open', steps[-1]['status']
        if (was in CLOSED) != (now in CLOSED):
            (closed if now in CLOSED else again).append({'id': case, 'status': now, 'why': steps[-1]['why']})
    return closed, again


def summary(since, events, changes, found, raised=()):
    """events: of the history since then, newest first; raised: keys of the alarms standing now."""
    closed, again = checks_since(changes, since)
    new = [f for f in found if f['at'] > since]
    over, seen = [], set()
    for e in events:
        # That a flight or a session was slow for a while is no concern worth telling again.
        if e['kind'] == 'cleared' and e['key'] not in seen and e['key'] not in raised \
                and not e['key'].startswith(('stuck:', 'silent:', 'source:', 'alarm:')):
            seen.add(e['key'])
            over.append(re.sub(r'^Cleared: ', '', e['text']))
    return {'since': since, 'closed': closed, 'again': again, 'over': over,
            'merged': [e['text'] for e in events if e['kind'] == 'code' and ' merged: ' in e['text']],
            'found': [f for f in new if not f['taken_back']], 'withdrawn': [f for f in new if f['taken_back']]}
