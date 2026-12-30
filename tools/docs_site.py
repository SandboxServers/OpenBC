#!/usr/bin/env python3
"""Build a website from the Markdown: python tools/docs_site.py <out>

The pages are README.md, CONTRIBUTING.md, SECURITY.md and docs/. The Markdown stays the one
source. Only the part of GitHub's Markdown that these pages use is understood, and all of a
page's text is escaped: of HTML, only comments (hidden), <br> and empty <a id="..."></a>.
Links between pages are relative. Links to anything else in the repository go to GitHub, at
the commit the site was built from. A link to nothing stops the build, and so does a page that
shows a user's folder or an address of a private network. See docs/contribute/site.md.
"""
import argparse
import html
import os
import posixpath
import re
import subprocess
import sys
from urllib.parse import quote, unquote
from xml.parsers import expat

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SOURCE = "https://github.com/SandboxServers/OpenBC"
TOP = {"README.md": "readme.html", "CONTRIBUTING.md": "contributing.html",
       "SECURITY.md": "security.html"}
MARKER = ".openbc-docs-site"   # lists what a build wrote; only such a folder is rebuilt
MANY = 60                      # a folder with more pages than this is listed on its own page only

# what a published page must not show; 192.168.1.x is what examples use
PRIVATE = re.compile(r"(?i)[a-z]:\\+users\\+(?!<)[\w.-]+|/(?:home|Users)/(?!<|you\b)[\w.-]+/"
                     r"|(?<![\d.])(?:10\.\d+|172\.(?:1[6-9]|2\d|3[01])|192\.168(?!\.1\.))\.\d+\.\d+")
CSS = """\
:root { color-scheme: light dark; --bg:#fff; --ink:#1b1f24; --soft:#57606a; --rule:#d0d7de;
  --box:#f6f8fa; --link:#0757c2; }
@media (prefers-color-scheme: dark) {
  :root { --bg:#0d1117; --ink:#e6edf3; --soft:#9da7b3; --rule:#30363d; --box:#161b22; --link:#79b8ff; } }
* { box-sizing: border-box; }
body { margin:0 auto; max-width:54rem; padding:0 1rem 2rem; background:var(--bg); color:var(--ink);
  font:1rem/1.6 system-ui, sans-serif; overflow-wrap:break-word; }
a { color:var(--link); }
a:focus-visible, summary:focus-visible, [tabindex]:focus-visible { outline:3px solid var(--link); outline-offset:2px; }
.skip { position:absolute; left:-999rem; }
.skip:focus { position:static; }
header, footer { padding:.5rem 0; border-bottom:1px solid var(--rule); color:var(--soft); }
footer { margin-top:2rem; border-top:1px solid var(--rule); border-bottom:0; font-size:.875rem; }
summary { cursor:pointer; padding:.4rem 0; }
nav ul { margin:0 0 .5rem; }
[aria-current] { font-weight:bold; }
h1, h2, h3, h4 { line-height:1.25; margin:1.5em 0 .5em; }
h1 { font-size:1.7rem; margin-top:.8em; }
h2 { font-size:1.35rem; border-bottom:1px solid var(--rule); padding-bottom:.2em; }
h3 { font-size:1.15rem; }
img { max-width:100%; height:auto; }
code, pre { font-family:ui-monospace, Consolas, monospace; font-size:.9em; background:var(--box); border-radius:4px; }
code { padding:.1em .25em; }
pre { padding:.75rem; overflow-x:auto; line-height:1.45; overflow-wrap:normal; }
pre code { padding:0; font-size:1em; }
.table { overflow-x:auto; }
table { border-collapse:collapse; margin:1em 0; }
th, td { border:1px solid var(--rule); padding:.35rem .6rem; text-align:left; vertical-align:top;
  min-width:6rem; overflow-wrap:normal; }
th { background:var(--box); }
blockquote { margin:1em 0; padding:.1rem 1rem; border-left:4px solid var(--rule); background:var(--box); }
blockquote code, blockquote pre { background:var(--bg); }
.note { border-color:#2563eb; } .tip { border-color:#16a34a; } .important { border-color:#7c3aed; }
.warning { border-color:#d97706; } .caution { border-color:#dc2626; }
.label { font-weight:bold; }
li.task { list-style:none; }
@media print {
  body { max-width:none; font-size:10.5pt; background:#fff; color:#000; }
  nav, .skip { display:none; }
  a { color:#000; }
  a[href^="http"]::after { content:" (" attr(href) ")"; font-size:.8em; word-break:break-all; }
  pre { white-space:pre-wrap; overflow-wrap:anywhere; }
  .table { overflow:visible; }
  th, td { min-width:0; overflow-wrap:anywhere; }
  h1, h2, h3, h4 { break-after:avoid; }
  img, tr { break-inside:avoid; }
}
"""

