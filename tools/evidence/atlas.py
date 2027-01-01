"""What has been tried on both servers, on one, and never: ships, weapons, maps, modes,
numbers of players, links. From the scene each recording names (scenes.json of every
branch, since a scene may not be merged yet). Long sessions without a run.json are not
counted."""
import collections
import json
import os
import re

import scenes

FIRED = [('phasers', re.compile(r'\bphasers\b|fire primary 1')),
         ('torpedoes', re.compile(r'\btorpedoes\b|fire secondary 1')),
         ('pulse weapons', re.compile(r'\bpulse\b|fire tertiary 1')),
         ('all weapons', re.compile(r'\battack\b'))]


def own_files(git, ref):
    """{scene name: blob} of the scenes with a file of their own at a commit."""
    out = git.run('ls-tree', ref, 'docs/validation/scenes/').decode()
    return {line.partition('\t')[2].rsplit('/', 1)[1][:-len('.json')]: line.split()[2]
            for line in out.splitlines() if line.endswith('.json')}


def scenes_at(git, ref):
    """{scene name: versions} at a commit: scenes.json and the files beside it."""
    found = json.loads(git.run('show', f'{ref}:docs/validation/scenes.json'))
    own = own_files(git, ref)
    texts = git.read(set(own.values())) if own else {}
    for name, blob in own.items():
        found.setdefault(name, json.loads(texts[blob]))
    return found


def all_scenes(git):
    """{version name: version} of every branch's scenes."""
    found = {}
    refs = git.run('for-each-ref', '--format=%(objectname)', 'refs/heads', 'refs/remotes').decode().split()
    blobs, own = set(), set()
    for ref in set(refs):
        own.update(own_files(git, ref).items())
        try:
            blobs.add(git.run('rev-parse', f'{ref}:docs/validation/scenes.json').decode().strip())
        except Exception:       # noqa: BLE001, a branch from before there were scenes
            pass
    files = [pair for text in git.read(blobs).values() for pair in json.loads(text).items()]
    texts = git.read({blob for _, blob in own}) if own else {}
    files += [(name, json.loads(texts[blob])) for name, blob in own]
    for name, versions in files:
        for version in versions:
            found[scenes.name_of(name, version)] = version
    return found


def shooter(do):
    """Which seat fires with a step's action."""
    if do.startswith('order '):
        return do.split()[1]
    return 'Beta' if do.startswith('beta ') else 'Gamma' if do.startswith('gamma ') else 'Alpha'


def of_scene(version, species):
    """{dimension: values} a run of a scene tries."""
    setup = version.get('setup', {})
    seats = {n: setup[n] for n in ('Alpha', 'Beta', 'Gamma') if isinstance(setup.get(n), dict)}
    named = lambda n: species.get(n, f"species {n}")
    ship = {n: named(s.get('ship')) for n, s in seats.items()}
    flown, fired, crowd = set(ship.values()), set(), 0
    for step in version['steps']:
        change = step['do'].split()
        if change[0] == 'crowd':        # crowd COUNT SECONDS [SHIP ...]: that many bots more
            crowd += int(change[1])
            kind = change[3] if len(change) > 3 else 'galaxy'
            flown.add(next((x for x in species.values() if x.lower().replace("'", '') == kind), kind))
        if change[0] == 'ship' and len(change) == 3:     # "ship Beta 2": another ship from here on
            ship[change[1]] = named(int(change[2]))
            flown.add(ship[change[1]])
            continue
        who = shooter(step['do'])
        for weapon, pattern in FIRED:
            if who in ship and pattern.search(step['do']):
                fired.add(f'{ship[who]}: {weapon}')
    return {'ship': flown, 'weapon fired': fired,
            'map': {str(setup['map'])} if 'map' in setup else set(),
            'mode': {setup['mission']} if 'mission' in setup else set(),
            'players': {str(len(seats) + crowd)} if seats else set()}


def universe(git, ref):
    """({species id: ship}, {dimension: every value the game has, as far as data says})."""
    tree = git.tree(ref)
    ships = git.read(b for p, b in tree.items() if re.match(r'data/[^/]+/ships/[^/]+/ship\.json$', p))
    species = {d['species_id']: d['name'] for d in (json.loads(t) for t in ships.values())}
    maps = sorted(re.findall(r'data/[^/]+/maps/system-(\d+)\.json', '\n'.join(tree)), key=int)
    return species, {'ship': set(species.values()), 'weapon fired': set(), 'map': set(maps),
                     'mode': {'Mission1', 'Mission2', 'Mission3', 'Mission5'},
                     'players': {str(n) for n in range(1, 17)}, 'link': {'clean', 'delayed or lossy'}}


