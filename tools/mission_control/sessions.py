"""The Claude sessions of this project: which run, what each does, what it last said and
what it has used. Read only, from Claude Code's own session files and transcripts. A new
session appears by itself."""
import datetime
import glob
import json
import os
import re
import time

from . import builds, procs

WANTED = ('"type":"assistant"', '"type":"user"')


def when(stamp):
    try:
        return datetime.datetime.fromisoformat(stamp.replace('Z', '+00:00')).timestamp()
    except (AttributeError, ValueError):
        return 0.0


def short(text, n=400):
    text = ' '.join(str(text).split())
    return text if len(text) <= n else text[:n - 1] + '\u2026'


class Transcript:
    """One transcript, read once and then only what is added to it."""

    def __init__(self, path):
        self.path, self.pos = path, 0
        self.usage = {}                     # message id -> (time, in, out, cache read, cache written)
        self.said = self.report = self.prompt = self.doing = None
        self.asks = {}                      # open questions: tool use id -> (time, text)
        self.commands = {}                  # tool use id -> a command that runs the check script
        self.checks = []                    # what those runs said
        self.model = ''
        self.last = 0.0

    def read(self):
        size = os.path.getsize(self.path)
        if size < self.pos:                 # rewritten: from the start again
            self.__init__(self.path)
        if size == self.pos:
            return
        with open(self.path, 'rb') as f:
            f.seek(self.pos)
            for raw in f:
                if not raw.endswith(b'\n'):
                    break                   # half a line: next time
                self.pos += len(raw)
                line = raw.decode('utf-8', 'replace')
                if any(w in line for w in WANTED):
                    try:
                        self.take(json.loads(line))
                    except (ValueError, KeyError, TypeError, AttributeError):
                        pass

    def take(self, d):
        kind, at = d.get('type'), when(d.get('timestamp'))
        if kind not in ('assistant', 'user'):
            return
        m = d.get('message') or {}
        content = m.get('content')
        self.last = max(self.last, at)
        side = d.get('isSidechain')
        for b in content if isinstance(content, list) else ():
            if not isinstance(b, dict):
                continue
            if b.get('type') == 'tool_use' and 'check.sh' in str((b.get('input') or {}).get('command', '')):
                self.commands[b['id']] = str(b['input']['command'])
            elif b.get('type') == 'tool_result':
                got = b.get('content')
                if isinstance(got, list):
                    got = '\n'.join(x.get('text', '') for x in got if isinstance(x, dict))
                result = builds.check_result(str(got or ''), self.commands.get(b.get('tool_use_id'), ''))
                if result:
                    self.checks = (self.checks + [dict(result, at=at)])[-40:]
        if kind == 'assistant':
            u = m.get('usage')
            if u:
                self.usage[m.get('id') or d.get('uuid')] = (
                    at, u.get('input_tokens', 0), u.get('output_tokens', 0),
                    u.get('cache_read_input_tokens', 0), u.get('cache_creation_input_tokens', 0))
            if side:
                return
            self.model = m.get('model') or self.model
            for b in content if isinstance(content, list) else ():
                if b.get('type') == 'text' and b['text'].strip():
                    self.said = {'at': at, 'text': short(b['text'], 900)}
                elif b.get('type') == 'tool_use':
                    name, inp = b.get('name', ''), b.get('input') or {}
                    if name == 'AskUserQuestion':
                        qs = inp.get('questions') or [{}]
                        self.asks[b['id']] = (at, short(' / '.join(q.get('question', '') for q in qs), 600))
                    elif name == 'SendMessage':
                        self.report = {'at': at, 'to': str(inp.get('to', '')),
                                       'text': short(inp.get('message', ''), 900)}
                        self.doing = {'at': at, 'text': 'messaging ' + str(inp.get('to', ''))}
                    else:
                        text = inp.get('description') or inp.get('file_path') or inp.get('pattern') \
                            or inp.get('skill') or ''
                        if name in ('Read', 'Edit', 'Write'):
                            text = f'{name.lower()} {os.path.basename(str(text))}'
                        self.doing = {'at': at, 'text': short(text or name, 140)}
            return
        if isinstance(content, list):
            for b in content:
                if isinstance(b, dict) and b.get('type') == 'tool_result':
                    self.asks.pop(b.get('tool_use_id'), None)
        if (d.get('origin') or {}).get('kind') == 'human' and not side:
            text = content if isinstance(content, str) else \
                ' '.join(b.get('text', '') for b in content if isinstance(b, dict))
            text = re.sub(r'<[^>]{1,60}>', ' ', text)
            if text.strip():
                self.prompt = {'at': at, 'text': short(text, 300)}
                self.asks.clear()

    def tokens(self, since=0.0):
        total = [0, 0, 0, 0]
        for row in list(self.usage.values()):
            if row[0] >= since:
                for i in range(4):
                    total[i] += row[i + 1]
        return dict(zip(('in', 'out', 'cache_read', 'cache_write'), total))


def status_file(path):
    """shared/status/<stream>.md: lines "now:", "next:", "waiting for:"."""
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            text = f.read(4000)
        out = {'at': os.path.getmtime(path)}
    except OSError:
        return None
    for key in ('now', 'next'):
        m = re.search(r'(?im)^\W*' + key + r'\s*:\s*(.*)$', text)
        out[key] = short(m[1], 300) if m else ''
    out['waits'] = waits_of(re.findall(r'(?im)^\W*waiting for\s*:[ \t]*(.*)$', text),
                            [os.path.basename(p)[:-3] for p in glob.glob(os.path.join(os.path.dirname(path), '*.md'))])
    out['waiting_for'] = short('; '.join(f'{w["on"]}: {w["what"]}' if w['on'] else w['what'] for w in out['waits']), 300)
    return out


