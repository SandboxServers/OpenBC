"""The recordings on this PC: what each run.json says of its run. Reads the recordings,
never writes them; keeps what it read in a file of its own, since there are thousands."""
import json
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import stock_controls   # noqa: E402

READ = 2    # how a recording is read; what was kept of another way is read again
KEPT = ('scene', 'server', 'openbc_build', 'speed', 'other', 'began', 'no_draw', 'pilot', 'link', 'helper', 'client_scripts', 'within limit', 'capture', 'machine info', 'reference_build', 'client_build', 'menus', 'mod',
        'game start ms')
SHIP = re.compile(r'ship initialized: (\w+)')


# as runs.csv writes them -> the data folder
SHIPS = [("vor'cha", 'vorcha'), ('sovereign', 'sovereign'), ('galaxy', 'galaxy'), ('marauder', 'marauder'),
         ('warbird', 'warbird'), ('starbase', 'fedstarbase')]


def flown(folder):
    """The ships our server's log says flew, as the data folders name them; None if it
    does not say."""
    try:
        with open(os.path.join(folder, 'server.log'), encoding='utf-8', errors='replace') as f:
            found, starbase = set(), False     # by the line: a long run's log is gigabytes
            for line in f:
                found.update(m.lower() for m in SHIP.findall(line))
                starbase = starbase or 'Starbase at' in line
        if found and starbase:                  # the server's own ship, logged otherwise
            found.add('fedstarbase')
        return sorted(found) or None
    except OSError:
        return None


def names_in(text):
    """The recording names in a line of evidence: 'lab: fights-x/a-stock-client and
    -ours-client', or two names after one folder."""
    folder, stock, names = '', '', []
    for word in re.findall(r'[\w./-]*client(?![\w])', text):
        if '/' in word:
            folder, word = word.rsplit('/', 1)
        if word.startswith('-'):            # "... and -ours-client"
            word = re.sub(r'-(stock|ours).*', '', stock) + word
        stock = word
        names.append(f'{folder}/{word}' if folder else word)
    return names


class Recordings:
    def __init__(self, labs, state=None):
        self.labs = [os.path.abspath(x) for x in labs]
        self.cache = os.path.join(state, 'recordings.json') if state else None
        self.runs, self.folders = {}, {}
        self.scan()

    def scan(self):
        kept = {}
        if self.cache:
            try:
                with open(self.cache, encoding='utf-8') as f:
                    kept = json.load(f)
            except (OSError, ValueError):
                kept = {}
        tops = [(lab, e.path) for lab in self.labs if os.path.isdir(lab)
                for e in os.scandir(lab) if e.is_dir() and e.name.startswith('fights-')]
        for lab, top in tops:
            for folder, inner, files in os.walk(top):
                if 'run.json' not in files:
                    continue
                inner.clear()
                name = os.path.relpath(folder, lab).replace(os.sep, '/')
                if name in self.runs:
                    name = folder.replace(os.sep, '/')
                self.folders[name] = folder
                path = os.path.join(folder, 'run.json')
                try:
                    changed = os.path.getmtime(path)
                    if kept.get(name, {}).get('mtime') == changed and kept[name].get('read') == READ and all(k in kept[name] for k in (*KEPT, 'ships')):
                        self.runs[name] = kept[name]
                        continue
                    with open(path, encoding='utf-8') as f:
                        about = json.load(f)
                except (OSError, ValueError):
                    continue        # being written, or not ours to judge
                self.runs[name] = {'mtime': changed, 'read': READ, **{k: about.get(k) for k in KEPT},
                                   'ships': flown(folder) if about.get('server') == 'ours' else None}
        if self.cache:
            os.makedirs(os.path.dirname(self.cache), exist_ok=True)
            with open(self.cache + '.new', 'w', encoding='utf-8') as f:
                json.dump(self.runs, f)
            os.replace(self.cache + '.new', self.cache)
        # A modded run is evidence of nothing about the stock game.
        self.modded = {n: stock_controls.modded(r) for n, r in self.runs.items() if stock_controls.modded(r)}
        for name in self.modded:
            del self.runs[name]

    def path(self, name):
        """The folder of a recording."""
        return self.folders.get(name)

    def all_labels(self):
        return sorted({r['openbc_build'] for r in self.runs.values() if r['openbc_build']})

    def named(self, row):
        """The recordings a line of runs.csv names."""
        return [self.runs[n] for n in names_in(row.get('evidence', '')) if n in self.runs]

    def ships(self, row):
        """The ships flown: from the recordings a line names, else from its ships column;
        None if neither says."""
        found = set()
        for run in self.named(row):
            found.update(run.get('ships') or ())
        logged, found = found, set()
        parts = [p for p in re.split(r',|;| and | then ', row.get('ships', '')) if p.strip()]
        for part in parts:
            known = [folder for word, folder in SHIPS if word in part.lower()]
            if not known:
                return logged or None       # something is flown that is not named here
            found.update(known)
        return logged | found or None       # a log can lack a ship the line names

    def bot(self, row):
        """True if a bot had the other seat in a recording the line names."""
        return any(run.get('other') == 'bot' for run in self.named(row))

    def labels(self, row):
        """The build labels of the recordings a line of runs.csv names."""
        return {run['openbc_build'] for run in self.named(row) if run.get('openbc_build')}
