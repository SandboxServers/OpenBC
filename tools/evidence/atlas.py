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


def all_scenes(git):
    """{version name: version} of every branch's scenes.json."""
    found = {}
    refs = git.run('for-each-ref', '--format=%(objectname)', 'refs/heads', 'refs/remotes').decode().split()
    blobs = set()
    for ref in set(refs):
        try:
            blobs.add(git.run('rev-parse', f'{ref}:docs/validation/scenes.json').decode().strip())
        except Exception:       # noqa: BLE001, a branch from before there were scenes
            pass
    for text in git.read(blobs).values():
        for name, versions in json.loads(text).items():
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
    ship = {n: species.get(s.get('ship'), f"species {s.get('ship')}") for n, s in seats.items()}
    fired = set()
    for step in version['steps']:
        who = shooter(step['do'])
        for weapon, pattern in FIRED:
            if who in ship and pattern.search(step['do']):
                fired.add(f'{ship[who]}: {weapon}')
    return {'ship': set(ship.values()), 'weapon fired': fired,
            'map': {str(setup['map'])} if 'map' in setup else set(),
            'mode': {setup['mission']} if 'mission' in setup else set(),
            'players': {str(len(seats))} if seats else set()}


def universe(git, ref):
    """({species id: ship}, {dimension: every value the game has, as far as data says})."""
    tree = git.tree(ref)
    ships = git.read(b for p, b in tree.items() if re.match(r'data/[^/]+/ships/[^/]+/ship\.json$', p))
    species = {d['species_id']: d['name'] for d in (json.loads(t) for t in ships.values())}
    maps = sorted(re.findall(r'data/[^/]+/maps/system-(\d+)\.json', '\n'.join(tree)), key=int)
    return species, {'ship': set(species.values()), 'weapon fired': set(), 'map': set(maps),
                     'mode': {'Mission1', 'Mission2', 'Mission3', 'Mission5'},
                     'players': {str(n) for n in range(1, 17)}, 'link': {'clean', 'delayed or lossy'}}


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
    return {'dimensions': out, 'recordings': len(recorded.runs), 'not read': unread}