FENCE = re.compile(r"( *)(`{3,}|~{3,})\s*([^`]*)$")
HEADING = re.compile(r" {0,3}(#{1,6})(?:\s+(.*?))??(?:\s+#+)?\s*$")
RULE = re.compile(r" {0,3}([-*_])( *\1){2,} *$")
ITEM = re.compile(r"( {0,3})([-*+]|\d{1,9}[.)])( +|$)(.*)$")
DELIMITER = re.compile(r" {0,3}\|?( *:?-+:? *\|)*( *:?-+:? *)\|? *$")
ALERT = re.compile(r"\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*$")


def esc(text):
    return html.escape(text, quote=True)


def slug(text):
    """GitHub's address of a heading, from the text a reader sees."""
    return re.sub(r"[^\w\- ]", "", text.strip().lower()).replace(" ", "-")


def cells(line):
    line = line.strip()
    line = line[1:] if line.startswith("|") else line
    line = line[:-1] if line.endswith("|") and not line.endswith("\\|") else line
    return [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", line)]


class Page:
    """One Markdown text as HTML. `link(url, image)` gives the address to write, or None."""

    def __init__(self, text, link):
        self.link, self.ids, self.seen, self.title, self.held = link, set(), {}, None, []
        lines = text.replace("\x00", "").expandtabs(4).split("\n")
        self.body = self.blocks(lines)

    # --- inside a line -------------------------------------------------------

    def hold(self, markup):
        self.held.append(markup)
        return f"\x00{len(self.held) - 1}\x00"

    def restore(self, text):
        while "\x00" in text:
            text = re.sub("\x00(\\d+)\x00", lambda m: self.held[int(m[1])], text)
        return text

    def anchor(self, match):
        self.ids.add(match[2])
        return self.hold(f'<a id="{match[2]}"></a>')

    def url(self, url, label, image=False, inside=False):
        """A link or picture. What has no safe address stays as words."""
        target = self.link(url, image)
        if image:
            if target is None or re.match(r"(?i)https?:", target):   # nothing is fetched from outside
                return self.span(f"[{label}]({url})" if target is None else f"[{label or url}]({url})",
                                 images=False)
            img = f'<img src="{esc(target)}" alt="{esc(label)}">'
            return self.hold(img if inside else f'<a href="{esc(target)}">{img}</a>')
        words = self.span(label, inside=True)
        return words if target is None else self.hold(f'<a href="{esc(target)}">{words}</a>')

    def span(self, text, inside=False, images=True):
        """Inline Markdown to HTML. What becomes markup is held aside, the rest is escaped."""
        def code(inner):
            inner = inner.replace("\n", " ")
            if inner[:1] == " " == inner[-1:] and inner.strip():
                inner = inner[1:-1]
            return self.hold(f"<code>{esc(inner)}</code>")

        token = re.compile(
            r"(?P<code>(?<!`)(`+)(?!`)((?:.|\n)+?)(?<!`)\2(?!`))"
            r"|(?P<comment><!--(?:.|\n)*?-->)"
            r'|(?P<anchor><a (?:id|name)="(?P<name>[\w.:-]+)">\s*</a>)'
            r"|(?P<br><br\s*/?>)"
            r"|<(?P<auto>https?://[^\s<>\x00]+)>"
            r"|(?P<escape>\\[!-/:-@\[-`{-~])"
            r"|(?P<image>!?)\[(?P<label>(?:`[^`]*`|\\.|!?\[[^\[\]]*\]\([^()\s]*\)|\[[^\[\]]*\]|[^\[\]`])*)\]"
            r"\(\s*(?P<url>(?:[^()\s]|\([^()\s]*\))*)(?:\s+\"[^\"]*\")?\s*\)"
            r"|(?P<bare>(?<![\w/\"=])https?://[^\s<>\x00)\]`]*[^\s<>\x00)\]`.,:;!?*_'\"])")

        def one(m):
            if m["code"]:
                return code(m[3])
            if m["comment"]:
                return ""
            if m["anchor"]:
                return self.anchor((None, None, m["name"]))
            if m["br"]:
                return self.hold("<br>")
            if m["escape"]:
                return self.hold(esc(m["escape"][1]))
            if m["auto"] or m["bare"]:
                url = m["auto"] or m["bare"]
                return self.hold(esc(url) if inside else f'<a href="{esc(url)}">{esc(url)}</a>')
            if m["image"] and images:
                return self.url(m["url"], m["label"], image=True, inside=inside)
            if inside:
                return m[0]
            return m["image"] + self.url(m["url"], m["label"])

        text = esc(token.sub(one, text))
        for pattern, tag in ((r"\*\*(?=\S)(.+?)(?<=\S)\*\*", "strong"),
                             (r"(?<![*\w])\*(?=[^\s*])(.+?)(?<=[^\s*])\*(?![*\w])", "em"),
                             (r"(?<!\w)_(?=[^\s_])(.+?)(?<=[^\s_])_(?!\w)", "em"),
                             (r"~~(?=\S)(.+?)(?<=\S)~~", "del")):
            text = re.sub(pattern, rf"<{tag}>\1</{tag}>", text, flags=re.S)
        text = re.sub(r"(?:  +|\\)\n", "<br>\n", text)
        return text if inside else self.restore(text)

    # --- blocks ----------------------------------------------------------------

    def heading(self, level, source):
        inner = self.restore(self.span(source))
        words = html.unescape(re.sub(r"<[^>]*>", "", inner)).strip()
        name, n = slug(words), self.seen.get(slug(words), 0)
        self.seen[name] = n + 1
        name = f"{name}-{n}" if n else name
        self.ids.add(name)
        if self.title is None and level == 1:
            self.title = words
        return f'<h{level} id="{esc(name)}">{inner}</h{level}>'

    def starts_block(self, line):
        item = ITEM.match(line)
        return bool(FENCE.match(line) or HEADING.match(line) or RULE.match(line)
                    or line.lstrip().startswith((">", "<!--"))
                    or item and item[4] and item[2] in ("-", "*", "+", "1.", "1)"))

    def blocks(self, lines, tight=False):
        out, i, n = [], 0, len(lines)
        while i < n:
            line = lines[i]
            if not line.strip():
                i += 1
            elif m := FENCE.match(line):
                indent, fence, code = len(m[1]), m[2], []
                i += 1
                while i < n and not (lines[i].strip().startswith(fence) and not lines[i].strip().strip(fence[0])):
                    code.append(lines[i][min(indent, len(lines[i]) - len(lines[i].lstrip(" "))):])
                    i += 1
                i += 1
                out.append(f'<pre tabindex="0"><code>{esc(chr(10).join(code))}</code></pre>')
            elif line.startswith("    "):
                code = []
                while i < n and (lines[i].startswith("    ") or not lines[i].strip()):
                    code.append(lines[i][4:])
                    i += 1
                out.append(f'<pre tabindex="0"><code>{esc(chr(10).join(code).rstrip())}</code></pre>')
            elif line.lstrip().startswith("<!--"):
                rest = "\n".join(lines[i:])
                end = rest.find("-->")
                if end < 0:
                    break
                used = rest[:end].count("\n")
                after = lines[i + used].split("-->", 1)[1]
                i += used + 1
                if after.strip():
                    lines = lines[:i] + [after.strip()] + lines[i:]
                    n += 1
            elif m := HEADING.match(line):
                out.append(self.heading(len(m[1]), m[2] or ""))
                i += 1
            elif RULE.match(line):
                out.append("<hr>")
                i += 1
            elif line.lstrip().startswith(">"):
                quoted = []
                while i < n and lines[i].strip() and (lines[i].lstrip().startswith(">")
                                                      or not self.starts_block(lines[i])):
                    quoted.append(re.sub(r"^ *> ?", "", lines[i]))
                    i += 1
                if m := ALERT.match(quoted[0]):
                    kind = m[1].lower()
                    out.append(f'<blockquote class="{kind}"><p class="label">{m[1].title()}</p>\n'
                               f"{self.blocks(quoted[1:])}\n</blockquote>")
                else:
                    out.append(f"<blockquote>\n{self.blocks(quoted)}\n</blockquote>")
            elif ITEM.match(line):
                i, markup = self.items(lines, i)
                out.append(markup)
            elif "|" in line and i + 1 < n and DELIMITER.match(lines[i + 1]) and \
                    len(cells(line)) == len(cells(lines[i + 1])):
                head = cells(line)
                align = [{(True, True): "center", (False, True): "right"}.get(
                    (c.startswith(":"), c.endswith(":"))) for c in cells(lines[i + 1])]
                i += 2
                rows = []
                while i < n and lines[i].strip() and "|" in lines[i]:
                    rows.append((cells(lines[i]) + [""] * len(head))[:len(head)])
                    i += 1

                def row(tag, values):
                    return "<tr>" + "".join(
                        f"<{tag}" + (f' style="text-align:{a}"' if a else "") + f">{self.span(v)}</{tag}>"
                        for v, a in zip(values, align)) + "</tr>"
                out.append('<div class="table" tabindex="0"><table>\n<thead>' + row("th", head)
                           + "</thead>\n<tbody>\n" + "\n".join(row("td", r) for r in rows)
                           + "\n</tbody></table></div>")
            else:
                text = [line.lstrip()]
                i += 1
                level = 0
                while i < n and lines[i].strip():
                    if m := re.match(r" {0,3}(=+|-+) *$", lines[i]):
                        level = 1 if m[1][0] == "=" else 2
                        i += 1
                        break
                    if self.starts_block(lines[i]) or (
                            "|" in lines[i] and i + 1 < n and DELIMITER.match(lines[i + 1])):
                        break
                    text.append(lines[i].lstrip())
                    i += 1
                if level:
                    out.append(self.heading(level, "\n".join(text)))
                    continue
                words = self.span("\n".join(text))
                if words.strip():
                    out.append(words if tight else f"<p>{words}</p>")
        return "\n".join(out)

    def items(self, lines, i):
        """A list from lines[i]: (the line after it, its HTML)."""
        first = ITEM.match(lines[i])
        ordered = first[2][0].isdigit()
        items, loose, n = [], False, len(lines)
        while i < n:
            m = ITEM.match(lines[i])
            if not m or m[2][0].isdigit() != ordered or RULE.match(lines[i]):
                break
            space = len(m[3]) if 0 < len(m[3]) < 5 else 1
            width = len(m[1]) + len(m[2]) + space
            item = [lines[i][width:]]
            i += 1
            while i < n:
                line = lines[i]
                if not line.strip():
                    item.append("")
                elif len(line) - len(line.lstrip(" ")) >= width:
                    item.append(line[width:])
                elif item[-1] and not ITEM.match(line) and not self.starts_block(line):
                    item.append(line.lstrip())
                else:
                    break
                i += 1
            gap = False
            while item and not item[-1]:
                item.pop()
                gap = True
            # loose: a blank line between items, or between an item's own blocks
            after = ITEM.match(lines[i]) if i < n else None
            loose |= gap and bool(after) and after[2][0].isdigit() == ordered
            fenced = False
            for k, line in enumerate(item[:-1]):
                fenced ^= bool(FENCE.match(line))
                if not line and not fenced and item[k + 1] and not item[k + 1].startswith(" "):
                    loose = True
            items.append(item)
        out = []
        for item in items:
            box = ""
            if item and (m := re.match(r"\[([ xX])\] +", item[0])):
                box = "\u2610 " if m[1] == " " else "\u2611 "
                item[0] = item[0][m.end():]
            inner = self.blocks(item, tight=not loose)
            inner = inner.replace("<p>", "<p>" + box, 1) if box and inner.startswith("<p>") else box + inner
            out.append(f'<li class="task">{inner}</li>' if box else f"<li>{inner}</li>")
        tag = "ol" if ordered else "ul"
        start = f' start="{int(first[2][:-1])}"' if ordered and int(first[2][:-1]) != 1 else ""
        return i, f"<{tag}{start}>\n" + "\n".join(out) + f"\n</{tag}>"


# --- the site ----------------------------------------------------------------

def listing(root):
    """Every file and folder of the repository that a link may name, spelled as on disk."""
    files, folders = set(), {""}
    for path, names, found in os.walk(root):
        names[:] = sorted(d for d in names if d not in (".git", "__pycache__") and not
                          (path == root and d.startswith("build")))
        base = os.path.relpath(path, root).replace(os.sep, "/")
        base = "" if base == "." else base + "/"
        folders.update(base + d for d in names)
        files.update(base + f for f in found)
    return files, folders


def commit_of(root):
    """(hash or None, what a page says about it)."""
    def git(*args):
        return subprocess.run(["git", "-C", root, *args], capture_output=True, text=True,
                              encoding="utf-8", check=True).stdout.strip()
    try:
        if not os.path.samefile(git("rev-parse", "--show-toplevel"), root):
            return None, "an unknown commit"
        full = git("rev-parse", "HEAD")
        said = f"commit {full[:8]} of {git('log', '-1', '--format=%cs')}"
        if git("status", "--porcelain", "--", "docs", *TOP):
            said += ", with changes that are not committed"
        return full, said
    except (OSError, subprocess.CalledProcessError):
        return None, "an unknown commit"


def render(root):
    """({output path: bytes}, [what stops a build as (page, what)])."""
    files, folders = listing(root)
    full, built_from = commit_of(root)
    sources = sorted(f for f in files if f in TOP or f.startswith("docs/") and f.endswith(".md"))
    out_of = {}                                  # source (file or folder) -> page
    for source in sources:
        if source in TOP:
            out_of[source] = TOP[source]
        else:
            folder, name = posixpath.split(source[len("docs/"):])
            out_of[source] = posixpath.join(folder, "index.html" if name == "README.md" else name[:-3] + ".html")
    index_of = {}                                # folder under docs -> the source of its index
    for source in sources:
        if source.startswith("docs/"):
            folder = posixpath.dirname(source)
            while folder != "docs":
                index_of.setdefault(folder, folder + "/README.md")
                folder = posixpath.dirname(folder)
    index_of["docs"] = "docs/README.md"
    made = {}                                    # folders without a README get a list of their pages
    for folder, source in sorted(index_of.items()):
        if source not in out_of:
            made[source] = folder
            out_of[source] = posixpath.join(folder[len("docs/"):], "index.html")
    if len(set(out_of.values())) != len(out_of):
        raise SystemExit("two pages would get the same file name (README.md beside index.md?)")

    broken, anchors, copies = [], [], set()

    def linker(source):
        here = out_of[source]

        def relative(page):
            return quote(posixpath.relpath(page, posixpath.dirname(here) or "."))

        def link(url, image):
            url = url.strip("<>")
            if re.match(r"(?i)(https?|mailto):", url):
                return url
            if re.match(r"[\x00-\x20]*[^/?#]*:", url) or url.startswith(("/", "\\")) or "\x00" in url:
                return None                      # any other scheme, or not inside the site
            path, mark, fragment = url.partition("#")
            path = unquote(path)
            if path:
                target = posixpath.normpath(posixpath.join(posixpath.dirname(source), path))
                target = "" if target == "." else target
            else:
                target = source
            if target in index_of:
                target = index_of[target]
            if target in out_of:
                page = "" if target == source and not path else relative(out_of[target])
                if fragment:
                    anchors.append((source, url, target, unquote(fragment)))
                return page + mark + fragment if page or mark else relative(here)
            if target in files or target in folders:
                if target.startswith("docs/") and target in files:
                    copies.add(target)
                    return relative(target[len("docs/"):]) + mark + fragment
                kind = "tree" if target in folders else "blob"
                return f"{SOURCE}/{kind}/{full or 'main'}/{quote(target)}{mark}{fragment}"
            broken.append((source, f"leads nowhere: {url}"))
            return None
        return link

    pages = {}
    for source in sources + sorted(made):
        if source in made:
            folder = made[source]
            below = sorted(s for s in out_of if s != source and (
                posixpath.dirname(s) == folder
                or s.endswith("/README.md") and posixpath.dirname(posixpath.dirname(s)) == folder))
            text = f"# {posixpath.basename(folder)}\n\n" + "".join(
                f"- [{posixpath.relpath(s, folder)}]({quote(posixpath.relpath(s, folder))})\n" for s in below)
        else:
            with open(os.path.join(root, source), encoding="utf-8-sig") as f:
                text = f.read()
            broken += [(source, f"shows {m[0]}") for m in PRIVATE.finditer(text)]
        pages[source] = Page(text, linker(source))
    for source, url, target, fragment in anchors:
        if fragment not in pages[target].ids:
            broken.append((source, f"leads nowhere: {url}"))

    titles = {s: p.title or posixpath.basename(s)[:-3] for s, p in pages.items()}
    for source in made:
        titles[source] = posixpath.basename(made[source])

    def href(here, source):
        return quote(posixpath.relpath(out_of[source], posixpath.dirname(here) or "."))

    def navigation(source):
        """Only the pages of this page's section: its folder, the folders below and above."""
        if source in TOP or posixpath.dirname(source) == "docs":
            return ""
        here, folder = out_of[source], posixpath.dirname(source)
        beside = sorted(s for s in pages if posixpath.dirname(s) == folder and s != index_of[folder])
        below = sorted(index_of[d] for d in index_of if posixpath.dirname(d) == folder)
        shown = [index_of[folder]] + ([] if len(beside) > MANY else beside) + below
        items = "\n".join(
            f'<li><a href="{href(here, s)}"' + (' aria-current="page"' if s == source else "")
            + f">{esc(titles[s])}</a></li>" for s in shown)
        return (f"<nav aria-label=\"This section\"><details><summary>Pages in "
                f"{esc(titles[index_of[folder]])}</summary>\n<ul>\n{items}\n</ul></details></nav>\n")

    def trail(source):
        here = out_of[source]
        crumbs = [f'<a href="{href(here, "docs/README.md")}">OpenBC documentation</a>']
        if source.startswith("docs/"):
            parts = source.split("/")[:-1]
            for end in range(2, len(parts) + 1):
                index = index_of["/".join(parts[:end])]
                if index != source:
                    crumbs.append(f'<a href="{href(here, index)}">{esc(titles[index])}</a>')
        return " / ".join(crumbs)

    output = {"style.css": CSS.encode()}
    stamp = esc(built_from)
    if full:
        stamp = f'<a href="{SOURCE}/commit/{full}">{stamp}</a>'
    for source, page in pages.items():
        here = out_of[source]
        style = quote(posixpath.relpath("style.css", posixpath.dirname(here) or "."))
        output[here] = (
            '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta http-equiv="Content-Security-Policy" content="script-src \'none\'; object-src \'none\'; '
            'base-uri \'none\'; form-action \'none\'">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
            f"<title>{esc(titles[source])} - OpenBC</title>\n"
            f'<link rel="stylesheet" href="{style}">\n</head>\n<body>\n'
            '<a class="skip" href="#text">Skip to the page text</a>\n'
            f"<header>{trail(source)}</header>\n{navigation(source)}"
            f'<main id="text">\n{page.body}\n</main>\n'
            f"<footer>Built from {stamp}.</footer>\n</body>\n</html>\n").encode("utf-8")
    for name in sorted(copies):
        with open(os.path.join(root, name), "rb") as f:
            data = f.read()
        # by kind, not by what is refused: a browser runs scripts in more kinds than one
        if os.path.splitext(name)[1].lower() not in COPIED:
            raise SystemExit(f"{name}: not copied into a website: only {', '.join(sorted(COPIED))}")
        why = why_not_svg(data) if name.lower().endswith(".svg") else None
        if why:
            raise SystemExit(f"{name}: not copied into a website: {why}")
        place = name[len("docs/"):]
        if place in output:
            raise SystemExit(f"{name}: the build writes a file of its own with that name")
        output[place] = data
    # Names that could not all be written, found now rather than half way through: the
    # list's own name anywhere in a path, and a folder with the name of a file.
    written = {place.lower() for place in output}
    for place in sorted(output):
        parts = place.lower().split("/")
        if MARKER in parts:
            raise SystemExit(f"{place}: the build keeps its list under the name {MARKER}")
        for end in range(1, len(parts)):
            if "/".join(parts[:end]) in written:
                raise SystemExit(f"{place}: the build writes a file where this needs a folder")
    return output, sorted(set(broken))


# The kinds of file a page may bring along.
COPIED = frozenset(".csv .gif .jpeg .jpg .json .png .svg .toml .tsv .txt .webp".split())

# What a copied drawing may be made of: what draw.io writes, and plain shapes.
SVG = "http://www.w3.org/2000/svg"
SVG_ELEMENTS = frozenset("circle defs desc ellipse g image line path polygon polyline rect svg "
                         "text title tspan".split())
SVG_ATTRIBUTES = frozenset(
    "content cx cy d data-cell-id dominant-baseline fill fill-opacity font-family font-size "
    "font-style font-weight height id opacity points pointer-events preserveAspectRatio r rx ry "
    "stroke stroke-dasharray stroke-linecap stroke-linejoin stroke-miterlimit stroke-opacity "
    "stroke-width style text-anchor text-decoration transform version viewBox width x x1 x2 y "
    "y1 y2".split()) | {"http://www.w3.org/1999/xlink href", "href"}


def why_not_svg(data):
    """Why a picture isn't copied, or None. A picture opened by itself is a page of its own,
    so only what is known to do nothing gets through, whatever prefix it is written with."""
    def refuse(what):
        raise ValueError(what)

    def element(name, attributes):
        space, _, local = name.rpartition(" ")
        if space != SVG or local not in SVG_ELEMENTS:
            refuse(f"the element {local}")
        for attribute, value in attributes.items():
            if attribute not in SVG_ATTRIBUTES:
                refuse(f"the attribute {attribute.rpartition(' ')[2]}")
            if attribute.endswith("href") and not value.startswith("data:image/"):
                refuse("a link out of the picture")
            if attribute != "content" and (        # draw.io's own copy of the drawing: text
                    "\\" in value or "@import" in value
                    or re.search(r"(?i)url\(\s*(?![\s\"']*#)", value)):
                refuse(f"a style that may load something, in {attribute.rpartition(' ')[2]}")

    parser = expat.ParserCreate(namespace_separator=" ")
    parser.StartElementHandler = element
    parser.ProcessingInstructionHandler = lambda target, text: refuse(f"the instruction {target}")
    parser.StartDoctypeDeclHandler = \
        lambda name, system, public, subset: subset and refuse("a document type of its own")
    try:
        parser.Parse(data, True)
    except ValueError as what:
        return str(what)
    except expat.ExpatError as error:
        return f"not XML ({error})"
    return None


# --- writing it ----------------------------------------------------------------

def inside(folder, name):
    """The path of `name` in `folder`; stops if a link or a .. would lead out of it."""
    path = os.path.join(folder, *name.split("/"))
    base = os.path.realpath(folder)
    if os.path.commonpath([base, os.path.realpath(path)]) != base or os.path.realpath(path) == base:
        raise SystemExit(f"{name}: leads out of {folder}")
    return path


def write(out, output, root):
    out = os.path.realpath(out)
    source = os.path.realpath(root)
    for keep in [source] + [os.path.join(source, d) for d in ("docs", "src", "tools", "tests", "data", ".git")]:
        holds = os.path.normcase(os.path.commonpath([out, keep])) if \
            os.path.splitdrive(out)[0].lower() == os.path.splitdrive(keep)[0].lower() else None
        if holds == os.path.normcase(out) or keep != source and holds == os.path.normcase(keep):
            raise SystemExit(f"{out} holds or is part of the repository: choose another folder")
    old = []
    if os.path.exists(out):
        if not os.path.isdir(out):
            raise SystemExit(f"{out} is not a folder")
        marker = os.path.join(out, MARKER)
        if os.path.isfile(marker):
            with open(marker, encoding="utf-8") as f:
                old = f.read().splitlines()
        elif os.listdir(out):
            raise SystemExit(f"{out} is not empty and was not made by this program: nothing changed")
    # Every path is looked at before anything is removed or listed: a file made by hand
    # must neither be lost nor get onto the list of what a later build may remove.
    def identity(path):
        found = os.stat(path)
        return found.st_dev, found.st_ino

    own = {identity(path) for path in (inside(out, name) for name in old) if os.path.isfile(path)}
    emptied = set()                              # folders an earlier build made
    for name in old:
        while "/" in name:
            name = posixpath.dirname(name)
            path = inside(out, name)
            if os.path.isdir(path):
                emptied.add(identity(path))

    def goes(path):
        """Whether removing what the earlier build wrote takes this away."""
        if os.path.isdir(path):
            return identity(path) in emptied and all(
                goes(os.path.join(path, n)) for n in os.listdir(path))
        return identity(path) in own

    for name in [MARKER] + sorted(output):
        path = inside(out, name)
        parts = name.split("/")
        for above in (inside(out, "/".join(parts[:end])) for end in range(1, len(parts))):
            if os.path.isfile(above) and identity(above) not in own:
                raise SystemExit(f"{above} is a file where a folder belongs: nothing changed")
        if name == MARKER or not os.path.exists(path):
            continue
        # a folder where a file belongs has to go by itself, a file has to be our own
        if not goes(path):
            raise SystemExit(f"{path} is already there and was not made by this program: "
                             "nothing changed")
    os.makedirs(out, exist_ok=True)
    folders = set()
    for name in old:                             # only what an earlier build wrote
        path = inside(out, name)
        if os.path.isfile(path):
            os.remove(path)
        while "/" in name:
            name = posixpath.dirname(name)
            folders.add(name)
    for name in sorted(folders, key=len, reverse=True):
        path = inside(out, name)
        if os.path.isdir(path) and not os.listdir(path):
            os.rmdir(path)
    # the list first: a build that stops half way can be run again
    with open(inside(out, MARKER), "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(name + "\n" for name in sorted(output)))
    for name, data in sorted(output.items()):
        path = inside(out, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("out", help="a new or empty folder, or one that an earlier build made")
    parser.add_argument("--root", default=ROOT, help="the repository to read (default: this one)")
    parser.add_argument("--preview", action="store_true",
                        help="build although a check fails, to look at the pages; not to be served")
    args = parser.parse_args(argv)
    root = os.path.abspath(args.root)
    output, broken = render(root)
    for page, what in broken:
        print(f"{page}: {what}", file=sys.stderr)
    if broken and not args.preview:
        print(f"{len(broken)} failed check(s), nothing was written", file=sys.stderr)
        return 1
    write(args.out, output, root)
    print(f"{sum(n.endswith('.html') for n in output)} pages written to {os.path.abspath(args.out)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
