# Handle evidence and contributed data

You may read how the original works, but you write OpenBC's code yourself and commit nothing copied from the game, its
mods or a decompilation. The repository is public, so what you add must also name nobody.

## The rule today

OpenBC once had stricter "clean room" rules. They were removed on 2026-12-27, in commit `c483f140`. This page keeps its
old file name; what applies now is below.

| You may | You may not |
|---|---|
| Read the game's scripts and a decompiled reference to learn behaviour | Paste original or decompiled code into the repository, an issue or a pull request |
| Describe a behaviour or a format in your own words | Commit game or mod files, or text or pictures copied from them |
| Record what you measured: packets, positions, timings, results | Name an address or a decompiler's label of the original program |
| Name the source function a rule was read in, as the [validation rules](../validation/README.md#rules-of-the-original) do | Link to downloads of the game or of mods, or suggest their makers are involved |

The validation records read the reference [STBC-DECOMP](https://github.com/Belorisa/STBC-DECOMP) at a named commit.
It's read to learn behaviour; no code is taken from it.

[`tests/test_no_addresses.py`](../../tests/test_no_addresses.py) fails when a tracked text file names an address or a
label. The online build doesn't run it, so run `make test-lab` yourself.

Ship figures and hull shapes in [`data/`](../../data) are the exception to "nothing from the game": they are numbers
taken from the game's scripts by [`tools/scrape_bc.py`](../../tools/scrape_bc.py) or measured on the running game. Add
numbers the server needs, not scripts, models, sounds or prose.

Data that a tool makes from a game's or a mod's own files, such as hull shapes read from models, stays on your PC. Don't
push it, not even on a side branch.

## Say where it comes from

Name the source of every protocol or game rule: a packet capture, a measurement on the original, a game script, a
reading of the reference, or a page in `docs/`. See [Review a behavioral claim](evidence-review.md).

## Redact before you share

| Leave out | Write instead |
|---|---|
| People's names and player names | "the owner", "a contributor", Alpha and Bravo |
| Machine names, user folders, drive paths | a relative path |
| Real IP addresses | `127.0.0.1` or `<address>` |
| Chat, passwords, keys, tokens | nothing |

Logs hold addresses, names and chat. A `--record` file holds what players sent, chat included.

## Recordings

Large recordings stay outside the repository. Commit the row in the records, with what was run, both builds, what came
out and where the evidence lies relative to the lab's build folder. A result that didn't match is kept too.

## When you're unsure

Don't commit it. Ask in an [issue](https://github.com/SandboxServers/OpenBC/issues/new/choose), describing the material
without attaching it. If something that shouldn't be public is already in the repository or an issue, follow
[SECURITY.md](../../SECURITY.md) and don't repeat it.

*Applies to the main branch. This is the project's working rule, not legal advice.*
