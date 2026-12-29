"""A function body as it runs with telemetry off (the default), so that adding telemetry
does not count as changing what a build does. It rests on two things: bc_tel_on is false
then, and the calls left out do nothing then, which is a test's to prove, not this file's
to believe. Strict: only the forms below are taken out; anything else stays and counts.

Works on text already without comments. `mask` is the same text with strings blanked."""
import re

# false whenever telemetry is off: a condition that begins with one of these never passes
OFF = r'(?:bc_tel_on\b|bc_tel_start\s*\(|bc_tel_dropped\s*\(\s*\))'
_OFF_FIRST = re.compile(r'\s*%s' % OFF)


def _never(condition):
    """The condition cannot pass with telemetry off: it is the off term itself, or that
    "&&" more. "bc_tel_on == 0" is the opposite and stays."""
    m = _OFF_FIRST.match(condition)
    if not m or '||' in condition:
        return False
    end = m.end()
    if condition[:end].endswith('('):
        closed = _close(condition, end - 1, '()')
        if closed < 0:
            return False
        end = closed + 1
    rest = condition[end:].strip()
    return not rest or rest.startswith('&&')
_CALL = re.compile(r'\b(?:TEL|bc_tel_\w+|bc_stel_\w+)\s*\(')
# struct fields only telemetry reads
FIELDS = ('trace', 'shot', 'shooter_instance', 'instance')
_FIELD = re.compile(r'[A-Za-z_]\w*(?:->|\.)(?:%s)\s*=\s*(?:0|(?:bc_tel_\w+)\s*\([^;]*\))\s*;' % '|'.join(FIELDS))
_DECL = re.compile(r'(?:(?:static|const)\s+)*([A-Za-z_]\w*)[\s*]+([A-Za-z_]\w*)\s*(\[[^\];]*\])?\s*(=[^;]*)?;')
_HARMLESS = re.compile(r'\b(?:bc_us_now|bc_ms_now|bc_tel_\w+|sizeof)\s*\(')
_NOT_A_TYPE = ('return', 'goto', 'case', 'else', 'break', 'continue')


def _close(mask, at, pair):
    """Where the bracket opened at `at` closes, or -1."""
    depth = 0
    for i in range(at, len(mask)):
        if mask[i] == pair[0]:
            depth += 1
        elif mask[i] == pair[1]:
            depth -= 1
            if not depth:
                return i
    return -1


def _statement_end(mask, at):
    """The index after the statement starting at `at`, or -1 where it is not clear."""
    at += len(mask[at:]) - len(mask[at:].lstrip())
    if mask.startswith('{', at):
        end = _close(mask, at, '{}')
        return end + 1 if end >= 0 else -1
    head = re.match(r'(?:if|for|while|switch)\s*\(', mask[at:])
    if head:
        closed = _close(mask, at + head.end() - 1, '()')
        if closed < 0:
            return -1
        end = _statement_end(mask, closed + 1)
        if end >= 0 and mask.startswith('if', at) and re.match(r'\s*else\b', mask[end:]):
            return -1
        return end
    depth = 0
    for i in range(at, len(mask)):
        depth += {'(': 1, '{': 1, ')': -1, '}': -1}.get(mask[i], 0)
        if mask[i] == ';' and not depth:
            return i + 1
    return -1


def _starts_a_statement(mask, at):
    before = mask[:at].rstrip()
    return not before or before[-1] in ';{}' or before[-1] == ':' and not before.endswith('?')


def _pure(condition):
    """Leaving out a condition changes nothing: no call, no assignment."""
    return not re.search(r'[A-Za-z_]\w*\s*\(|\+\+|--|(?<![=!<>])=(?!=)', condition)


def _unseen(initialiser):
    """A loop's initialiser nothing outside the loop sees: none, or a variable of its own."""
    m = re.fullmatch(r'\s*(?:(?:[A-Za-z_]\w*[\s*]+)+[A-Za-z_]\w*\s*=(?P<value>[^,]*))?\s*', initialiser)
    return bool(m) and _pure(m.group('value') or '')


