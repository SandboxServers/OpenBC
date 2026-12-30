"""The original games in a fight, one by one, over its whole length: how long each was connected and
aboard a ship, what was shot, how its count of None went, how long it stood still and why it ended.

The original gives up one reference to Python's None for every torpedo and pulse bolt and never takes
it back; at nought it crashes. Our pilot, inside the game, writes the count down once a second, so it
is measured. Read from the recordings, once each, in the folders OPENBC_REAL_GAMES names. What a
recording does not say is None, never nought. Only for the home board: the public page serves no views.
"""
import bisect
import glob
import json
import os
import re
import threading
import time
import traceback

ID = 'realgames'
LABEL = 'Original games'
VERSION = 3             # of what is kept: another one is read anew
STEP = 10               # seconds between two points of a line
LOADING = 2             # the first lines of a .frames file, a second each, are the game's start
RESERVE = 100000        # a count the game never has by itself: about 10,000 is its own
FIXED = 4               # handlers the fix puts in place of the game's
END = 30                # a log that stops so near the run's end was stopped with it
LOG = re.compile(r'([a-z]+)(\d*)\.log')
FIRED = re.compile(rb'\] (\w+) fired (torpedo|pulse)\b')
NAMED = re.compile(rb'player name: (\w+)')


def sitting(folder, name):
    """One start of one game, from what its pilot wrote; None if the pilot did not count."""
    line, seen, spans = [], {'torpedo': 0, 'pulse': 0}, []
    out = {'choice': None, 'handlers': None, 'file': None, 'joined': None, 'asked': None}
    first = last = None
    aboard, quit_, counts, dead = None, False, [], []
    with open(os.path.join(folder, name + '.log'), encoding='latin-1') as f:
        for text in f:
            p = text.rstrip('\r\n').split('\t')
            try:
                at, kind, more = float(p[1]), p[2], p[3:]
            except (IndexError, ValueError):
                continue                        # a line the crash cut off, maybe in the middle of its time
            first = at if first is None else first
            last = at
            if kind == 'message' and more:
                if more[0] in ('25', '26'):
                    seen['torpedo' if more[0] == '25' else 'pulse'] += 1
            elif kind in ('nonerefs', 'nones') and more and more[0].isdigit():
                if out['joined'] is not None:       # before that the game is still loading its scripts
                    if not line or at - line[-1][0] >= STEP:
                        line.append([at, int(more[0]), seen['torpedo'], seen['pulse']])
                    newest = [at, int(more[0]), seen['torpedo'], seen['pulse']]
                    out['newest'] = newest
                    counts.append(newest[:2])
                if len(more) > 2 and more[1].isdigit():
                    out['handlers'], out['file'] = int(more[1]), more[2] == '1'
                out['counted'] = True
            elif kind == 'network' and more and more[0].startswith('status 2'):
                out['asked'] = at
            elif kind == 'told' and more and more[0].startswith('Connection completed'):
                out['joined'] = at
            elif kind == 'dialog' and len(more) > 1 and more[0] == 'pressed':
                out['choice'] = {'OK': 'accepted', 'Cancel': 'refused'}.get(more[1], more[1])
            elif kind == 'act' and more and more[0] == 'quit':
                quit_ = True
            elif kind == 'state' and more:
                if more[0] == 'flying' and aboard is None:
                    aboard = at
                elif more[0] != 'flying' and aboard is not None:
                    spans.append([aboard, at])
                    aboard = None
                if more[0] == 'dead':
                    dead.append(at)
    if first is None or not out.pop('counted', False):
        return None
    if aboard is not None:
        spans.append([aboard, last])
    newest = out.pop('newest', None)
    if newest and line[-1] != newest:
        line.append(newest)
    crashed = any(os.path.exists(os.path.join(folder, name + e)) for e in ('.rpt', '.frames.crash'))
    return dict(out, deaths=len(dead), falls=falls(counts, dead, out['joined'] + 30) if out['joined'] else None, began=first, ended=last, line=line, aboard=spans, seen=seen if out['joined'] else None,
                crashed=crashed, quit=quit_, stall=stall(folder, name, first))


