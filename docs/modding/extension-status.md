# What can be extended now

You can change data and settings today. Scripted game rules are not available.

## Works on main

| What | How |
|---|---|
| Your own ship, projectile and map data | [`--data`](../reference/command-line-options.md), in the [ship data](../reference/ship-data.md) format |
| Your own file list for players | `--manifest`, made with `openbc-hash` |
| Which mission players load | `-m` |
| Server behavior such as limits and friendly fire | [server.toml](../reference/server-toml.md) |

Room in the data: 255 ships, 255 projectiles, 128 systems in a ship, 96 beam and pulse weapons and 32 torpedo tubes
([`ship_data.h`](../../include/openbc/ship_data.h), [`ship_state.h`](../../include/openbc/ship_state.h)). Data
that doesn't fit is refused, not cut.

Limits that stay: eight players, and star systems 1 to 9.

`openbc-hash` on main lists the two startup scripts, the ship scripts and the main menu scripts. It does not list the
multiplayer scripts, so a list you make with it doesn't check those.

## Built in part

Native modules (DLL or shared object) load and get the server's interface, but only one event is fired and several
functions do nothing. Read the status note on the [module guide](dll-module-guide.md). A module is machine code with
full rights: load only what you trust.

## Not built

| Proposal | Page |
|---|---|
| Lua scripting | [guide](lua-scripting-guide.md) |
| Game modes and missions written in TOML, data packs, mod manifests | [TOML reference](toml-reference.md), [total conversion guide](total-conversion-guide.md) |

Those pages describe plans. `mod_packs` and `mode_file` are read and then ignored.

## Being tried outside main

An experimental branch has a tool that makes data from a modded game and a restricted runner for a mod's own scripts.
The runner is not connected to the game yet. Neither is part of main, and nothing here promises that they will be.

*Applies to the main branch at `b1a00877`.*
