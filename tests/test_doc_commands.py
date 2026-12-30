#!/usr/bin/env python3
"""Every command the manual shows: its program is where the build pages put it, the page
says how to build it, and the program or script has the options the command gives it.
"""
import ast
import os
import re
import unittest

from test_docs_pages import ROOT, pages
from test_options import read

SHELLS = ('', 'bash', 'sh', 'shell', 'console', 'powershell', 'pwsh', 'bat', 'cmd')
# the programs `make` leaves in build/, and those a Windows server folder holds: the download,
# or what build-from-source.md copies there
BUILT = {f'./build/openbc-{p}': p for p in ('server', 'bot', 'replay', 'hash')}
IN_FOLDER = {f'.\\openbc-{p}.exe': p for p in ('server', 'bot')}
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
    return re.findall(r'"[^"]*"|<[^>]*>|[^\s"<]+', command)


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


def farm_commands():
    """farm.py's commands -> the options each one cannot do without."""
    tree = ast.parse(read('tools', 'farm', 'farm.py'))
    main = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'main')
    needed = {}                                     # a name in main() -> required options
    for node in ast.walk(main):
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            calls = [c for c in ast.walk(node.value) if isinstance(c, ast.Call)
                     and getattr(c.func, 'id', '') == 'arg']
            needed[node.targets[0].id] = [
                c.args[0].value for c in calls
                if any(k.arg == 'required' and k.value.value for k in c.keywords)]
    found = {}

    def take(names, args):
        for name in names:
            found[name] = [o for a in args if isinstance(a, ast.Name) for o in needed.get(a.id, [])
                           ] + [o for a in args if isinstance(a, ast.Starred)
                                for o in needed.get(getattr(a.value, "id", ""), [])]

    loops = set()
    for node in ast.walk(main):
        if isinstance(node, ast.For):
            for call in ast.walk(node):
                if isinstance(call, ast.Call) and getattr(call.func, 'id', '') == 'command':
                    loops.add(call)
                    take([e.value for e in node.iter.elts], call.args[1:])
    for call in ast.walk(main):
        if isinstance(call, ast.Call) and getattr(call.func, 'id', '') == 'command' \
                and call not in loops:
            take([call.args[0].value], call.args[1:])
    return found


def wrong(command, page, farm):
    """What is wrong with one command line of a page, as a list."""
    parts = words(command)
    first, found = parts[0], []
    program = BUILT.get(first) or IN_FOLDER.get(first)
    if re.search(r'(^|[/\\>])openbc-(server|bot|replay|hash)(\.exe)?$', first):
        if not program:
            return [f'{first}: not a path the build pages give']
        if first in BUILT and program != 'server' and not re.search(
                rf'\bmake\b[^\n`]*\b({program}|all)\b', page):
            found.append(f'{first}: the page does not say how to build it (make {program})')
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
        if script == 'tools/farm/farm.py' and rest and '--help' not in rest:
            if rest[0] not in farm:
                return found + [f'farm.py has no command {rest[0]}']
            found += [f'farm.py {rest[0]} needs {o}' for o in farm[rest[0]] if o not in dashed(rest)]
    return found


class Commands(unittest.TestCase):
    def test_every_command_shown(self):
        farm, bad, seen = farm_commands(), [], 0
        for name, text in manual():
            for command in shown(text):
                seen += 1
                bad += [f'{name}: {what}' for what in wrong(command, text, farm)]
        self.assertEqual(bad, [], '\n' + '\n'.join(bad))
        self.assertGreater(seen, 100)

    def test_it_sees_what_is_wrong(self):
        farm = farm_commands()
        self.assertIn('--state', farm['resume'])
        self.assertIn('--dir', farm['local'])
        for command in ('openbc-server --no-master', 'build/openbc-server',
                        './build/openbc-server --no-such', './build/openbc-bot --join x',
                        'python tools/no_such.py', 'python tools/validation_pages.py --no-such',
                        r'python tools\farm\farm.py resume <name>',
                        'python tools/farm/farm.py fly --state <farm>'):
            self.assertTrue(wrong(command, 'make server', farm), command)
        for command in ('./build/openbc-server --no-master --password=<text>',
                        r'.\openbc-server.exe --console',
                        'python tools/farm/farm.py resume <name> --state <farm>'):
            self.assertEqual(wrong(command, 'make server', farm), [], command)
        self.assertEqual(list(shown('```bash\n# a note\nmake a && ./b -x \\\n  -y  # why\n```\n')),
                         ['make a', './b -x -y'])


if __name__ == '__main__':
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f'{ran.testsRun - bad}/{ran.testsRun} passed')
    raise SystemExit(bool(bad))