def falls(counts, dead, settled):
    """[what the count lost around the ends of its own ships, what it lost otherwise], from when it had settled."""
    counts = [c for c in counts if c[0] >= settled]
    if not counts:
        return None
    times = [c[0] for c in counts]

    def at(t):
        return counts[max(0, bisect.bisect_right(times, t) - 1)][1]
    around, until = 0, times[0]
    for d in dead:                                      # two ends close together share their seconds
        a, b = max(until, d - 3), max(until, d + 25)
        around, until = around + at(a) - at(b), b
    return [around, counts[0][1] - counts[-1][1] - around]


def stall(folder, name, first):
    """[seconds, when] of the longest picture after the start. The first line of .frames ends as the log begins."""
    try:
        with open(os.path.join(folder, name + '.frames'), encoding='latin-1') as f:
            rows = [x.split('\t') for x in f.read().split('\n') if x]
        at, most = first, None
        for i, r in enumerate(rows):
            at += int(r[0]) / 1000 if i else 0
            if i >= LOADING and len(r) > 6 and (most is None or int(r[-1]) > most[0]):
                most = [int(r[-1]), at]
        return most and [most[0] / 1000, most[1]]
    except (OSError, ValueError):
        return None


def own_shots(folder):
    """{player: [{torpedo, pulse} of each time they came in]}, as the server's log has it; None without one."""
    out, now = {}, {}
    try:
        with open(os.path.join(folder, 'server.log'), 'rb') as f:
            for text in f:
                if b' fired ' in text:
                    m = FIRED.search(text)
                    who = m and now.get(m[1])
                    if who is not None:
                        who[m[2].decode()] += 1
                elif b'player name: ' in text:
                    m = NAMED.search(text)
                    if m and not m[1].startswith(b'Captain'):
                        now[m[1]] = {'torpedo': 0, 'pulse': 0}
                        out.setdefault(m[1].decode('latin-1').lower(), []).append(now[m[1]])
    except OSError:
        return None
    return out


def why(s, end):
    """How a game came to its end, as far as the recording says."""
    if s['crashed']:
        return 'crashed'
    if s['joined'] is None and s['choice'] == 'refused':
        return 'refused'
    if s['quit']:
        return 'left'
    return 'stayed' if end - s['ended'] < END else 'unknown'


def fixed(s):
    """Whether the fix worked in that game: its handlers were in place. None where the pilot did not look."""
    return None if s['handlers'] is None else s['handlers'] >= FIXED


def pace(line, end):
    """Seconds until the count would reach nought, by its last ten minutes; None unless it falls steadily."""
    late = [p for p in line if p[0] >= line[-1][0] - 600] if line else []
    if len(late) < 6 or late[-1][0] - late[0][0] < 120:
        return None
    a, b = late[0], late[-1]
    falls = (a[1] - b[1]) / (b[0] - a[0])
    return b[1] / falls if a[1] - b[1] > 100 else None


def read(folder):
    """What the page shows of one recording; None if no game of it counted."""
    with open(os.path.join(folder, 'run.json'), encoding='utf-8') as f:
        about = json.load(f)
    names = sorted((m[1], int(m[2] or 1), m[0][:-4]) for m in map(LOG.fullmatch, os.listdir(folder)) if m and m[1] != 'server')
    games, shots = [], None
    for who, _, name in names:
        s = sitting(folder, name)
        if s:
            games.append(dict(s, who=who.capitalize(), name=name))
    if not games:
        return None
    shots, came = own_shots(folder), {}
    end = about.get('ended') or max(g['ended'] for g in games)
    zero = min(g['began'] for g in games)
    for g in games:
        g['shots'] = None
        if g['asked'] is not None:                      # the server took the name down: the next of its counts
            i = came[g['who']] = came.get(g['who'], -1) + 1
            mine = (shots or {}).get(g['who'].lower(), [])
            g['shots'] = mine[i] if i < len(mine) else None
        g['why'] = why(g, max(x['ended'] for x in games))
        g['fix'] = fixed(g)
        g['reserve'] = any(p[1] > RESERVE for p in g['line'])        # the fix's other half: a large reserve put by
        around, rest = g['falls'] or (0, 0)
        steps = g['fix'] and around > 0 and rest < around / 10      # it falls with its ships and not with time
        g['left'] = pace(g['line'], end) if g['why'] != 'crashed' and not steps else None
        g['ships_left'] = g['line'][-1][1] * g['deaths'] / around if steps else None
        for k in ('began', 'ended', 'joined'):
            g[k] = None if g[k] is None else round(g[k] - zero, 1)
        g['line'] = [[round(p[0] - zero, 1), *p[1:]] for p in g['line']]
        g['aboard'] = [[round(a - zero, 1), round(b - zero, 1)] for a, b in g['aboard']]
        g['stall'] = g['stall'] and [g['stall'][0], round(g['stall'][1] - zero, 1)]
        del g['handlers'], g['quit'], g['asked'], g['crashed']
    args = about.get('server args')
    return {'scene': str(about.get('scene', '')).split(' ')[0], 'server': about.get('server'), 'build': about.get('openbc_build'),
            'began': about.get('began') or zero, 'ended': end, 'drawn': not about.get('no_draw'),
            'quiet': None if args is None else any(str(a).startswith('--named-shots') for a in args),
            'games': games}


