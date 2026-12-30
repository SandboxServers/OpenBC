#!/usr/bin/env python3
"""Every command the manual shows: its program is where the build pages put it, the page
says how to build it, and the program or script has the options the command gives it.
"""
import argparse
import contextlib
import functools
import importlib.util
import io
import os
import re
import sys
import unittest

from test_docs_pages import ROOT, pages
from test_options import read

SHELLS = ('', 'bash', 'sh', 'shell', 'console', 'powershell', 'pwsh', 'bat', 'cmd')
# the programs `make` leaves in build/, and those a Windows server folder holds: the download,
# or what build-from-source.md copies there
BUILT = {f'./build/openbc-{p}': p for p in ('server', 'bot', 'replay', 'hash')}
IN_FOLDER = {f'.\\openbc-{p}.exe': p for p in ('server', 'bot')}
# the lab is Windows: the programs where a Windows build left them
LAB = {f'<bin-folder>\\openbc-{p}.exe': p for p in ('server', 'bot', 'replay')}
LAB_BUILD = r'PLATFORM=Windows|unit-and-integration-tests\.md#build|build-the-lab\.md'
# scripts with subcommands: each command is read by the script's own parser
PARSED = ('tools/farm/farm.py', 'tools/telemetry/store.py')
SOURCES = {'server': 'src/server/main.c', 'bot': 'src/bot/main.c', 'replay': 'src/bot/replay.c',
           'hash': 'tools/manifest.c'}


def manual():
    """The pages people read commands from; not the generated records or old matter."""
    for path in pages():
        name = os.path.relpath(path, ROOT).replace(os.sep, '/')
        if not name.startswith(('docs/validation/', 'docs/bugs/', 'docs/archive/', 'docs/papers/')):
            yield name, read(name)


def shown(text):
    """The command lines of the shell blocks."""
    for _, _, language, body in re.findall(r'(?ms)^([ \t]*)(```|~~~)[ \t]*(\w*)[^\n]*\n(.*?)^\1\2',
                                           text):
        if language not in SHELLS:
            continue
        body = re.sub(r'(?m)[ \t][\\`]\n[ \t]*', ' ', body)        # a line that goes on
        for line in body.split('\n'):
            line = re.sub(r'\s#\s.*', '', line.strip())
            for command in re.split(r'\s(?:&&|\||;)\s', line):
                command = command.strip()
                if command and not command.startswith('#'):
                    yield command


def words(command):
    return re.findall(r'(?:"[^"]*"|<[^>]*>|[^\s"<])+', command)


def dashed(rest):
    return [w.split('=')[0] for w in rest if re.match(r'--?[A-Za-z]', w)]


def script_text(path):
    """A script and the tools it imports, which may read options for it."""
    folder = os.path.join(ROOT, path)
    if os.path.isdir(folder):                       # `python <folder>` runs its __main__.py
        return ''.join(read(path, n) for n in sorted(os.listdir(folder)) if n.endswith('.py'))
    text = read(*path.split('/'))
    for name in re.findall(r'(?m)^\s*(?:import|from) (\w+)', text):
        other = os.path.join(ROOT, os.path.dirname(path), name + '.py')
        if not os.path.isfile(other):
            other = os.path.join(ROOT, 'tools', name + '.py')
        if os.path.isfile(other):
            text += read(os.path.relpath(other, ROOT))
    return text


class Caught(Exception):
    pass


@functools.lru_cache(maxsize=None)
def parser_of(script):
    """The argument parser a script's main() builds, taken at the moment it would read."""
    folder = os.path.join(ROOT, os.path.dirname(script))
    spec = importlib.util.spec_from_file_location(
        'shown_' + os.path.basename(script)[:-3], os.path.join(ROOT, script))
    module = importlib.util.module_from_spec(spec)
    before, read_args = sys.path[:], argparse.ArgumentParser.parse_args

    def take(parser, *args, **kwargs):
        raise Caught(parser)

    try:
        sys.path[:0] = [folder, os.path.join(ROOT, 'tools')]
        spec.loader.exec_module(module)
        argparse.ArgumentParser.parse_args = take
        module.main([])
    except Caught as caught:
        return caught.args[0]
    finally:
        argparse.ArgumentParser.parse_args, sys.path[:] = read_args, before
    raise AssertionError(f'{script} read no arguments')


