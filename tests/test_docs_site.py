#!/usr/bin/env python3
"""The website of tools/docs_site.py: its links lead somewhere, page text stays text,
two builds are the same, and it touches no folder it did not make."""
import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
from html.parser import HTMLParser
from urllib.parse import unquote

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import docs_site  # noqa: E402

# What older pages still get wrong. Fix the page and take the line out; add none.
KNOWN_LINKS = set()
# pages that show a path of somebody's computer
KNOWN_PATHS = set()


class Parsed(HTMLParser):
    def __init__(self, text):
        super().__init__()
        self.tags, self.ids, self.links, self.words = [], set(), [], ''
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        self.tags.append((tag, attrs))
        if 'id' in attrs:
            self.ids.add(attrs['id'])
        self.links += [attrs[a] for a in ('href', 'src') if a in attrs]

    def handle_data(self, data):
        self.words += data


def run(*args):
    said = io.StringIO()
    with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
        try:
            code = docs_site.main(list(args))
        except SystemExit as stop:
            code, said = stop.code, io.StringIO(said.getvalue() + str(stop))
    return code, said.getvalue()


def contents(folder):
    found = {}
    for path, _, names in os.walk(folder):
        for name in names:
            with open(os.path.join(path, name), 'rb') as f:
                found[os.path.relpath(os.path.join(path, name), folder).replace(os.sep, '/')] = f.read()
    return found


