#!/usr/bin/env python3
"""Pages to look through: those that link to source changed since the page was committed.

    python tools/docs_report.py
"""
import glob
import os
import re
import subprocess

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
CODE = ('src/', 'include/', 'tests/', 'tools/', 'data/', 'manifests/', 'server.toml', 'Makefile')


def linked(page, text):
    """The source files a page links to, as paths from the repository's top."""
    found = set()
    for target in re.findall(r'\]\(([^)#\s]+)', text):
        path = os.path.normpath(os.path.join(os.path.dirname(page), target)).replace(os.sep, '/')
        if not target.startswith('http') and path.startswith(CODE):
            found.add(path)
    return found


def git(*words):
    return subprocess.run(['git', *words], cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()


def main():
    pages = [p.replace(os.sep, '/') for p in glob.glob('docs/**/*.md', root_dir=ROOT, recursive=True)]
    listed = 0
    for page in sorted(pages):
        if page.startswith('docs/validation/'):     # made from the records, with their own check
            continue
        with open(os.path.join(ROOT, page), encoding='utf-8') as f:
            sources = linked(page, f.read())
        since = git('log', '-1', '--format=%H', '--', page)
        if not sources or not since:
            continue
        changed = git('diff', '--name-only', since, 'HEAD', '--', *sorted(sources))
        if changed:
            listed += 1
            print(f'{page}: ' + ', '.join(changed.splitlines()))
    print(f'{listed} pages to look through')


if __name__ == '__main__':
    main()