def refused(script, args):
    """What the script's parser says against these arguments, or None."""
    if {'-h', '--help'} & set(args):
        return None
    # a placeholder stands for something that would be accepted, also where a number goes
    args = [re.sub(r'<[^>]*>', '1', a.strip('"')) for a in args]
    said = io.StringIO()
    try:
        with contextlib.redirect_stderr(said), contextlib.redirect_stdout(said):
            parser_of(script).parse_args(args)
    except SystemExit:
        return said.getvalue().strip().split('error: ')[-1]
    return None


def wrong(command, page):
    """What is wrong with one command line of a page, as a list."""
    parts = words(command)
    first, found = parts[0], []
    program = BUILT.get(first) or IN_FOLDER.get(first) or LAB.get(first)
    if re.search(r'(^|[/\\>])openbc-(server|bot|replay|hash)(\.exe)?$', first):
        if not program:
            return [f'{first}: not a path the build pages give']
        if first in BUILT and program != 'server' and not re.search(
                rf'\bmake\b[^\n`]*\b({program}|all)\b', page):
            found.append(f'{first}: the page does not say how to build it (make {program})')
        if first in LAB and not re.search(LAB_BUILD, page):
            found.append(f'{first}: the page does not say how to build for Windows')
        source = read(*SOURCES[program].split('/'))
        found += [f'{first} has no option {o}' for o in dashed(parts[1:]) if f'"{o}"' not in source]
        return found
    if re.match(r'python3?$', first):
        rest = parts[1:]
        while rest and rest[0].startswith('-'):
            rest = rest[1:]
        if not rest:
            return found
        script, rest = rest[0].replace('\\', '/'), rest[1:]
        if not (os.path.isfile(os.path.join(ROOT, script))
                or os.path.isfile(os.path.join(ROOT, script, '__main__.py'))):
            return [f'there is no {script}']
        text = script_text(script)
        found += [f'{script} has no option {o}' for o in dashed(rest)
                  if not re.search(rf'''["']{re.escape(o)}["']''', text) and o != '--help']
        if script in PARSED:
            why = refused(script, rest)
            if why:
                found.append(f'{script}: {why}')
    return found


class Commands(unittest.TestCase):
    def test_every_command_shown(self):
        bad, seen = [], 0
        for name, text in manual():
            for command in shown(text):
                seen += 1
                bad += [f'{name}: {what}' for what in wrong(command, text)]
        self.assertEqual(bad, [], '\n' + '\n'.join(bad))
        self.assertGreater(seen, 100)

    def test_it_sees_what_is_wrong(self):
        farm = 'python tools/farm/farm.py '
        for command in ('openbc-server --no-master', 'build/openbc-server',
                        './build/openbc-server --no-such', './build/openbc-bot --join x',
                        r'<bin-folder>\openbc-replay.exe --in x',
                        'python tools/no_such.py', 'python tools/validation_pages.py --no-such',
                        farm + 'resume <name>', farm + 'fly --state <farm>',
                        # required, though declared in the command's own line
                        farm + 'game --state <farm>',
                        farm + 'bots --state <farm> --bin <b> --out <r> <tag>',
                        # an option of another command
                        farm + 'status --state <farm> --seeds 1-12',
                        farm + 'resume <name> --state <farm> --only x',
                        'python tools/telemetry/store.py ask'):
            self.assertTrue(wrong(command, 'make server'), command)
        for command in ('./build/openbc-server --no-master --password=<text>',
                        r'.\openbc-server.exe --console', farm + 'status --state <farm>',
                        farm + 'resume <name> --state <farm>',
                        farm + 'kit <name> --state <farm> --out <o> --hours <n> --slots <n>',
                        farm + 'game --state <farm> --from <lab-folder>'):
            self.assertEqual(wrong(command, 'make server'), [], command)
        self.assertEqual(wrong(r'<bin-folder>\openbc-server.exe --no-lan', 'PLATFORM=Windows'), [])
        self.assertEqual(list(shown('```bash\n# a note\nmake a && ./b -x \\\n  -y  # why\n```\n')),
                         ['make a', './b -x -y'])


if __name__ == '__main__':
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f'{ran.testsRun - bad}/{ran.testsRun} passed')
    raise SystemExit(bool(bad))
