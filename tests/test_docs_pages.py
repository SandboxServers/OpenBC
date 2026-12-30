#!/usr/bin/env python3
"""What a published page must not do: link to nothing, or show somebody's machine.

Looks at the reader pages (READERS), case-sensitively, also on Windows: every relative link
leads to a file and, with #, to a heading or an address in it; every picture has a title and
a description; no page shows a path on somebody's disk or an address of a real network.
"""
import csv
import functools
import glob
import os
import re
import tomllib

from test_options import keys, server_table

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
# Older folders are not in this list until their pages are replaced.
READERS = ['README.md', 'CONTRIBUTING.md', 'SECURITY.md', 'docs/README.md'] + \
    [f'docs/{d}/**/*.md' for d in ('start', 'host', 'play', 'reference', 'how-it-works', 'papers',
                                   'testing', 'operations', 'contribute', 'validation/pages')] + \
    ['docs/bugs/README.md', 'docs/archive/README.md']
# addresses that name nobody: loopback, "any", broadcast and the documentation ranges
HARMLESS = re.compile(r'(127\.|0\.0\.0\.0|255\.|192\.0\.2\.|198\.51\.100\.|203\.0\.113\.|192\.168\.1\.)')


def pages():
    found = set()
    for pattern in READERS:
        found.update(glob.glob(os.path.join(ROOT, pattern), recursive=True))
    return sorted(found)


def prose(text):
    """The text without code blocks: a sample command is not a link."""
    return re.sub(r'(?ms)^\s*(```|~~~).*?^\s*\1\s*$', '', text)


def slug(heading):
    heading = re.sub(r'<[^>]+>', '', heading)
    heading = re.sub(r'\[([^\]]*)\]\([^)]*\)', r'\1', heading).replace('`', '')
    return re.sub(r'[^\w\- ]', '', heading.strip().lower()).replace(' ', '-')


@functools.lru_cache(maxsize=None)
def anchors(path):
    with open(path, encoding='utf-8') as f:
        text = f.read()
    found, seen = set(re.findall(r'<a (?:id|name)="([^"]+)"', text)), {}
    for heading in re.findall(r'(?m)^#{1,6} +(.*?) *#*$', prose(text)):
        name = slug(heading)
        n = seen.get(name, 0)
        seen[name] = n + 1
        found.add(f'{name}-{n}' if n else name)
    return found


@functools.lru_cache(maxsize=None)
def names(folder):
    return set(os.listdir(folder)) if os.path.isdir(folder) else set()


def exact(path):
    """Whether path exists with these very capitals."""
    path = os.path.normpath(path)
    while path != ROOT:
        parent, name = os.path.split(path)
        if parent == path or name not in names(parent):
            return False
        path = parent
    return True


def broken_links(page, text):
    for target in re.findall(r'\]\(<?([^)\s>]+)>?(?: "[^"]*")?\)', re.sub(r'`[^`\n]*`', '', prose(text))):
        if re.match(r'[a-z]+:', target):
            continue
        file, _, anchor = target.partition('#')
        path = os.path.normpath(os.path.join(os.path.dirname(page), file)) if file else page
        if not exact(path):
            yield f'{target}: no such file'
        elif anchor and path.endswith('.md') and anchor not in anchors(path):
            yield f'{target}: no such heading'


def private(text):
    for found in re.findall(r'(?<![A-Za-z])[A-Za-z]:\\(?:Users|GOG)[^\s`|)]*|/home/(?!user\b)[a-z]\w+|[A-Z]:/openbc\S*', text):
        yield f'a path on somebody\'s disk: {found}'
    for found in re.findall(r'(?<![\d.])(?:\d{1,3}\.){3}\d{1,3}(?![\d.])', text):
        if not HARMLESS.match(found):
            yield f'an address: {found}'


def test_links():
    wrong = []
    for page in pages():
        with open(page, encoding='utf-8') as f:
            text = f.read()
        where = os.path.relpath(page, ROOT).replace(os.sep, '/')
        # the generated pages quote the records, whose words are not ours to change here
        checks = list(broken_links(page, text))
        if not where.startswith('docs/validation/'):
            checks += list(private(text))
        wrong += [f'{where}: {w}' for w in checks]
    assert not wrong, f'{len(wrong)} faults:\n' + '\n'.join(wrong[:40])


