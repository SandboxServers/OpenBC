"""What a scene asked for, and whether it happened in this flight.

A scene names the events that must happen at its steps (tools/scenes.py), and the lab's own judge knows how to tell
whether one did (happened() in tools/stock_controls.py). Both are used here as they are, on one flight by itself.
A run.json that has a list "asked" of its own, {what, wanted, happened, met, step}, is taken at its word instead."""
import re
import time

from .battle import FACES

WORDS = {'hull falls': '{}\u2019s hull is damaged', 'hull holds': '{}\u2019s hull isn\u2019t damaged', 'here': '{} is in the game', 'gone': '{} has left the game',
         'new ship': '{} gets a new ship', 'alive': '{} is alive', 'moves': '{} moves', 'points rise': '{} gets points', 'points fall': '{} loses points'}
HAPPENED = {True: 'yes', False: 'no', None: 'can\u2019t be told'}
SCENES = {'at': 0, 'all': {}}


def words(event):
    """An event of a scene as a person would say it."""
    name, _, what = event.partition(' ')
    part = what.split()
    if name == 'round':
        return 'the round ends' if what == 'over' else 'the round goes on'
    if what in WORDS:
        return WORDS[what].format(name)
    if part[0] == 'shield' and len(part) == 3 and part[1] in '012345':
        return f'{name}\u2019s {FACES[int(part[1])]} shield ' + ('is hit' if part[2] == 'falls' else 'isn\u2019t hit')
    if part[0] in ('kills', 'deaths') and len(part) == 2:
        n = part[1].lstrip('+')
        return {('kills', '1'): f'{name} gets a kill', ('deaths', '1'): f'{name} is destroyed'}.get((part[0], n), f'{name}: {part[0]} {part[1]}')
    if part[0] in ('hears', 'misses') and len(part) == 2:
        return f'{name}\u2019s game ' + ('gets' if part[0] == 'hears' else 'doesn\u2019t get') + f' message {part[1]}'
    key, _, value = what.partition('=')
    if key in ('phasers', 'tractor') and re.fullmatch('[0-9]+/[01]', value):      # power or mode, and whether it fires
        return f'{name}\u2019s ' + {'phasers': 'phasers are ', 'tractor': 'tractor beam is '}[key] + ('on' if value[-1] == '1' else 'off')
    return f'{name} targets {value}' if key == 'target' else f'{name}\u2019s setting \u201c{key}\u201d is {value}'


def scene_of(name, now=None):
    """The very version that was flown, or None: without it nobody can say what was asked."""
    import scenes   # the lab's, in tools/; here, since the page for everybody has no recordings and goes without it
    now = now or time.time()
    found = lambda: next((v for v in SCENES['all'].get(name.partition(' ')[0], []) if scenes.name_of(name.partition(' ')[0], v) == name), None)
    got = found()
    if not got and now - SCENES['at'] > 600:        # a scene may be newer than this program's start
        SCENES.update(at=now, all=scenes.read()[0])
        got = found()
    return got


def judged(scene, steps, judge):
    """[{what, met, step}] in the scene's order. judge: the lab's stock_controls."""
    rules, out = scene['steps'], []
    steps = judge.sound(steps[:len(rules)], scene)
    there = list(judge.present(scene, steps=steps))
    for i, rule in enumerate(rules):
        for event in rule.get('events', ()):
            if i >= len(steps):                     # it ended before
                out.append({'what': words(event), 'met': False, 'step': i + 1})
                continue
            lacking, said = judge.missing(rules, there, [steps], i), []
            for side in judge.SCREENS:
                s, needs = steps[i].get(side), judge.needed(event, side)
                if not s:
                    continue
                if any((side, n, f) in lacking for n, f, _ in needs) or needs and s['state'] == 'round over':
                    said.append(None)
                else:
                    said.append(bool(judge.happened(event, steps[i - 1].get(side) if i else None, s, side)))
            out.append({'what': words(event), 'met': False if False in said else True if True in said else None, 'step': i + 1})
    return out


def of(run, steps):
    """{of, met, unmet: [{what, wanted, happened, step}], unknown}, or None where nobody said what was asked."""
    own = run.get('asked')
    if isinstance(own, list) and own and all(isinstance(x, dict) and x.get('what') for x in own):
        rows = own
    else:
        try:
            import stock_controls
            scene = scene_of(str(run.get('scene') or ''))
            rows = judged(scene, steps, stock_controls) if scene and isinstance(steps, list) and steps else []
        except Exception:                           # a recording the judge can't read says nothing
            return None
    if not rows:
        return None
    return {'scene': str(run.get('scene') or '').partition(' ')[0], 'of': len(rows), 'met': sum(x.get('met') is True for x in rows), 'unknown': sum(x.get('met') is None for x in rows),
            'unmet': [{'what': str(x['what'])[:120], 'wanted': str(x.get('wanted') or '')[:60], 'happened': str(x.get('happened') or HAPPENED[False])[:60], 'step': x.get('step')}
                      for x in rows if x.get('met') is False][:8]}


def table(flights):
    """What did not happen everywhere, by scene and event: [{scene, what, wanted, step, modded, ours, original}], ours and
    original each [flights in which it did not happen, flights of that scene], the most frequent first. flights:
    [(what of() says, whether on our server, whether modded)]."""
    flown, out = {}, {}
    for a, ours, modded in flights:
        side = 'ours' if ours else 'original'
        flown[a['scene'], side] = flown.get((a['scene'], side), 0) + 1
        for u in a['unmet']:
            row = out.setdefault((a['scene'], u['what'], u['step']), {'scene': a['scene'], 'what': u['what'], 'wanted': u['wanted'], 'step': u['step'], 'modded': modded, 'ours': [0, 0], 'original': [0, 0]})
            row[side][0] += 1
    for row in out.values():
        for side in ('ours', 'original'):
            row[side][1] = flown.get((row['scene'], side), 0)
    return sorted(out.values(), key=lambda r: (-r['ours'][0] - r['original'][0], r['scene'], r['step'] or 0))
