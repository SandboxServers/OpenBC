# Which modded games can I host today?

**BC Remastered 1.2.3, in Deathmatch.** It has been compared with the original server running the same mod, well enough
to be played, with [known differences](remastered.md#known-differences). Every other mode and every other mod is
experimental or not ready.

| What you have | Status |
|---|---|
| Unchanged Bridge Commander 1.1 | Supported. See [compatibility](../play/compatibility.md). |
| [BC Remastered 1.2.3](remastered.md), Deathmatch | Playable, with known differences. |
| BC Remastered, its other modes | Not ready. |
| [Orion Delta rc4.1](orion.md) over Remastered | Not ready. Tried much less than Remastered. |
| A total conversion or another mod | Not tried. |

## What a mod needs from the server

1. Ship, projectile, map and mission data for the mod, given with `--data`.
2. A file list made from your modded game, given with `--manifest`.
3. The mission to load, given with `-m`. The server refuses to start a mission its data says nothing usable about.
4. For what the mod's weapon scripts do to a ship, the folder of the modded game, given with `--scripts`. Other rules the
   mod adds on the host's side don't run.

## Make the data from your install

Start the game once with the mod, up to its main menu, so that it compiles its scripts. Then, from the OpenBC folder,
with Python 3:

```sh
python tools/mod_data.py GAMEFOLDER -o OUT --mode Mission1
openbc-server --no-master --data OUT --manifest OUT/hashes.json --scripts GAMEFOLDER -m Multiplayer.Episode.Mission1.Mission1
```

[`mod_data.py`](../../tools/mod_data.py) reads the mod's scripts and never runs them. Read `OUT/report.txt`: it says
what was read, what was left out and why. A mod may number its ships differently per mission, so make data for the
mission you play. The tool takes ship sizes and shapes from the models ([model limits](geometry.md)). `OUT` is made from the mod's
files: keep it on your own machine. This section is written from the code and its
[test](../../tests/test_mod_data.py); the tool wasn't run on a mod for this page.

With a mod (`--data` made by the tool, or `--scripts`) a joining player has 60 seconds instead of 30 for the first
answer, since their game reads the mod's scripts then.

`--scripts` runs a script only if it is listed as known ([the option](../reference/command-line-options.md)). Not there
yet: many special weapons of Orion Delta, and most missions with ships the computer flies.

## Keep a way back

Keep your modded data and file list in folders of their own, and keep a separate copy of the game for the mod. To
return to stock, start the server without `--data` and `--manifest` from its normal folder, and join with the unchanged
game. Then repeat the [two-player check](validation.md).

## More

- [What can be extended now](extension-status.md)
- [Special effects and mission behavior](effects.md)
- [Model limitations for imported ships](geometry.md)
- [Prove a modded battle](validation.md)
- [Prepare a separate profile](getting-started.md), which also describes planned features

OpenBC ships no mod files. The mods belong to their makers.

*Applies to the main branch unless a page says otherwise. There are no releases yet.*
