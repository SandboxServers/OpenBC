"""How a flight really ended, read from its recording: its exit code says only whether the lab's program got through.

crash   a game or the server ended by itself
hang    a game said nothing any more, and still didn't when the flight ended
missed  an order of the scene found no ship, so what it was there to show did not happen
clean   none of these

The first that fits counts. A hang is what the lab says ("games hung" in run.json). Recordings from before it said so
are told as one only where three signs agree: hang.txt (which alone is also written for a game that went on again),
an order without an answer, and a game that was silent for long. What else a scene may have missed only the scene
knows ("never lost" may be just what it wanted), so nothing of that is told here."""
import json
import os
import re
import time

from . import asked

KINDS = ('crash', 'hang', 'missed', 'broke', 'clean')   # broke: the flight failed and none of the others says why
SILENT = 15                                             # seconds, as the lab's own limit at the end of a flight
DAY = 86400
AT_ONCE = 150                                           # so many recordings are read in one look: the page doesn't wait for a day of them


def read(path):
    try:
        with open(path, encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def refused(log):
    """What our server said when it did not start, or '' where its log says nothing of that. log: the end of it."""
    last = (log.strip().splitlines() or [''])[-1]
    m = re.search(r'not starting: (.+?)(?: ====)?$|\[ERROR\] \[init\] (.+)$', last)
    if m and 'scripts of that game' in (m[1] or m[2]):     # what follows names files of a mod, which are its makers'
        return 'it can’t use the scripts of that game'
    # a file by its name alone: everybody may read this, and where it lies is nobody's business
    return re.sub(r'(?:[A-Za-z]:|(?<![\w.])\.{0,2})[\\/](?:[^\s\\/:]+[\\/])*', '', m[1] or m[2])[:160] if m else ''


def told(run, steps, looked_into, log=''):
    """-> {kind, who, step, seconds, why}. run: its run.json, steps: its steps.json, looked_into: whether hang.txt is
    there, log: the end of our server's log."""
    halts = {n: ms / 1000 for n, ms in (run.get('halt ms') or {}).items() if isinstance(ms, (int, float))}
    steps = [s for s in steps if isinstance(s, dict)] if isinstance(steps, list) else []
    first = lambda answer: next(((i, s) for i, s in enumerate(steps, 1) if s.get('answer') == answer), (None, {}))

    def out(kind, why='', who='', step=None, seconds=None):
        return {'kind': kind, 'who': who, 'step': step, 'seconds': seconds and round(seconds), 'why': why}
    if run.get('server stopped') and run.get('server') == 'ours' and refused(log):      # by itself too, but no crash
        return out('broke', f'our server didn’t start: {refused(log)}', 'server')
    if run.get('server stopped'):
        return out('crash', 'the server ended by itself', 'server')
    if run.get('games crashed'):
        n = run['games crashed']
        return out('crash', 'a game crashed' if n == 1 else f'{n} games crashed')
    hung = run.get('games hung')
    at, _ = first('no answer')
    if 'games hung' not in run and looked_into and at:
        hung = [n for n, s in sorted(halts.items(), key=lambda x: -x[1]) if s >= SILENT]
    if isinstance(hung, list) and hung:
        who, longest = str(hung[0]), max((halts[n] for n in hung if n in halts), default=None)
        return out('hang', f'{" and ".join(map(str, hung))} hung' + (f', silent for {longest:.0f} s' if longest else ''), who, at, longest)
    at, step = first('no ship')
    if at:
        return out('missed', f'step {at}, \u201c{str(step.get("what") or "")[:80]}\u201d, found no ship', step=at)
    return out('clean')


def of(folder):
    """None where there is no recording."""
    run = read(os.path.join(folder, 'run.json'))
    if not isinstance(run, dict):
        return None
    log = ''
    if run.get('server stopped'):
        try:
            with open(os.path.join(folder, 'server.log'), 'rb') as f:
                f.seek(max(0, os.path.getsize(f.name) - 2000))
                log = f.read().decode('utf-8', 'replace')
        except OSError:
            pass
    steps = read(os.path.join(folder, 'steps.json'))
    got = told(run, steps, os.path.exists(os.path.join(folder, 'hang.txt')), log)
    ours = run.get('server') == 'ours'
    return dict(got, asked=asked.of(run, steps), trusted=run.get('machine trusted'), machine=run.get('machine') or '', ours=ours,
                build=(str(run.get('openbc_build') or '').split() or [''])[0] if ours else '')


class Outcomes:
    """Of the flights of the last day, each recording read once."""

    def __init__(self, of=of):
        self.of, self.known = of, {}

    def look(self, flights, now=None):
        """flights: [(end, [folders], failed)]. -> ({folder: what of() says}, {kind: how many today, 'unread': n})."""
        now, left, tally = now or time.time(), AT_ONCE, dict.fromkeys((*KINDS, 'unread'), 0)
        flights = sorted((f for f in flights if now - f[0] < DAY), key=lambda f: -f[0])
        self.known = {d: self.known[d] for _, folders, _ in flights for d in folders if d in self.known}
        for end, folders, failed in flights:
            for d in folders:
                if d not in self.known and left:
                    left, got = left - 1, self.of(d)
                    if got or now - end > 3600:     # until then it may still be on its way here
                        self.known[d] = got
            got = next((self.known[d] for d in reversed(folders) if self.known.get(d)), None)
            kind = got['kind'] if got and not (failed and got['kind'] in ('clean', 'missed')) else 'broke' if failed else 'unread'
            tally[kind] += 1
        return self.known, tally
