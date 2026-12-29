# How to write OpenBC documentation

Write so that someone hosting a game for friends can follow you on the first try. We follow the
[Microsoft Writing Style Guide](https://learn.microsoft.com/style-guide/welcome/) and sort pages the way
[Diátaxis](https://diataxis.fr/) does. This page says what that means here.

## Pick one page type

A page does one job. If you need a second, write a second page and link to it.

| Type | The reader wants to | Title looks like | Sections |
|---|---|---|---|
| Quickstart | get something working the first time | `Quickstart: host a game on Windows` | what you get, prerequisites, numbered steps, check that it works, next steps |
| How-to | reach one goal | `Keep your server off the public list` | when you need it, prerequisites, steps, check, related |
| Concept | understand something | `How openbc-server is put together` | one-paragraph answer, diagram if it helps, subsections, next steps |
| Reference | look something up | `Command-line options` | one line on scope, then tables in the order of the thing described |
| Troubleshooting | fix a symptom | `A friend can't connect` | the symptom as the reader sees it, causes from most to least likely, each with its fix |

## Voice

- Say "you" to the reader and "the server" for openbc-server. Use contractions.
- Put the answer first. The first sentence says what the page means for the reader.
- Put the condition before the instruction: "To stay off the list, start it with `--no-master`."
- Use short sentences and everyday words. Cut what the reader doesn't need.
- Use sentence case in titles and headings, without a full stop.

## Words

Use one word for one thing.

| Say | Meaning | Don't say |
|---|---|---|
| server | openbc-server | host, daemon |
| original server | the game's own server | stock dedi |
| stock game | an unchanged Bridge Commander 1.1 | vanilla client |
| host | the person who runs a server | admin, operator |
| player | a person in a game | client (except in protocol pages) |
| seat | one of the server's places for a player | slot |
| master server | a public list of running games | GameSpy |
| manifest | the fingerprints of the game files a player must have | hash file |

## Formatting

- Commands go in code blocks with a language. Show what to replace as `<like-this>`, and say what to put there.
- Run every command as written before you publish it.
- Use `> [!NOTE]`, `> [!IMPORTANT]` and `> [!CAUTION]`. At most one or two on a page.
- Make link text say where the link goes. Never "here".
- File names are lowercase with hyphens: `run-as-a-service.md`.
- Keep a page readable in a few minutes. Split it when it isn't.
- Say at the bottom what the page applies to.

## Truth

- Check each statement against the code, `--help`, a test or a record, not against another page.
- Say what's measured, what's read from the source and what's only planned. Leave out what was never built, or mark it
  "planned".
- Don't write counts that go stale (tests, files, ships checked). Link to the record that has them.
- Options and settings pages are held to the code by a test. Change them together with the code.

## What never goes in

The repository is public. Leave out people's names (say "the owner" or "a contributor"), machine names, IP addresses,
paths from your computer, and text or data copied from the game or from mods.

## Diagrams

Draw with [draw.io](https://www.drawio.com/) and commit the `.drawio.svg` file, which shows on GitHub and opens again
in draw.io. Put it in an `images` folder next to its page. Draw only what a picture says better than a paragraph.

- **How it's built:** a cloud-architecture diagram: grouped areas, one card with an icon for each part.
- **How it happens:** a process diagram: a flowchart or swimlanes, read from top to bottom.

| Colour | Means |
|---|---|
| Blue `#2563eb` | players |
| Violet `#7c3aed` | on the internet |
| Green `#16a34a` | inside the server |
| Amber `#d97706` | files the server reads |
| Teal `#0d9488` | what the server writes or sends out to be kept |

- A dashed border means optional or off by default.
- Icons are [Phosphor](https://phosphoricons.com/) duotone.
- Connectors are at right angles, and never cross text.
- Turn off **Formatted text** and **Word wrap** on labels, so that text stays text in the SVG.
- Use a white page background, so the drawing reads in light and dark mode.
- The file needs a `<title>` and a `<desc>` for screen readers. draw.io removes them when it saves, so add them again.
- Before you commit, open the SVG in a browser and look for overlaps and cut text.
