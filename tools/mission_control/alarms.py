"""What a person has to know about now. Few and meaningful: each says what is wrong, since
when and what can be done. Three kinds, loudest first:
  you     only the owner can move it on
  broken  something is not doing what it should
  watch   not wrong yet, worth a look
Pure functions of the snapshot, so that each has a test with the thing taken away."""
import datetime
import re
import time

STUCK = 6 * 3600         # seconds without a change after which an open pull request is told
BUILD_OLD = 12 * 3600     # seconds a server change may be in main before the campaigns should fly it
ORDER = {'you': 0, 'broken': 1, 'watch': 2}


def ago(seconds):
    s = max(0, int(seconds))
    if s < 90:
        return f'{s} s'
    if s < 5400:
        return f'{s // 60} min'
    if s < 48 * 3600:
        return f'{s / 3600:.1f} h'
    return f'{s // 86400} days'


def alarm(kind, key, title, detail='', since=0, view=''):
    return {'kind': kind, 'key': key, 'title': title, 'detail': detail, 'since': since, 'view': view}


def of_sources(snap, now):
    for name, s in snap.get('sources', {}).items():
        if s.get('error'):
            yield alarm('broken', f'source:{name}', f'Cannot read {s.get("label", name)}', s['error'],
                        s.get('at', 0), 'system')
        elif s.get('at') and now - s['at'] > s.get('stale', 120):
            yield alarm('broken', f'source:{name}', f'{s.get("label", name).capitalize()} is stale',
                        f'last read {ago(now - s["at"])} ago', s['at'], 'system')


def of_decisions(snap, now):
    d = snap.get('decisions') or {}
    for row in d.get('open', []):
        if not row.get('note'):
            yield alarm('you', f'decision:{row.get("id")}', f'Decide {row.get("id")}: {row.get("question", "")}',
                        f'{row.get("options", "")} \u00b7 recommended: {row.get("recommendation", "")}', 0, 'decide')


def of_sessions(snap, now):
    for s in snap.get('sessions') or []:
        who = s['short']
        if s['status'] == 'ended':
            yield alarm('watch', f'ended:{s["name"]}', f'{who} has ended', 'its session is no longer running',
                        s['last'], 'sessions')
            continue
        if s.get('ask'):
            yield alarm('you', f'ask:{s["name"]}', f'{who} asks you a question', s['ask']['text'],
                        s['ask']['at'], 'sessions')
        elif s['status'] == 'waiting':
            yield alarm('you', f'wait:{s["name"]}', f'{who} waits for you at the keyboard',
                        s.get('waiting_on') or 'a permission or an answer', s['status_since'], 'sessions')
        quiet = now - s['last'] if s['last'] else 0
        # A busy session that writes nothing for a long time hangs, or sits in one long command.
        if s['status'] == 'busy' and quiet > 1500 and not s.get('agents'):
            yield alarm('broken', f'silent:{s["name"]}', f'{who} is busy but silent for {ago(quiet)}',
                        (s.get('doing') or {}).get('text', ''), s['last'], 'sessions')
        elif s['status'] == 'idle' and quiet > 3600:
            yield alarm('watch', f'idle:{s["name"]}', f'{who} has been idle for {ago(quiet)}',
                        ((s.get('file') or {}).get('waiting_for')) or (s.get('said') or {}).get('text', ''),
                        s['last'], 'sessions')


def standstill(snap, now):
    """For how long the scheduler has written no status, 0 while it does: it writes one every few seconds."""
    written = (snap.get('farm') or {}).get('written')
    return now - written if written and now - written > 120 else 0


def off(m):
    """Whether a machine is off on purpose: paused by hand, lent to no one, and nothing of ours still flies there.
    Its silence is no fault then. (app.js says the same.)"""
    held = m.get('by_hand')
    return bool(held and not held.get('only') and not m.get('flying') and not m['campaign']['live'])