def repository(folder, pages):
    for name, text in pages.items():
        path = os.path.join(folder, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    return folder


def test_every_link_resolves():
    with tempfile.TemporaryDirectory() as tmp:
        output, broken = docs_site.render(ROOT)
        new = {(page, what) for page, what in set(broken) - KNOWN_LINKS
               if not (what.startswith('shows ') and page in KNOWN_PATHS)}
        assert not new, f'a build would stop: {sorted(new)}'
        docs_site.write(os.path.join(tmp, 'site'), output, ROOT)
        built = contents(os.path.join(tmp, 'site'))     # names as spelled, also on Windows
        pages = {n: Parsed(d.decode('utf-8')) for n, d in built.items() if n.endswith('.html')}
        assert 'index.html' in pages and len(pages) > 100
        bad = []
        for name, page in pages.items():
            assert any(t == 'footer' for t, _ in page.tags) and 'Built from ' in page.words, name
            for link in page.links:
                if link.startswith(('http://', 'https://', 'mailto:')):
                    continue
                path, _, fragment = link.partition('#')
                assert not path.startswith('/') and ':' not in path, (name, link)
                target = os.path.normpath(os.path.join(os.path.dirname(name), unquote(path))) \
                    .replace(os.sep, '/') if path else name
                if target not in built or fragment and (target not in pages or
                                                        unquote(fragment) not in pages[target].ids):
                    bad.append((name, link))
        assert not bad, f'{len(bad)} links of the built site lead nowhere: {bad[:10]}'


HOSTILE = '''# <script>alert(1)</script> "title"

Text <img src=x onerror=alert(2)> and <iframe src="//evil.example"></iframe> and <a href="x">y</a>.
<a id="fine"></a><!-- <script>hidden()</script> --> one<br>two

[a](javascript:alert(3)) [b](JaVaScRiPt:alert(4)) [c](data:text/html,x) [d](vbscript:x)
[e](https://example.org/"onmouseover="alert(5)) ![f" onerror="alert(6)](x.svg "t") [g](//evil.example/x)
![remote](https://evil.example/p.png) <javascript:alert(7)> <https://example.org/a"b>

| `<script>` | <script>cell()</script> |
|---|---|
| "> | <b onclick=x> |

```"><script>
</code></pre><script>fence()</script>
```

> [!NOTE]
> <script>quote()</script>

- <script>item()</script>
'''


def test_hostile_markdown_is_escaped():
    with tempfile.TemporaryDirectory() as tmp:
        root = repository(os.path.join(tmp, 'repo'), {
            'docs/README.md': HOSTILE, 'docs/x.svg': '<svg xmlns="http://www.w3.org/2000/svg"/>'})
        output, _ = docs_site.render(root)
        text = output['index.html'].decode('utf-8')
        body = text.split('<main id="text">')[1].split('</main>')[0]
        page = Parsed(body)
        allowed = {'h1', 'p', 'a', 'br', 'img', 'code', 'pre', 'div', 'table', 'thead', 'tbody', 'tr',
                   'th', 'td', 'blockquote', 'ul', 'li'}
        assert {t for t, _ in page.tags} <= allowed, {t for t, _ in page.tags}
        for tag, attrs in page.tags:
            assert not any(a.startswith('on') for a in attrs), (tag, attrs)
        for link in page.links:
            assert link.startswith(('https://example.org/', 'x.svg', '#')), link
        assert '<script' not in text and 'hidden()' not in text and 'fine' in page.ids
        assert '<img src=x onerror=alert(2)>' in page.words and 'one' in page.words

        svg = 'xmlns="http://www.w3.org/2000/svg"'
        for bad in ('<svg><script>x()</script></svg>', '<svg onload="x()"/>',
                    f'<svg {svg}><script>x()</script></svg>', f'<svg {svg} onload="x()"/>',
                    '<s:svg xmlns:s="http://www.w3.org/2000/svg"><s:script>x()</s:script></s:svg>',
                    f'<svg {svg} xmlns:h="http://www.w3.org/1999/xhtml"><h:script>x()</h:script></svg>',
                    f'<?xml-stylesheet href="x.xsl" type="text/xsl"?><svg {svg}/>',
                    f'<!DOCTYPE svg [<!ENTITY a "b">]><svg {svg}/>',
                    f'<svg {svg}><a href="javascript:x()"/></svg>',
                    f'<svg {svg}><image href="https://evil.example/p.png"/></svg>',
                    f'<svg {svg}><rect style="fill: url(https://evil.example/p)"/></svg>',
                    f'<svg {svg}><foreignObject/></svg>', '<svg'):
            repository(root, {'docs/x.svg': bad})
            try:
                docs_site.render(root)
                raise AssertionError(f'a picture with a script was copied: {bad}')
            except SystemExit:
                pass


def test_what_is_brought_along():
    # a page may bring pictures and tables, nothing a browser could run, and not the list
    with tempfile.TemporaryDirectory() as tmp:
        for name in ('x.xml', 'x.xsl', 'x.mht', 'x', '.openbc-docs-site'):
            root = repository(os.path.join(tmp, name + '-repo'),
                              {'docs/README.md': f'# Home\n\n[a]({name})\n', 'docs/' + name: 'note.txt\n'})
            try:
                docs_site.render(root)
                raise AssertionError(f'{name} was copied')
            except SystemExit:
                pass


def test_names_that_could_not_be_written():
    # the list's name as a folder, or a folder named as a file the build makes: refused
    # before there is anything in the folder
    with tempfile.TemporaryDirectory() as tmp:
        for number, name in enumerate(('.openbc-docs-site/p.png', 'a/.OpenBC-docs-site/p.png',
                                       '.openbc-docs-site/b.md', 'style.css/p.png', 'index.html/p.png')):
            root = repository(os.path.join(tmp, f'repo{number}'),
                              {'docs/README.md': f'# Home\n\n[a]({name})\n', 'docs/' + name: '# B\n'})
            out = os.path.join(tmp, f'site{number}')
            code, said = run(out, '--root', root)
            assert code not in (0, None) and not os.path.exists(out), (name, said)


def test_markdown_the_pages_use():
    page = docs_site.Page(
        '# A `[b]` c, d\n## Twice\n## Twice\n\n1. one\n   - inner **bold** and *it*\n2. two\n\n'
        '   ```bash\n   make <x>\n   ```\n\n| a | b |\n|:--|--:|\n| `x\\|y` | bc_a_b * 2 |\n\n'
        '> [!WARNING]\n> Take care.\n\n![alt](p.svg)\nTitle\n---\n', lambda url, image: url)
    body = page.body
    assert page.title == 'A [b] c, d' and {'a-b-c-d', 'twice', 'twice-1', 'title'} <= page.ids, page.ids
    for part in ('<ol>', '<ul>\n<li>inner <strong>bold</strong> and <em>it</em></li>\n</ul>',
                 '<pre tabindex="0"><code>make &lt;x&gt;</code></pre>', '<code>x|y</code>', 'bc_a_b * 2',
                 '<td style="text-align:right">', '<blockquote class="warning">',
                 '<a href="p.svg"><img src="p.svg" alt="alt"></a>', '<h2 id="title">'):
        assert part in body, part


def test_two_builds_are_the_same():
    with tempfile.TemporaryDirectory() as tmp:
        root = os.path.join(tmp, 'repo')        # a copy, so an edit meanwhile does not show
        shutil.copytree(os.path.join(ROOT, 'docs'), os.path.join(root, 'docs'))
        for name in docs_site.TOP:
            shutil.copy(os.path.join(ROOT, name), root)
        one, two = os.path.join(tmp, 'one'), os.path.join(tmp, 'two', 'deep')
        for out, seed in ((one, '1'), (two, '2')):  # programs that order their sets differently
            subprocess.run([sys.executable, '-B', docs_site.__file__, out, '--root', root, '--preview'],
                           env={**os.environ, 'PYTHONHASHSEED': seed}, check=True, capture_output=True)
        first = contents(one)
        assert first == contents(two)
        assert run(one, '--root', root, '--preview')[0] == 0 and contents(one) == first


def test_only_its_own_folders():
    with tempfile.TemporaryDirectory() as tmp:
        root = repository(os.path.join(tmp, 'repo'), {'docs/README.md': '# Home\n', 'docs/a/b.md': '# B\n'})
        other = repository(os.path.join(tmp, 'other'), {'keep.txt': 'mine'})
        for out in (other, root, tmp, os.path.join(root, 'docs', 'site'), os.path.join(other, 'keep.txt')):
            before = contents(tmp)
            code, said = run(out, '--root', root)
            assert code not in (0, None) and contents(tmp) == before, (out, said)
        out = os.path.join(tmp, 'site')
        assert run(out, '--root', root)[0] == 0
        repository(out, {'note.txt': 'put here by hand'})
        os.remove(os.path.join(root, 'docs', 'a', 'b.md'))
        assert run(out, '--root', root)[0] == 0
        assert 'note.txt' in contents(out) and 'a/b.html' not in contents(out)
        assert not os.path.exists(os.path.join(out, 'a'))
        # a new page would land on a file made by hand: nothing changes, also on a second try
        for new, hand in (('docs/new.md', 'new.html'), ('docs/sub/c.md', 'sub')):
            repository(out, {hand: 'by hand'})
            repository(root, {new: '# New\n'})
            before = contents(out)
            for _ in range(2):
                code, said = run(out, '--root', root)
                assert code not in (0, None) and contents(out) == before, said
            os.remove(os.path.join(out, hand))
            assert run(out, '--root', root)[0] == 0
        # an empty folder made by hand where a page belongs: nothing is removed first
        os.makedirs(os.path.join(out, 'empty.html'))
        repository(root, {'docs/empty.md': '# Empty\n'})
        before = contents(out)
        code, said = run(out, '--root', root)
        assert code not in (0, None) and contents(out) == before, said
        os.rmdir(os.path.join(out, 'empty.html'))
        assert run(out, '--root', root)[0] == 0
        # a list that names a file outside is not obeyed
        with open(os.path.join(out, docs_site.MARKER), 'a', encoding='utf-8') as f:
            f.write('../other/keep.txt\n')
        code, said = run(out, '--root', root)
        assert code not in (0, None) and contents(other) == {'keep.txt': b'mine'}, said


def test_a_failed_check_stops_the_build():
    with tempfile.TemporaryDirectory() as tmp:
        root = repository(os.path.join(tmp, 'repo'),
                          {'docs/README.md': '# Home\n\n[a](gone.md) [b](#nowhere) [c](readme.md)\n\nC:\\Users\\somebody at 10.1.2.3\n'})
        out = os.path.join(tmp, 'site')
        code, said = run(out, '--root', root)
        assert code == 1 and not os.path.exists(out), said
        assert all(x in said for x in ('gone.md', '#nowhere', 'readme.md', 'shows C:', 'shows 10.1.2.3')), said


def main():
    tests = [v for k, v in sorted(globals().items()) if k.startswith('test_')]
    passed = 0
    for test in tests:
        try:
            test()
            passed += 1
        except Exception as error:
            print(f'FAIL {test.__name__}: {error!r}')
    print(f'{passed}/{len(tests)} passed')
    return 0 if passed == len(tests) else 1


if __name__ == '__main__':
    sys.exit(main())
