"""The parts of a C file that can change what a build does: its function bodies and its
declarations, without comments and layout.

Not a C parser. It knows comments, strings, preprocessor lines and braces, which is enough
for this project's style. Code in both arms of an #if is read as one text; where that
leaves the braces unbalanced, the rest of the file is one item, so that a change is still
seen, only not by name."""
import re

import telemetry_off

_TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
_NAME = re.compile(r'[A-Za-z_]\w*')


def bare(text):
    """The text without comments; strings stay."""
    text = text.replace('\r', '')
    return _TOKEN.sub(lambda m: ' ' if m.group(0).startswith('/') else m.group(0), text)


def norm(text):
    """One space for any run of them, except inside a string or a character."""
    out, last = [], 0
    for m in _TOKEN.finditer(text):
        if m.group(0)[0] in '"\'':
            out += [re.sub(r'\s+', ' ', text[last:m.start()]), m.group(0)]
            last = m.end()
    out.append(re.sub(r'\s+', ' ', text[last:]))
    return ''.join(out).strip()


def _mask(text):
    """Strings and characters blanked, so that a brace in one is not counted."""
    return _TOKEN.sub(lambda m: m.group(0)[0] + '_' * (len(m.group(0)) - 2) + m.group(0)[-1], text)


def _declared(body):
    """The name a declaration gives: of a variable or table with a value, of a typedef or
    a tagged struct, or the last word before [ or ;."""
    before = body.split('=')[0]
    if before == body:          # no value: a type or a plain variable
        m = re.search(r'\}\s*(\w+)\s*(?:\[[^\]]*\]\s*)*;\s*$', body) \
            or re.match(r'(?:typedef\s+)?(?:struct|enum|union)\s+(\w+)', body) \
            or re.search(r'\(\s*\*\s*(\w+)\s*\)', body)
        if m:
            return m.group(1)
        before = body.split('{')[0]
    else:
        m = re.search(r'\(\s*\*\s*(\w+)\s*(?:\[[^\]]*\]\s*)*\)\s*\(', before)
        if m:
            return m.group(1)
    names = _NAME.findall(before.split('[')[0])
    return names[-1] if names else '?'


def _is_type(body):
    """A declaration that only says what something looks like. What it changes in a build
    shows in the bodies and values that use it."""
    if '=' in body or re.match(r'(?:typedef\s+)?enum\b', body):    # an enum holds values
        return False
    return body.startswith(('typedef', 'struct', 'union'))


# Functions that are a long switch: each case is judged as a part of its own.
SPLIT = ('handle_game_message',)
_LABEL = re.compile(r'\b(?:case\s+(\w+)|default)\s*:(?!:)')


def cases(name, text):
    """[(kind, name, text)] of a function whose first switch is split by its cases."""
    mask = _mask(text)
    start = re.search(r'\bswitch\b[^{]*\{', mask)
    if not start:
        return [('func', name, norm(text))]
    depth, end, at = 1, len(text), start.end()
    depths = {}
    for i in range(at, len(mask)):
        depth += {'{': 1, '}': -1}.get(mask[i], 0)
        depths[i] = depth
        if not depth:
            end = i
            break
    labels = [m for m in _LABEL.finditer(mask, at, end) if depths.get(m.start()) == 1]
    if not labels:
        return [('func', name, norm(text))]
    out, names, first = [], [], 0
    for i, m in enumerate(labels):
        after = labels[i + 1].start() if i + 1 < len(labels) else end
        names.append(m.group(1) or 'default')
        first = first if len(names) > 1 else m.start()
        if mask[m.end():after].strip():     # labels with nothing between them share a body
            out.append(('func', f"{name}: case {' '.join(names)}", norm(text[first:after])))
            names = []
    out.append(('func', name, norm(text[:labels[0].start()] + text[end:])))
    return out


_CONDITION = re.compile(r'\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b')


def _conditions(marks, mask, start, end):
    """The #if lines an item stands under, and those inside it, as a suffix of its text.
    marks: [(where the line stood, the line)] in order."""
    first = start + len(mask[start:end]) - len(mask[start:end].lstrip())
    stack, inside = [], []
    for at, line in marks:
        word = _CONDITION.match(line).group(1)
        if at >= end:
            break
        if at > first:
            inside.append(line)
        elif word.startswith('if'):
            stack.append([line])
        elif word == 'endif':
            del stack[-1:]
        elif stack:
            stack[-1].append(line)
    said = [line for level in stack for line in level] + inside
    return ' #[%s]' % ' | '.join(said) if said else ''