def of_machines(snap, now):
    farm = snap.get('farm')
    if not farm:
        return

    def error():
        said = farm.get('refused')
        return f'; its last error: {said["said"]}' if said and now - said['at'] < 300 else ''
    old = standstill(snap, now)
    if old:                     # flights may go on: only what is told of them has stopped
        yield alarm('broken', 'scheduler', 'The figures of the test machines stand still',
                    f'the scheduler last wrote them {ago(old)} ago; it has stopped or cannot write{error()}', farm['written'], 'fleet')
        return                  # what it says of the machines is as old
    room = farm.get('room') or {}
    if room.get('state') == 'stop':
        yield alarm('broken', 'farm:room', 'No test flight starts: the drive for the recordings is full',
                    f'{room.get("free gb")} GB free', 0, 'fleet')
    silent = [now - m['heard'] for m in farm['machines'] if not off(m)]
    hush = len(silent) > 1 and min(silent) > 120                # all at once: that is the scheduler, not the machines
    if hush:
        yield alarm('broken', 'handsout', 'The scheduler hands out nothing',
                    f'it runs, but no machine has had an answer for {ago(min(silent))}{error()}', now - min(silent), 'fleet')
    for m in farm['machines']:
        name = m['name']
        if hush:
            continue
        if off(m):                  # the fleet view says so; told here only where work waits for it
            only = [(s['jobs'], re.match('only (.+?) could take it', s['why'])) for s in farm.get('stuck') or []]
            n = sum(jobs for jobs, said in only if said and name in said[1].split(', '))
            if n:
                yield alarm('watch', f'paused:{name}', f'{n} waiting flight{"" if n == 1 else "s"} could go to {name}, which is off on purpose',
                            m['by_hand'].get('why', ''), m['by_hand'].get('since', 0), 'fleet')
            continue
        if now - m['heard'] > 180:
            yield alarm('broken', f'lost:{name}', f'{name} is not heard from',
                        f'last word {ago(now - m["heard"])} ago', m['heard'], 'fleet')
            continue
        if m.get('paused') and not m.get('by_hand'):
            yield alarm('watch', f'paused:{name}', f'{name} takes no new work', m['paused'], 0, 'fleet')
        if m.get('disk_gb') is not None and m['disk_gb'] < 15:
            yield alarm('broken', f'disk:{name}', f'{name} has {m["disk_gb"]:.0f} GB free', 'recordings need room',
                        0, 'fleet')
        n = m['done_hour'] + m['failed_hour']
        if n >= 4 and m['failed_hour'] * 2 > n:
            yield alarm('broken', f'failing:{name}', f'Most fights on {name} fail',
                        f'{m["failed_hour"]} of {n} in the last hour', 0, 'fleet')
        c = m['campaign']
        if c['on'] and not c['live'] and not m.get('by_hand'):      # a lent one flies what it was lent for
            last = c.get('last') or {}
            if not last or now - last['ended'] > 900:
                yield alarm('broken', f'campaign:{name}', f'{name} should run a campaign session and does not',
                            last.get('note', ''), last.get('ended', 0), 'campaign')


def of_campaign_build(snap, now):
    b = snap.get('campaign_build') or {}
    if b.get('on') and b.get('missing') and now - b['since'] > BUILD_OLD:
        yield alarm('watch', 'old-build', f'The campaigns fly an old build: {b["missing"]} server change{"" if b["missing"] == 1 else "s"} of main not in it',
                    f'{b["name"]}; the first of them came in {ago(now - b["since"])} ago', b['since'], 'campaign')


def of_flights(snap, now):
    f = snap.get('flights')
    if not f:
        return
    # When the farm's figures stand still its flights may have landed long ago, and nobody was told.
    old = standstill(snap, now)
    queues = [q for q in f['queues'] if not (old and q.get('where') == 'farm')]
    for q in queues:
        for j in q['jobs']:
            if j['state'] == 'run' and j['elapsed'] > j['limit']:
                yield alarm('broken', f'stuck:{j["name"]}', f'Flight {j["name"]} runs far too long',
                            f'{ago(j["elapsed"])}, ' + (f'planned for at most {ago(j["asked"])}' if j['asked'] else f'usually {ago(j["typical"])}'), now - j['elapsed'], 'tests')
            if j['state'] == 'late':
                yield alarm('broken', f'stuck:{j["name"]}', f'Flight {j["name"]} should be over long ago',
                            f'given out {ago(j["elapsed"])} ago. Its game hangs, or its recording is stuck on the way: the machine does not say which', now - j['elapsed'], 'tests')
            if j['state'] == 'home' and j['stuck']:
                yield alarm('watch', f'home:{j["name"]}', f'The recording of {j["name"]} is stuck on its way',
                            'the flight itself has ended' + ('' if j['here'] is None else f' {ago(j["here"])} ago or more'), now - (j['here'] or 0), 'tests')
    running = [j for q in queues for j in q['jobs'] if j['state'] in ('run', 'late') and j['elapsed'] > max(1200, j['asked'])]
    newest = max((r['end'] for r in f['recent']), default=0)
    if running and newest and now - newest > 1200:
        yield alarm('watch', 'nothing-ends', f'No flight {"is known to have" if old else "has"} ended for {ago(now - newest)}',
                    'while some have been flying longer than that', newest, 'tests')
    recent = [r for r in f['recent'] if now - r['end'] < 1800]
    bad = [r for r in recent if r['bad']]
    if len(bad) >= 4 and len(bad) * 3 > len(recent):
        yield alarm('broken', 'many-bad', f'{len(bad)} of the last {len(recent)} flights broke',
                    ', '.join(r['name'] for r in bad[:4]), min(r['end'] for r in bad), 'tests')
    old = [p for p in f['loose'] if now - p['since'] > 3 * 3600 and p['lab'] and not p.get('session')]
    if old:
        yield alarm('watch', 'orphans', f'{len(old)} game processes belong to nobody',
                    ', '.join(f'{p["name"]} lab {p["lab"]}' for p in old[:4]), min(p['since'] for p in old), 'tests')