def test_pictures_say_what_they_show():
    wrong = []
    for picture in glob.glob(os.path.join(ROOT, 'docs', '**', '*.drawio.svg'), recursive=True):
        with open(picture, encoding='utf-8') as f:
            svg = f.read()
        if not re.search(r'<title>[^<]+</title><desc>[^<]+</desc>', svg):
            wrong.append(os.path.relpath(picture, ROOT))
    assert not wrong, f'no title and description: {wrong}'


def test_the_checks_see_faults():
    page = os.path.join(ROOT, 'README.md')
    assert list(broken_links(page, '[a](no-such.md)')) and list(broken_links(page, '[a](readme.md)'))
    assert list(broken_links(page, '[a](#no-such-heading)'))
    assert not list(broken_links(page, '```\n[a](no-such.md)\n```'))
    assert list(private('see C:\\Users\\somebody\\x and 10.1.2.3'))
    assert not list(private('join 127.0.0.1 or 203.0.113.7'))


def reminders(text):
    for said in re.findall(r'(?m)^<!-- to revisit when in main: (.*?) -->', text):
        yield from said.split('; ')


def test_reminders_are_listed_and_not_overdue():
    with open(os.path.join(ROOT, 'docs', 'contribute', 'revisit.csv'), encoding='utf-8', newline='') as f:
        listed = {r['change']: r for r in csv.DictReader(f)}
    wrong = []
    for page in pages():
        with open(page, encoding='utf-8') as f:
            waits = list(reminders(prose(f.read())))
        for change in waits:
            where = os.path.relpath(page, ROOT)
            row = listed.get(change)
            if not row:
                wrong.append(f'{where}: "{change}" is not in docs/contribute/revisit.csv')
                continue
            with open(os.path.join(ROOT, row['file']), encoding='utf-8') as f:
                if re.search(row['landed_when'], f.read()):
                    wrong.append(f'{where}: "{change}" has landed; update the page and remove its comment')
    assert not wrong, '\n'.join(wrong)


def blocks(text, *languages):
    for language, body in re.findall(r'(?ms)^ *```(\w*)\n(.*?)^ *```', text):
        if language in languages:
            yield body


def sample_faults(text, keys, options):
    """Sample server.toml files and server commands that the server would not take."""
    for body in blocks(text, 'toml'):
        try:
            data = tomllib.loads('\n'.join(line.strip() for line in body.splitlines()))
        except tomllib.TOMLDecodeError as fault:
            yield f'a toml sample does not parse: {fault}'
            continue
        for section, table in data.items():
            if section == 'modules':
                continue
            if not isinstance(table, dict):     # a line of a section named beside the sample
                if not any(section == key for _, key in keys):
                    yield f'server.toml has no key {section}'
                continue
            for key in table:
                if (section, key) not in keys:
                    yield f'server.toml has no [{section}] {key}'
    for body in blocks(text, 'bash', 'sh', 'powershell', 'bat', 'ini'):
        for line in body.replace('\\\n', ' ').splitlines():
            command = re.search(r'openbc-server(?:\.exe)?"?((?: +.*)?)$', line.split(' #')[0])
            if command and not re.match(r' *(make|cp|copy|ls|dir|chmod)\b', line):
                for word in command.group(1).split():
                    if re.match(r'--?[a-z]', word) and word.split('=')[0] not in options:
                        yield f'openbc-server has no option {word}'


def test_samples_would_be_taken():
    known, options = keys(), server_table()
    wrong = []
    for page in pages():
        with open(page, encoding='utf-8') as f:
            wrong += [f'{os.path.relpath(page, ROOT)}: {w}' for w in sample_faults(f.read(), known, options)]
    assert not wrong, '\n'.join(wrong[:30])
    bad = '```toml\n[server]\nnope = 1\n```\n```bash\n./build/openbc-server --nope\n```\n'
    assert len(list(sample_faults(bad, known, options))) == 2


if __name__ == '__main__':
    test_the_checks_see_faults()
    test_pictures_say_what_they_show()
    test_links()
    test_reminders_are_listed_and_not_overdue()
    test_samples_would_be_taken()
    print('5/5 passed')