def _off(found, functions):
    """The functions as they run with telemetry off: its statements left out, a function
    there only to tell dropped, and one that only hands on merged with the one it calls, so
    that it is compared with what it was before."""
    bodies, headers, changed = {}, {}, set()
    under = {name: suffix for name, _, suffix in functions}
    for name, text, _ in functions:
        body, cut = telemetry_off.strip(text, _mask)
        if cut:
            changed.add(name)
        brace = body.index('{')
        headers[name], bodies[name] = body[:brace], body[brace:]
    for name in list(bodies):
        if name not in bodies:
            continue
        target = telemetry_off.forwards(headers[name] + bodies[name])
        told = name in changed or 'bc_tel_on' in bodies[name]
        if told and target and target != name and target in bodies:
            bodies[name] = bodies.pop(target)
            changed.add(name)
    for name, body in bodies.items():
        if name in changed and telemetry_off.nothing_left(body):
            continue
        whole = headers[name] + body
        parts = cases(name, whole) if name in SPLIT else [('func', name, norm(whole))]
        found += [(kind, part, said + under[name]) for kind, part, said in parts]
    return found


def items(text):
    """[(kind, name, normalised text)], kind 'func', 'macro', 'decl' (holds or names a
    value) or 'type' (only a shape)."""
    found = []
    text = bare(text)
    # preprocessor lines first: #define is an item, the rest (includes, ifs) is left out
    lines, rest = text.split('\n'), []
    marks, length, open_ifs = [], 0, []     # where each #if line stood in the text without them
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.lstrip().startswith('#'):
            whole = line
            while whole.endswith('\\') and i + 1 < len(lines):
                i += 1
                whole = whole[:-1] + lines[i]
            m = re.match(r'\s*#\s*define\s+(\w+)', whole)
            if m:
                under = ' | '.join(open_ifs)
                found.append(('macro', m.group(1), norm(whole) + (' #[%s]' % under if under else '')))
            elif _CONDITION.match(whole):
                word, said = _CONDITION.match(whole).group(1), norm(whole)
                marks.append((length, said))
                if word.startswith('if'):
                    open_ifs.append(said)
                elif word == 'endif':
                    del open_ifs[-1:]
                elif open_ifs:
                    open_ifs[-1] += ' ' + said
            rest.append('')
        else:
            rest.append(line)
        length += len(rest[-1]) + 1
        i += 1
    text = '\n'.join(rest)
    mask = _mask(text)
    depth, start, opened = 0, 0, -1
    functions = []
    for m in re.finditer(r'[{};]', mask):
        c, at = m.group(0), m.start()
        if c == '{':
            if depth == 0:
                opened = at
                head = norm(text[start:at])
                if re.match(r'extern "\w*"$', head):    # extern "C" { does not nest the file
                    start, opened = at + 1, -1
                    continue
            depth += 1
        elif c == '}':
            if depth == 0:
                start = at + 1
                continue
            depth -= 1
            if depth == 0:
                head = text[start:opened].strip()
                # a function: a parameter list right before the brace, and no initialiser
                if head.endswith(')') and '=' not in head.split('(')[0]:
                    before = head.split('(')[0]
                    names = _NAME.findall(before)
                    named = names[-1] if names else '?'
                    functions.append((named, text[start:at + 1], _conditions(marks, mask, start, at + 1)))
                    start = at + 1
        elif depth == 0:        # ';' ends a declaration or a prototype
            body = norm(text[start:at + 1])
            under = _conditions(marks, mask, start, at + 1)
            start = at + 1
            if body in (';', ''):
                continue
            plain = body.split('{')[0]
            if body.startswith('extern') and '=' not in body:
                continue
            if '(' in plain and '=' not in plain and not body.startswith('typedef'):
                continue        # a prototype changes nothing a body does not
            found.append(('type' if _is_type(body) else 'decl', _declared(body), body + under))
    tail = norm(text[start:])
    if tail:
        found.append(('decl', 'unread tail', tail))
    return _off(found, functions)
