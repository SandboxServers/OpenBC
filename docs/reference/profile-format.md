# Profile metadata and schema

The server has no profile ID: which game it's set up for is decided only by the ship data folder and the manifest you
give it.

This page is what the loaders read at main `03f857ca`:
[`ship_data.c`](../../src/shared/game/ship_data.c) (`bc_registry_load_dir`) and
[`manifest.c`](../../src/shared/checksum/manifest.c) (`bc_manifest_load`). A single named profile is an idea, not
something the server has.

## The two parts

| Part | Chosen with | Says about itself | Used by the server |
|---|---|---|---|
| Ship data folder | `--data`, `[data] registry` | `version` in its `manifest.json` | The lists `ships` and `projectiles`, the optional `timings`, `maps/` and `gamemodes/`. `version` says whether the stock missions are known without a file, and `modded` gives a joining player longer for the first answer. |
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
| A listed ship without `ship.json`, `subsystems.json`, `serialization.json` or `power.json` | The server doesn't start, and names the file. |
| A listed projectile, map or game mode file that's missing | The server doesn't start, and names the file. |
| A data file that is empty, can't be read or isn't JSON | The server doesn't start. |
| No ships loaded | The server doesn't start. |
| More than 255 ships or projectiles, or a ship with more systems than the server takes | The server doesn't start. |
| A `timings` value that isn't a number from 0 to 60 | The server doesn't start. |
| A damaged map file for the chosen system | The server doesn't start. |
| Nothing usable about the chosen mission | The server doesn't start ([mission files](ship-data.md#mission-files)). |
| A ship without `hull.json` | It is hit as a ball. |
| A `hull.json` that is JSON but no hull shape | The server says so and the ship is hit as a ball. |
| A ship without `hull.model` | Shots meet the cells of `hull.json`. |
| A `hull.model` that is damaged | The server names it, says what is wrong and doesn't start. |

A ship that the folder's `manifest.json` doesn't list isn't there, and nothing says so: compare the count in
`Damage authority: server (... ships, ...)` with what you expect.

## What isn't recorded

- No profile ID, loader version or schema version that the server checks.
- No date or build of the game the data was taken from.
- No list of what a set leaves out, such as a mod's rules. `mod_data.py` writes `report.txt`, which the server doesn't read.

## Related

- [Version and platform matrix](compatibility.md)
- [How the server checks files and knows the ships](../how-it-works/file-checks-and-data.md)

*Applies to the main branch. There are no releases yet.*
