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
| Technical paper | challenge one statement in detail | `How a shot meets a shield` | [the parts below](#technical-papers) |

## Layers

Say one thing first, and put detail where the reader can reach it but doesn't have to read it.

| Page | Keep at the top | Move below or to another page |
|---|---|---|
| First game | prerequisites, one route, the visible success, one link for failure | optional options, architecture, protocol |
| Hosting | the exact input, its effect, how to check it and how to undo it | service details for one system |
| Player help | the symptom in the player's words and the next action | log terms and packet names |
| Explanation | one chain of cause and one exception that surprises | long formulas |
| Reference | every key, range, unit, default and what wins | links to the tasks that use them |

## Technical papers

A paper covers one claim. It has these parts, each short:

1. Claim and scope, starting with two sentences a player understands.
2. Words and state: fields, units, who writes them, when they reset.
3. Control: who requests, checks, changes, passes on and sees.
4. Order and mechanism, including what is refused.
5. Numbers, with a worked example.
6. Why: a decision, a compatibility need, a tradeoff, inference or unknown.
7. Evidence for each main statement, with what speaks against it.
8. Interactions, such as a late joiner or a bad link.
9. How to reproduce it, and its limits.
10. Which pages it affects and what would reopen it.

A short true paper is better than a long guess. Where nothing is known, say so and name the next experiment.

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

### Label the evidence

Make it plain which of these a statement is: what the code does, what a test of ours expects, what was seen on the
original, what's confirmed by comparison, inference, or unknown. Never give the original's makers an intention they
didn't record. See [Review a behavioral claim](evidence-review.md).

### One quantitative claim

A number needs all of this, in a table or a short list:

| Part | Example |
|---|---|
| Claim | openbc-server counts torpedo damage for at most one shot every 0.3 s on average from a ship |
| Unit and boundary | seconds; up to eight shots may arrive at once |
| Example | eight at once count; after that, a ninth counts 0.3 s later |
| Source | code: `do_game_message` in [server_dispatch.c](../../src/server/server_dispatch.c) |
| Compared with the original | no limit known there |
| Not known | whether a stock ship can reach it |

### Keep it from going stale

- Point to code with a file path and a name, not a line number.
- Point to a check's page for its status. Don't copy the status or a total.
- A paper names the commit it was read at.
- Describe only what's in `main`. For something on the way, leave a `<!-- to revisit when in main: ... -->` comment.
- Keep headings stable, because other pages link to them. If you rename one, fix every link.
- When behaviour changes, change the pages that describe it in the same pull request.

## What never goes in

The repository is public. Leave out people's names (say "the owner" or "a contributor"), machine names, real IP
addresses (use `127.0.0.1` or `<address>`), paths from your computer, and text or data copied from the game or from mods.

Before you publish, check the page against [Handle evidence and contributed data](clean-room.md): no decompiled code, no
addresses of the original program, no download links for the game or mods. Don't use pictures of the game.

## Screenshots

Use one only when words can't do it, such as finding a button in Windows. Crop it, remove names and addresses, note the
version it shows and what would make it out of date. Commands, messages, settings and folder trees are text.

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

### What a diagram may carry

- A diagram never carries anything alone. Put the same steps in text or a table beside it, and describe it in the alt
  text.
- Every arrow has its own verb. Messages, dependencies and order look different.
- Where there are different outcomes, label the conditions and show failure and recovery.
- Use one kind per question: places and programs for where something runs, lanes for order between those taking part,
  states for a life cycle, a table for who's responsible.
- Shape and words say what colour says.

### Charts

Give the unit on each axis, the build and conditions measured, and the figures in a table too. Don't draw a line
through conditions that weren't measured.

### Check it on a phone

A wide or tall drawing shrinks to the width of the page, and its labels with it. A label's shown size is its size times
the shown width divided by the drawing's width: 12 px in a drawing 720 wide is under 6 px on a screen 340 wide. Look at
it at 340 and 768 pixels wide, on a desktop, at 200% zoom, in grayscale, with light and dark surroundings and printed.
Check that you can reach its links with the keyboard. If labels can't be read, split it, lay it out again for narrow
screens, or link the full size and rely on the text.
