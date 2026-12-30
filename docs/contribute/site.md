# Build the documentation website

`tools/docs_site.py` turns these pages into a website you can copy to any web server or open from disk. The Markdown
stays the one source. It needs Python 3 and nothing else; with Git, each page says which commit it was built from.

## Build

1. Check out the commit you want to publish. It should be on GitHub, because links to code point there.
2. Build into a new folder, named after the commit:

   ```bash
   python tools/docs_site.py <folder>/<commit>
   ```

   The folder must be new, empty or one that this program made. Keep it outside the repository.
3. Open `<folder>/<commit>/index.html` and read a few pages, on a wide and on a narrow window.
4. Point your web server at the new folder.

The build stops without writing anything if a link or a heading it names doesn't exist, or if a page shows a user's
folder or an address of a private network. Fix the page. To look at the pages meanwhile, add `--preview`, and don't
serve that folder.

That check is narrow: it passes addresses that start with `192.168.1.`, which the examples use, and a home folder with
nothing after its name. It doesn't look for passwords, keys or material from the game. Check for all of these when you
[review the change](review.md).

## Roll back

Keep the previous folder. To go back, point your web server at it again. Delete older folders yourself when you no
longer want them.

## What becomes what

| In the repository | On the website |
|---|---|
| `docs/README.md` | `index.html`, the first page |
| any other `README.md` under `docs/` | that folder's `index.html` |
| `README.md`, `CONTRIBUTING.md`, `SECURITY.md` | `readme.html`, `contributing.html`, `security.html` |
| pictures and records under `docs/` that a page links | copied |
| links to code and other files | GitHub, at the built commit |

## What Markdown it understands

Headings, lists, tables, code blocks, quotes and alerts, links, pictures, bold and italics. Of HTML only comments,
`<br>` and an empty `<a id="..."></a>` work; anything else shows as text. If a page needs more, add it to
`tools/docs_site.py` with a case in `tests/test_docs_site.py`.

*Applies to the main branch. There are no releases yet.*
