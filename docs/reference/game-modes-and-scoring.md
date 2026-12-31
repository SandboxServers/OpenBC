# Game modes and scoring

This page says which game modes the server runs, how players score and when a round ends.

## Game modes

Set the mode with `-m` or `map` in [server.toml](server-toml.md#game). Give the whole mission name. These four are the
stock ones; a mod's missions come from its [data](ship-data.md#folder-layout)
([which mods work](../modding/README.md)).

| Mission name | Mode | In the server browser | Teams |
|---|---|---|---|
| `Multiplayer.Episode.Mission1.Mission1` | Deathmatch | `DM` | no |
| `Multiplayer.Episode.Mission2.Mission2` | Team Deathmatch | `TDM` | Federation, Non-Federation |
| `Multiplayer.Episode.Mission3.Mission3` | Faction Deathmatch | `UVN` | Federation, Non-Federation |
| `Multiplayer.Episode.Mission5.Mission5` | Defenders vs Attackers | `DEF` | Attackers, Defenders |

In team modes each player chooses a team. In Defenders vs Attackers there's a starbase, flown by the server.

## Star systems

| Number | System | The game's map menu calls it |
|---|---|---|
| `1` | `Multi1` | Asteroids |
| `2` | `Multi2` | Planetorama |
| `3` | `Multi3` | Space |
| `4` | `Multi4` | Sunny |
| `5` | `Multi5` | Cloudy |
| `6` | `Multi6` | Showers |
| `7` | `Multi7` | Star System |
| `8` | `Albirea3` | Albirea |
| `9` | `Poseidon2` | Poseidon |

These nine are the stock ones. A mod counts its maps its own way, up to 99: the server takes the name from the map's
data ([`--system`](command-line-options.md)).

## Points, kills and deaths

- **Points** come from damage. When a ship is destroyed, each player who damaged it gets one point for every 10 units
  of damage to its shields and hull. Damage to a ship that survives the round earns nothing.
- **A kill** goes to the player who finishes the ship off. When a player's game reports its own death and names a
  killer, the server gives the kill only if its records show that the named player damaged the ship's shields or hull.
  Otherwise the death counts and nobody gets the kill
  ([`server_dispatch.c`](../../src/server/server_dispatch.c), `g_damage_ledger`).
- **A death** is counted for each ship a player loses.
- **The server's own ships**, such as the starbase, have no score.
- **Collisions, planets and suns** give nobody points or a kill for the harm they do.
- **Leaving** while you have a ship counts as losing it.
- **In team modes**, damage to a teammate takes points away from you and your team, and destroying a teammate is not
  a kill.
- **Rejoining** under the same player name in the same round gets your score back.

## Friendly fire

Teammates can always be hurt. `friendly_fire_mode` in [server.toml](server-toml.md#game) says what else happens. The
server adds up the damage of all players to their own teams during a round.

| Mode | What happens |
|---|---|
| `permissive` | Nothing more. This is the default. |
| `warning` | Everyone gets one chat warning when the total reaches `friendly_fire_warning_points`. |
| `strict` | The same warning, and the round ends when the total reaches `friendly_fire_tolerance`. |

## When a round ends

| Cause | Setting |
|---|---|
| Time runs out. | `time_limit` or `--time-limit`. |
| A player, or a team in team modes, reaches the point limit. | `frag_limit` or `--frag-limit`, in units of 10,000 points. |
| The same with kills. | `--frag-limit` with `--kill-limit`. |
| Defenders vs Attackers: the defenders reach the kill limit. | `frag_limit`. It always counts kills, including attackers lost to no one. |
| Defenders vs Attackers: the starbase is destroyed. | None. |
| Too much team damage. | `friendly_fire_mode = "strict"`. |

With no limit set, a Deathmatch round goes on until you stop the server.

What has been compared with the original in each mode is listed under
[Compatibility](../play/compatibility.md#game-modes). The names in the server browser column are the codes the server
sends; we haven't checked every label a game shows for them.

## The next round

- A new round starts `restart_after` seconds after the last, with scores at zero.
- With `restart_after = 0`, no new round starts by itself while anyone stays.
- If everyone leaves after a round has ended, the server is ready for a new one at once.
- The time limit starts to count when somebody connects to the empty server. With
  [captains](../how-it-works/bots.md#captains-the-server-runs-itself) and a list of maps, or every map at once, rounds
  run on with nobody there instead.
- Players who join after a round has ended wait for the next one.
- With a time limit and maps that change (`--maps`), players see the countdown only with
  [the file's clock part](../play/long-battles-file.md#the-round-clock-part). The others are told the time left in chat.

*Applies to the main branch. There are no releases yet.*