def of_host(snap, now):
    h = snap.get('host') or {}
    for d in h.get('disks', []):
        if d['free_gb'] is not None and d['free_gb'] < 100:
            yield alarm('broken', f'disk:this:{d["name"]}', f'This PC: {d["free_gb"]:.0f} GB free on {d["name"]}',
                        'the campaign stops below 100 GB', 0, 'system')
    if h.get('memory_free_gb') is not None and h['memory_free_gb'] < 4:
        yield alarm('broken', 'memory', f'This PC has {h["memory_free_gb"]:.1f} GB of memory free',
                    'fights may not load', 0, 'system')


def of_telemetry(snap, now):
    t = snap.get('telemetry')
    if not t:
        return
    if t['full']:
        yield alarm('broken', 'telemetry:stopped', 'The telemetry store takes no more rows',
                    'flights run on, but what they tell is lost', 0, 'fleet')
    elif t['over_cap']:
        yield alarm('broken', 'telemetry:cap', 'The telemetry store is over its ceiling',
                    'and has no old detail left to drop', 0, 'telemetry')
    elif t['hours_left'] is not None and t['hours_left'] < 24:
        yield alarm('broken', 'telemetry:room', f'The telemetry store is full in {t["hours_left"]:.0f} hours',
                    'at the pace of the last six hours', 0, 'telemetry')
    elif t['cap_bytes'] and t['ours_bytes'] > 0.9 * t['cap_bytes']:
        yield alarm('watch', 'telemetry:full', f'The telemetry store is {100 * t["ours_bytes"] / t["cap_bytes"]:.0f} % full',
                    'at the ceiling it stops taking rows', 0, 'fleet')


def of_sending(snap, now):
    t = snap.get('sending') or {}
    if t.get('damaged'):
        yield alarm('broken', 'sending:kept', f'{t["damaged"]} of {t["kept"]} kept flights have lost rows in the store',
                    'they were kept as evidence', 0, 'telemetry')
    if t and t.get('kept', 0) is None:
        yield alarm('watch', 'sending:kept', 'Not known whether the flights kept as evidence are still whole',
                    'the store could not answer that question', 0, 'telemetry')
    elif t.get('kept') and now - t['checked'] > 3600:
        yield alarm('watch', 'sending:unchecked', 'The flights kept as evidence are no longer checked',
                    f'last counted {ago(now - t["checked"])} ago', t['checked'], 'telemetry')
    senders = t.get('watch', [])
    silent = [p for p in senders if p['state'] == 'silent' and now - p['last'] < 3600]
    if silent:
        yield alarm('watch', 'sending:silent', f'{len(silent)} programs stopped sending without an end',
                    ', '.join(sorted({p['run'] for p in silent})[:3]), min(p['last'] for p in silent), 'telemetry')
    losing = [x for x in t.get('lost', []) if x['heard'] and now - x['heard'] < 3600 and (x['share'] or 0) > 0.05]    # less may be on its way
    if losing:
        runs = sorted({x['run'] for x in losing})
        yield alarm('watch', 'sending:lost', f'Telemetry of {len(runs)} flight{"s" if len(runs) > 1 else ""} of the last hour is not all in the store',
                    f'up to {100 * max(x["share"] for x in losing):.0f} % of the rows wait in a file or are lost: ' + ', '.join(runs[:3]), 0, 'telemetry')
    ahead = [p for p in senders if p['state'] == 'clock']
    if ahead:
        yield alarm('watch', 'sending:clock', f'A clock runs {ago(max(p["ahead"] for p in ahead))} ahead of the store',
                    ', '.join(sorted({p['run'] for p in ahead})[:3]) + ': its times cannot be set beside the others', 0, 'telemetry')
    full = [p for p in senders if p['state'] == 'sending' and p['buffer'] > 0.8]
    if full:
        yield alarm('watch', 'sending:buffer', f'{len(full)} programs are about to lose telemetry',
                    'their buffers are over 80 % full', 0, 'telemetry')