def _find(mask):
    """(start, end) of the next thing that does nothing with telemetry off, else None."""
    for m in re.finditer(r'\b(if|for)\s*\(', mask):
        closed = _close(mask, m.end() - 1, '()')
        if closed < 0 or not _starts_a_statement(mask, m.start()):
            continue
        head = mask[m.end():closed]
        if m.group(1) == 'for':
            parts = head.split(';')
            if len(parts) != 3 or not _never(parts[1]) or not _unseen(parts[0]):
                continue
        elif not _never(head):
            continue
        end = _statement_end(mask, closed + 1)
        if end >= 0 and not re.match(r'\s*else\b', mask[end:]):
            return m.start(), end
    for m in _CALL.finditer(mask):
        if not _starts_a_statement(mask, m.start()):
            # a condition of its own before the one call: "if (lost > 0) TEL(...);"
            for before in reversed(list(re.finditer(r'\bif\s*\(', mask[:m.start()]))):
                closed = _close(mask, before.end() - 1, '()')
                if closed >= 0 and not mask[closed + 1:m.start()].strip():
                    break
            else:
                continue
            if not _pure(mask[before.end():closed]) or not _starts_a_statement(mask, before.start()):
                continue
            start = before.start()
        else:
            start = m.start()
        closed = _close(mask, m.end() - 1, '()')
        after = re.match(r'\s*;', mask[closed + 1:]) if closed >= 0 else None
        if after:
            end = closed + 1 + after.end()
            if not re.match(r'\s*else\b', mask[end:]):
                return start, end
    for m in _FIELD.finditer(mask):
        if _starts_a_statement(mask, m.start()):
            return m.start(), m.end()
    return None


def strip(text, masked):
    """text without what does nothing when telemetry is off; `masked` blanks strings."""
    gone = []
    while True:
        mask = masked(text)
        found = _find(mask)
        if not found:
            guard = re.search(r'\bif\s*\(\s*!\s*bc_tel_on\b', mask)
            if guard and _starts_a_statement(mask, guard.start()):
                cut = _after_guard(text, mask, guard)
                if cut is not None:
                    gone.append(text[guard.start():])
                    text = cut
                    continue
            break
        gone.append(text[found[0]:found[1]])
        text = text[:found[0]] + text[found[1]:]
    # locals that served only what was taken out
    while gone:
        mask = masked(text)
        words = ' '.join(gone)
        for m in _DECL.finditer(mask):
            kind, name, value = m.group(1), m.group(2), m.group(4) or ''
            if kind in _NOT_A_TYPE or not _starts_a_statement(mask, m.start()):
                continue
            if len(re.findall(r'\b%s\b' % name, mask)) != 1 or not re.search(r'\b%s\b' % name, words):
                continue
            plain = _HARMLESS.sub('(', value[1:])
            if not kind.startswith('bc_tel_') and not _pure(plain):
                continue
            gone.append(text[m.start():m.end()])
            text = text[:m.start()] + text[m.end():]
            break
        else:
            break
    return text, bool(gone)


def _after_guard(text, mask, guard):
    """A function whose rest runs only with telemetry on ("if (!bc_tel_on ...) return;")
    ends at the guard. None where that is not what the guard says."""
    opened = mask.index('(', guard.start())
    closed = _close(mask, opened, '()')
    if closed < 0 or not re.match(r'\(\s*!\s*bc_tel_on\s*(\|\||\))', mask[opened:closed + 1]) \
            or '&&' in mask[opened:closed] or not re.match(r'\s*return\s*;', mask[closed + 1:]):
        return None
    before = mask[:guard.start()]
    if before.count('{') - before.count('}') != 1:      # only at the function's own level
        return None
    return text[:guard.start()] + '}'


def forwards(body):
    """The function a body only hands on to when telemetry is off, or None: stripped to one
    call, or beginning with "if (!bc_tel_on) { call; return; }". The call has to pass the
    function's own parameters on, in order: with anything else it does something of its own."""
    head = re.search(r'\(([^()]*)\)\s*\{', body)
    takes = [] if not head or head.group(1).strip() in ('', 'void') else \
        [(re.findall(r'\w+', part) or ['?'])[-1] for part in head.group(1).split(',')]
    inner = body[body.index('{') + 1:] if '{' in body else ''
    m = re.match(r'\s*if\s*\(\s*!\s*bc_tel_on\s*\)\s*\{\s*(\w+)\s*\(([^()]*)\)\s*;\s*return\s*;\s*\}', inner) \
        or re.match(r'\s*(\w+)\s*\(([\w\s,]*)\)\s*;\s*\}\s*$', inner)
    if not m or [x.strip() for x in m.group(2).split(',') if x.strip()] != takes:
        return None
    return m.group(1)


def nothing_left(body):
    """A body with only declarations: a function that was there for telemetry alone."""
    inner = body[body.index('{') + 1:body.rindex('}')]
    return not _DECL.sub('', inner).strip()