def checks_nothing(defined):
    """Scenes (latest version each) no step of which looks at anything or expects an event."""
    return sorted(n for n, versions in defined.items()
                  if not any(step.get('look') or step.get('events') for step in versions[-1]['steps']))


def unread_words(defined, grader):
    """[(scene, action, word)] of look words the grader's text never asks about."""
    return sorted({(n, step['do'], word) for n, versions in defined.items() for step in versions[-1]['steps']
                   for word in str(step.get('look', '')).split()
                   if f'"{word}" in look' not in grader and f"'{word}' in look" not in grader})


def blind(git, ref, out):
    """What a match would not see, the most visible to a player first: one list of what was
    never tried (from the atlas) and what the grader does not read (flight forensics read
    it from the grader and the scenes on 2026-12-28; the counts are taken from the files)."""
    defined = scenes_at(git, ref)
    grader = git.run('show', f'{ref}:tools/stock_controls.py').decode('utf-8', 'replace')
    rows = {d['dimension']: d['rows'] for d in out}
    never = [r['value'] for r in rows['ship'] if not r['stock'] and not r['ours']
             and r['value'] != 'FedStarbase']     # nobody flies the starbase: it is not on the ship menu
    most = max((int(r['value']) for r in rows['players'] if r['stock'] or r['ours']), default=0)
    nothing, words = checks_nothing(defined), unread_words(defined, grader)
    found = []
    if never:
        found.append((f'Ships a player can pick that were never in a lab scene: {len(never)}', ', '.join(never)))
    if most < 16:
        found.append((f'No scene has had more than {most} players, of 16', 'Long sessions are not counted here.'))
    found.append(('Nothing seen or heard is compared', 'Beams, torpedoes in flight, explosions, hit effects, sounds, the HUD.'))
    found.append(('Damage to single systems is never held against the original',
                  'Only hull and the six shields are read. The recordings hold every system once a second; '
                  'flight forensics is adding it to the grader (branch fix/grader-systems).'))
    if nothing:
        found.append((f'{len(nothing)} of {len(defined)} scenes check only where ships are',
                      'Wrong damage, score or a lost ship passes there; the values are recorded but not read: '
                      + ', '.join(nothing)))
    found.append(('Facing and speed are never compared', 'Position is.'))
    found.append(('Timing inside a step is not seen',
                  'A step reads at its end: a death or repair that is early or late within it passes.'))
    for scene, do, word in words:
        found.append((f"Scene {scene} asks to look at '{word}', which the grader does not read", f"step '{do}'"))
    return [{'what': what, 'detail': detail} for what, detail in found]


def atlas(git, ref, recorded):
    species, known = universe(git, ref)
    defined = all_scenes(git)
    count = {d: collections.defaultdict(lambda: {'stock': 0, 'ours': 0}) for d in known}
    unread = 0
    for run in recorded.runs.values():
        version = defined.get(run['scene'])
        if not version or run['server'] not in ('stock', 'ours'):
            unread += 1
            continue
        tried = of_scene(version, species)
        tried['link'] = {'delayed or lossy' if run['link'] else 'clean'}
        for dimension, values in tried.items():
            for value in values:
                count[dimension][value][run['server']] += 1
    out = []
    for dimension, values in known.items():
        rows = [{'value': v, **count[dimension].get(v, {'stock': 0, 'ours': 0})}
                for v in sorted(values | set(count[dimension]), key=lambda v: (len(v), v) if v.isdigit() else (0, v))]
        out.append({'dimension': dimension, 'rows': rows,
                    'both': sum(bool(r['stock'] and r['ours']) for r in rows),
                    'one': sum(bool(r['stock']) != bool(r['ours']) for r in rows),
                    'never': sum(not r['stock'] and not r['ours'] for r in rows),
                    'open': dimension == 'weapon fired'})    # the whole is not known: only what was tried is listed
    return {'dimensions': out, 'blind': blind(git, ref, out), 'recordings': len(recorded.runs), 'not read': unread}
