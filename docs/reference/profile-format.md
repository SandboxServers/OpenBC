# Profile metadata and schema

The server has no profile ID: which game it's set up for is decided only by the ship data folder and the manifest you
give it.

This page is what the loaders read at main `b1a00877`:
[`ship_data.c`](../../src/shared/game/ship_data.c) (`bc_registry_load_dir`) and
[`manifest.c`](../../src/shared/checksum/manifest.c) (`bc_manifest_load`). A single named profile is an idea, not
something the server has.

## The two parts

| Part | Chosen with | Says about itself | Used by the server |
|---|---|---|---|
| Ship data folder | `--data`, `[data] registry` | `version` in its `manifest.json` | The lists `ships` and `projectiles`. `version` isn't read. |
| File manifest | `--manifest`, `[data] manifest` | `meta` with a name and the tool that made it, and `version_string` | `version_string`, its hash and the `directories` list. `meta` isn't read. |

For the stock game, the folder is `data/vanilla-1.1/` and the manifest is `manifests/vanilla-1.1.json`. Nothing checks
that the two you name belong together.

## Where the data comes from

The data files are made by the scripts in [`tools/`](../../tools), mostly from an installed game's scripts. Figures
that no script holds, such as hull shapes, were measured on the running original. The files don't record which source
each figure came from. The manifest is made from a game installation; it holds names and fingerprints, no file
contents.

## How the folder is loaded

The fields of each file are listed in [Ship data](ship-data.md).

| Case | What happens |
|---|---|
| No `manifest.json` | The server doesn't start. |
| A listed ship without `ship.json` | The ship is left out, without a message. |
| A listed ship without `serialization.json` | Its systems are sent in list order. |
| A listed projectile file that's missing | Left out, without a message. |
| No ships loaded | The server doesn't start. |
| More than 255 ships or projectiles | The server doesn't start. |
| A ship without `hull.json` | It is hit as a ball. |
| A `hull.json` that isn't a hull shape | The server says so and the ship is hit as a ball. |

Because a missing ship is skipped silently, compare the count in `Damage authority: server (... ships, ...)` with what
you expect.

## What isn't recorded

- No profile ID, loader version or schema version that the server checks.
- No date or build of the game the data was taken from.
- No list of what a set leaves out, such as a mod's rules.

## Related

- [Version and platform matrix](compatibility.md)
- [How the server checks files and knows the ships](../how-it-works/file-checks-and-data.md)

*Applies to the main branch. There are no releases yet.*