class Runs:
    def __init__(self, folders, keep='', told=None):
        self.folders, self.keep, self.lock = folders, keep, threading.Lock()
        self.told = {os.path.normpath(k): v for k, v in (told or {}).items()}      # by hand: {folder: quieter shots or not}
        self.known, self.asked, self.busy, self.waiting = {}, 0, False, 0

    def stamp(self, folder):
        """Changes when anything of a recording does: a copy may still be on its way."""
        return [VERSION] + sorted([n, os.path.getsize(p)] for n in os.listdir(folder)
                                  if n == 'run.json' or n.endswith(('.log', '.rpt', '.frames', '.crash')) for p in [os.path.join(folder, n)])

    def load(self):
        try:
            found = [os.path.dirname(p) for root in self.folders for deep in ('', '*/', '*/*/')
                     for p in glob.glob(os.path.join(glob.escape(root), deep + 'run.json'))]
            self.waiting = sum(os.path.normpath(f) not in self.known for f in found)
            here = {}
            for folder in map(os.path.normpath, found):
                try:
                    stamp = self.stamp(folder)
                    if self.known.get(folder, [None])[0] != stamp:
                        self.known[folder] = [stamp, read(folder)]
                        self.save()
                except (OSError, ValueError, KeyError):
                    traceback.print_exc()               # said in the log, tried again next time
                    continue
                finally:
                    self.waiting = max(0, self.waiting - 1)
                here[folder] = self.known[folder]
            self.known = here
            self.save()
        finally:
            self.busy = False

    def save(self):
        if self.keep:
            os.makedirs(os.path.dirname(self.keep), exist_ok=True)
            with open(self.keep + '.new', 'w', encoding='utf-8') as f:
                json.dump(self.known, f)
            os.replace(self.keep + '.new', self.keep)

    def name(self, folder):
        """Below the folder named in the configuration: the last part alone is the same for every repeat."""
        for root in map(os.path.normpath, self.folders):
            if folder.startswith(root + os.sep):
                return folder[len(root) + 1:].replace(os.sep, '/')
        return os.path.basename(folder)

    def by_hand(self, folder, run):
        """Whether shots were sent the quieter way, by the testers' word where the recording does not say."""
        if run['quiet'] is None:
            for root, quiet in self.told.items():
                if folder.startswith(root + os.sep):
                    return {'quiet': bool(quiet), 'quiet_told': True}
        return {}

    def look(self):
        """Hands out what is there and reads on beside it, a minute apart at least."""
        with self.lock:
            if not self.asked and self.keep:
                try:
                    with open(self.keep, encoding='utf-8') as f:
                        self.known = json.load(f)
                except (OSError, ValueError):
                    pass
            if not self.busy and (not self.asked or time.monotonic() - self.asked > 60):
                self.busy, self.asked = True, time.monotonic()
                threading.Thread(target=self.load, daemon=True).start()
        runs = [dict(r, id=self.name(folder), **self.by_hand(folder, r)) for folder, (_, r) in list(self.known.items()) if r]
        return {'runs': sorted(runs, key=lambda r: -r['began']), 'reading': self.waiting if self.busy else 0,
                'named': bool(self.folders)}


RUNS = Runs([f for f in os.environ.get('OPENBC_REAL_GAMES', '').split(os.pathsep) if f],
            os.path.join(os.environ['OPENBC_MISSION_STATE'], 'real-games.json') if os.environ.get('OPENBC_MISSION_STATE') else '',
            json.loads(os.environ.get('OPENBC_REAL_GAMES_QUIET') or '{}'))


def runs(query, signed):
    return RUNS.look()


ROUTES = {'/api/realgames': runs}
STATIC = {'/realgames.js': 'static/realgames.js'}
