# Which modded games can I host today?

None that we can promise. The main branch can take a mod's own ship data and file list, but it has no tool that makes
them, and mod rules don't run on the server.

| What you have | Status |
|---|---|
| Unchanged Bridge Commander 1.1 | Supported. See [compatibility](../play/compatibility.md). |
| A mod, on the main branch | Untested. Making its data is up to you. |
| [BC Remastered 1.2.3](remastered.md) | Experimental. Tried in the lab with a build that is not on main. |
| [Orion Delta rc4.1](orion.md) over Remastered | Experimental. Tried less than Remastered. |
| A total conversion or another mod | Not tried. |

## What a mod needs from the server

1. Ship, projectile and map data for the mod, given with `--data`.
2. A file list made from your modded game, given with `--manifest`.
3. The mission to load, given with `-m`.
4. Any rules the mod adds on the host's side. The server doesn't run them.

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

*Applies to the main branch at `b1a00877` unless a page says experimental. There are no releases yet.*
