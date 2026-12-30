# Prepare and support a release

There is no release yet, and no release tag. This page separates what the tools do today from what a first release still
needs decided.

## What a host gets today

- **Windows:** one download from the newest good run of the [online build](../../azure-pipelines.yml). See
  [the quickstart](../host/quickstart-windows.md).
- **Linux:** a clone, built locally, as [the quickstart](../host/quickstart-linux.md) says.

The online build's download holds the programs, `data/`, `manifests/`, `server.toml` and the license files. It isn't a
release, and it's kept only for a while. `--version` prints the commit it was built from.

## Pair the program with its data

Program, `data/`, `manifests/` and `server.toml` belong to one commit. Record that commit, and keep the whole working
folder of the last good version, so a host can [roll back](../host/upgrade-and-roll-back.md).

## Freeze the evidence

A release is what makes a closed check's page say **Final**. On the lab PC, from a tree without uncommitted changes to
code, data, tests, tools or records:

```bash
python tools/validation_pages.py release <name>
```

It checks the records, asks again which closed checks still hold at this commit and adds them to
`docs/validation/releases.csv`. It stops when a check that was final on the last release isn't confirmed any more. Show
it again, or name it with `--drop <check-id>`, and say so in the release notes. No release has been recorded this way
yet.

Then commit `releases.csv`, `standing.csv` and the generated pages together.

Before that, take [AUDIT-04](../validation/audits.md), the last pass over what changed.

## Compatibility notice

For each release, state:

- the commit and the game version it was checked against;
- what's proven, and what's known to differ ([Where it stands](../validation/STATUS.md));
- changes to settings, options or data that a host has to act on;
- dropped proofs, by check;
- systems that were built but not used by a person.

## Not decided yet

Version names, one downloadable bundle per system, signing, how long an old release gets fixes, and who approves a
release. Don't promise any of these until the owner decides.

*Applies to the main branch. The release command was read from `tools/validation_pages.py`, not run.*