def moved(p):
    """When a pull request last changed; 0 where that is not known."""
    try:
        return datetime.datetime.fromisoformat(p['updated'].replace('Z', '+00:00')).timestamp()
    except (KeyError, AttributeError, ValueError):
        return 0


def of_code(snap, now):
    for p in (snap.get('pulls') or {}).get('pulls', []):
        at = moved(p)
        # One that lies for weeks is put aside, not stuck.
        if p['state'] == 'open' and at and STUCK < now - at < 14 * 86400:
            held = p.get('holds_up') or []
            yield alarm('watch', f'stuck-pr:{p["number"]}', f'PR #{p["number"]} has not moved for {ago(now - at)}',
                        '; '.join([*p.get('waits', []), *([f'holds up {", ".join(f"#{n}" for n in held)}'] if held else [])]), at, 'code')
    for p in (snap.get('pulls') or {}).get('pulls', []):
        if p['state'] == 'open' and p['failed'] and not p['draft']:
            yield alarm('broken', f'pr:{p["number"]}', f'PR #{p["number"]} has a failed build',
                        ', '.join(p['failed'][:3]), 0, 'code')
    for c in (snap.get('main') or {}).get('commits', [])[:1]:
        failed = [x['name'] for x in c['checks'] or () if x['state'] in ('failure', 'timed_out', 'cancelled')]
        if failed:
            yield alarm('broken', f'main:{c["sha"]}', f'main is broken at {c["sha"]}',
                        ', '.join(failed[:3]), c['at'], 'builds')
    met = [c for c in (snap.get('clashes') or {}).get('pairs', []) if c['live']]
    count = ((snap.get('clashes') or {}).get('count') or {}).get('live', len(met))
    if count > 5:                   # so many are one matter, and a list of them hides everything else
        stuck = sum(bool(c['stuck']) for c in met)
        yield alarm('watch', 'clash:many', f'{count} pairs of branches in work change the same functions',
                    f'git cannot merge {stuck} of those it has tried by itself' if stuck else '', 0, 'code')
    else:
        for c in met:
            a, b = c['branches']
            names = [f['name'] for f in c['functions']]
            yield alarm('watch', f'clash:{a}:{b}', f'{a} and {b} change the same '
                        + ('function' if len(names) == 1 else f'{len(names)} functions'),
                        ', '.join(names[:4]) + (' and more' if len(names) > 4 else ''), 0, 'code')
    lanes = snap.get('lanes') or {}
    for h in lanes.get('held', []):
        if h['who'] and now - h['since'] > 2400:
            yield alarm('broken', f'lane:{h["lane"]}', f'Build lane held by {h["who"]} for {ago(now - h["since"])}',
                        'others wait; a build takes a few minutes', h['since'], 'code')
    c = snap.get('campaign') or {}
    if c and not c.get('alive') and not c.get('held') and c.get('at'):
        yield alarm('broken', 'pairs', 'The pairs campaign on this PC is not running',
                    c.get('stopped') or f'last pair {ago(now - c["at"])} ago', c['at'], 'campaign')


def look(snap, now=None):
    now = now or time.time()
    out = []
    for part in (of_sources, of_decisions, of_sessions, of_machines, of_campaign_build, of_flights, of_host, of_telemetry, of_sending, of_code):
        try:
            out.extend(part(snap, now))
        except Exception as e:          # one part wrong must not silence the others
            out.append(alarm('broken', f'alarm:{part.__name__}', 'A check of this page fails',
                             f'{part.__name__}: {e!r}', now, 'system'))
    return sorted(out, key=lambda a: (ORDER[a['kind']], -(a['since'] or 0)))