def waits_of(said, streams):
    """The "waiting for" lines -> [{on, what}]; on is a stream, "owner", or "" where the
    line names nobody in the agreed form, which is then not guessed at."""
    out = []
    for line in said:
        line = line.strip()
        if re.fullmatch(r'(?i)(nothing|nobody|none|-)?\.?', line):
            continue
        m = re.match(r'([\w-]+)\s*:\s*(.+)', line)
        known = m and m[1].lower() in {s.lower() for s in streams} | {'owner'}
        out.append({'on': m[1].lower() if known else '', 'what': short(m[2] if known else line, 200)})
    return out


def stream_of(cwd):
    base = os.path.basename(cwd.replace('\\', '/').rstrip('/'))
    return base[7:] if base.lower().startswith('obc-wt-') else base


def activity(transcripts, now, hours=12, step=300):
    """When a session worked in the last hours: one mark for each five minutes with an answer."""
    n = hours * 3600 // step
    out = [0] * n
    for t in transcripts:
        for row in list(t.usage.values()):
            i = n - 1 - int((now - row[0]) // step)
            if 0 <= i < n:
                out[i] += 1
    return out


class Sessions:
    def __init__(self, config):
        self.config = config
        self.transcripts = {}
        self.seen = {}          # name -> what was last known, so an ended session stays shown a while

    def transcript(self, path):
        t = self.transcripts.get(path)
        if not t:
            t = self.transcripts[path] = Transcript(path)
        t.read()
        return t

    def ours(self, d):
        cwd = d.get('cwd', '')
        return any(w.lower() in cwd.lower() for w in self.config.session_folders) \
            and self.config.session_names.lower() in d.get('name', '').lower()

    def look(self, ps=None):
        ps = ps if ps is not None else procs.processes()
        now, out = time.time(), {}
        for f in glob.glob(os.path.join(self.config.claude, 'sessions', '*.json')):
            try:
                with open(f, encoding='utf-8') as fh:
                    d = json.load(fh)
            except (OSError, ValueError):
                continue
            if not self.ours(d):
                continue
            p = ps.get(d.get('pid'))
            alive = bool(p) and 'claude' in p['name'] + p['cmd'].lower()
            if not alive and d['name'] in out:
                continue
            out[d['name']] = self.one(d, alive, now)
        for name, old in self.seen.items():                     # ended since we started
            if name not in out and now - old['last'] < 12 * 3600:
                out[name] = dict(old, alive=False, status='ended')
        self.seen = out
        return sorted(out.values(), key=lambda s: s['name'])

    def one(self, d, alive, now):
        stream = stream_of(d.get('cwd', ''))
        if stream.lower() == 'openbc':
            stream = self.config.coordinator if 'takeover' in d['name'].lower() else d['name'].lower().split()[-1]
        logs = glob.glob(os.path.join(self.config.claude, 'projects', '*', d.get('sessionId', '?') + '.jsonl'))
        t = self.transcript(logs[0]) if logs else Transcript('')
        subs, recent, agents = [], 0, 0
        if logs:
            for path in glob.glob(logs[0][:-6] + '/subagents/**/*.jsonl', recursive=True):
                sub = self.transcript(path)
                subs.append(sub)
                agents += alive and now - os.path.getmtime(path) < 60
        tokens, hour = t.tokens(), t.tokens(now - 3600)
        for sub in subs:
            for k, v in sub.tokens().items():
                tokens[k] += v
            for k, v in sub.tokens(now - 3600).items():
                hour[k] += v
        wrote = os.path.getmtime(logs[0]) if logs else 0
        ask = max(t.asks.values(), default=None) if alive else None
        status = d.get('status', '?') if alive else 'ended'
        note = status_file(os.path.join(self.config.shared, 'status', stream + '.md'))
        owner = '|'.join(re.escape(n) for n in ('you', 'the owner', *self.config.owner_names))
        return {
            'id': d.get('sessionId', ''), 'pid': d.get('pid'), 'name': d['name'],
            'short': re.sub(r'(?i)^openbc ', '', d['name']), 'stream': stream,
            'cwd': d.get('cwd', ''), 'alive': alive, 'status': status,
            'status_since': (d.get('statusUpdatedAt') or 0) / 1000,
            'waiting_on': d.get('waitingFor') or '',
            'started': (d.get('startedAt') or 0) / 1000,
            'last': max(t.last, wrote, *[s.last for s in subs], 0), 'agents': agents, 'model': t.model,
            'file': note,
            'for_owner': bool(note and any(w['on'] == 'owner' or not w['on'] and re.search(rf'(?i)\b({owner})\b', w['what'])
                                           for w in note['waits'])),
            'doing': t.doing, 'said': t.said, 'report': t.report, 'prompt': t.prompt,
            'ask': {'at': ask[0], 'text': ask[1]} if ask else None,
            'tokens': tokens, 'tokens_hour': hour,
            'activity': activity([t] + subs, now),
            'checks': [c for one in [t] + subs for c in one.checks],
        }
