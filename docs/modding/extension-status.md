# What can be extended now

You can change data and settings. Of a mod's own scripts, the server runs only what `--scripts` covers, and you can't
write game rules of your own for it.

## Works on main

| What | How |
|---|---|
| Your own ship, projectile, map and mission data | [`--data`](../reference/command-line-options.md), in the [ship data](../reference/ship-data.md) format |
| Your own file list for players | `--manifest`, made with `openbc-hash` |
| Data and file list made from a modded install | [`tools/mod_data.py`](../../tools/mod_data.py), experimental |
| A mod's cloak and wreck-burning times | `timings` in the data's `manifest.json`, which the tool writes |
| Which mission players load | `-m` |
| What a mod's weapon scripts do to a ship, and missions such as Remastered's Wave Defense | [`--scripts`](effects.md), experimental, only for scripts listed as known |
| Server behavior such as limits and friendly fire | [server.toml](../reference/server-toml.md) |

Room in the data: 255 ships, 255 projectiles, 128 systems in a ship, 96 beam and pulse weapons and 32 torpedo tubes
([`ship_data.h`](../../include/openbc/ship_data.h), [`ship_state.h`](../../include/openbc/ship_state.h)). Data
that doesn't fit is refused, not cut.

Limits that stay: 16 players, and map numbers 1 to 99.

`openbc-hash` and `mod_data.py` list the two startup scripts and the ship, main menu and multiplayer scripts. A list
made by an older `openbc-hash` lacks the multiplayer scripts, and the server warns about it at start.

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

*Applies to the main branch.*
