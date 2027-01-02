# server.toml

`server.toml` holds the server's settings, so you don't have to type them each time. Every key is optional.

## How the file is read

- The server reads `server.toml` from the folder you start it in, or the file you name with `--config`.
- The `server.toml` that comes with OpenBC names every setting but `friendly_fire`, which does nothing. A line that
  starts with `#` isn't in force.
- Without `--config`, a missing file is fine.
- A [command-line option](command-line-options.md) wins over the file.
- A file that can't be parsed or read, or is larger than 1 MB, stops the server. The message says what's wrong.
- A whole-number key with a value out of range, or with something that isn't a whole number, stops the server.
- An unknown section or key, or a value of the wrong kind for any other key, is warned about and passed over. The
  default applies.
- Text longer than the server can hold is cut short, with a warning.
- A list longer than its limit loses the extra entries, with a warning.
- The file is read once, at start. Restart the server after you change it. Only the [ban list](files-and-folders.md#ban-list)
  is read again while the server runs.
- Every setting is for the one server that reads the file. A round or a player can't have its own.

## `[server]`

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `port` | `22101` | 1 to 65535 | UDP port the server listens on. | `-p` |
| `max_players` | `9` | 1 to 17 | Seats, one of them the server's own. The original's menu stops at 9. | `--max` |
| `captains` | `0` | 0 to 16 | Computer captains the server runs itself. Players and captains together are at most 16. | `--captains` |
| `captain_ships` | `[]` | list of ships' names | The only ships the computer captains fly, a new one each life. Names as in the ship data, `["Galaxy", "Warbird"]`. Empty means every ship on the players' menu that can fly and shoot, and with a mod that can include ships nobody can beat. The server doesn't start if a name isn't in the data, if the ship can't fly and shoot or isn't on the menu, or if one side of a team mission would have no ship. | none |
| `name` | `"OpenBC Server"` | text | Name shown in server browsers. | `-n` |
| `password` | `""` | text | Password players must give. Empty means none. | `--password` |
| `log_level` | `"info"` | `quiet`, `error`, `warn`, `info`, `debug`, `trace` | How much is logged. | `--log-level`, `-q`, `-v`, `-vv` |
| `log_file` | `""` | path | Log file, added to at each start. Empty means a new file for each start. | `--log-file` |

## `[game]`

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `map` | `"Multiplayer.Episode.Mission1.Mission1"` | mission name | [Game mode](game-modes-and-scoring.md). | `-m` |
| `system` | `1` | 1 to 99 (stock: 1 to 9) | [Star system](game-modes-and-scoring.md#star-systems). With captains and `maps`, leaving it out draws the first map from the list. | `--system` |
| `maps` | `[]` | list of map numbers | A new map each round, the players staying in the game. Empty means the same map always. Not in the original. With a `time_limit`, the players' own clock stays off where maps change, and the server says the time left in chat: the stock game can't take its clock down again. A player who already has a clock when a queued map ends a fixed map's run gets the chat lines too, and keeps the old clock standing still on the screen. Every new round, on the same map too, waits while a player's ship is warping: until nobody has been in warp for 10 seconds. A player who is warping when a round ends is told of the end after that, the others at once; until then nothing they do counts. After 45 seconds of waiting everybody is asked in chat not to warp; who comes in later is asked then. Who begins a warp 10 seconds or more after being asked, while the round still waits at 90 seconds, is removed and can join again; anybody else is waited for. | `--maps` |
| `map_order` | `"listed"` | `"listed"`, `"shuffled"` | Shuffled plays each map of `maps` once before any again. | `--maps-shuffled` |
| `all_systems` | `false` | `true`, `false` | `all_maps`, and the single-player systems for players who take the server's file. Needs `torpedo_fix`. Not in the original. | `--all-systems` |
| `stations` | `false` | `true`, `false` | The Starbase 12 and Vesuvi systems, their stations the server's ships. Needs `all_systems`. Not in the original. | `--stations` |
| `all_maps` | `false` | `true`, `false` | All nine stock maps at once, for players to warp between. They start on the map of `system`. Not together with `maps`. Not in the original. | `--all-maps` |
| `time_limit` | `-1` | 1 to 254, or -1 | Minutes in a round. -1 means none. | `--time-limit` |
| `restart_after` | `30` | 0 to 86400 | Seconds from the end of a round to the next. 0 means no new round by itself while anyone stays. | `--restart-after` |
| `frag_limit` | `-1` | 1 to 254, or -1 | Ends the round at this many times 10,000 points. -1 means none. | `--frag-limit` |
| `collision_damage` | `true` | `true`, `false` | Ships take damage when they collide. | `--no-collision` |
| `clear_wrecks` | `true` | `true`, `false` | `false` does what `--keep-wrecks` does. | `--keep-wrecks` |
| `mend_first_switch` | `false` | `true`, `false` | `true` does what `--mend-first-switch` does. | `--mend-first-switch` |
| `warp_beam_guard` | `true` | `true`, `false` | `false` does what `--no-warp-beam-guard` does. | `--no-warp-beam-guard` |
| `fresh_music` | `true` | `true`, `false` | Keeps stock games from [freezing in a long fight](../play/unusual-behaviour.md#the-game-that-stands-still). `false` does what `--no-fresh-music` does. | `--fresh-music`, `--no-fresh-music` |
| `torpedo_fix` | `false` | `true`, `false` | Offers stock clients a script against [the crash in long battles](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle), as `--torpedo-fix` does. |
| `shot_record` | `""` | a folder | Several servers on one machine share what each player's game has counted through it, as `--shot-record` does. Use a local disk only, never a network folder. | `--shot-record` |
| `shot_record_key_file` | `""` | a file | The key for the addresses in that folder, 16 to 256 bytes, the same for every server. Without it one is kept in the folder, where whoever reads the records can read it too. | `--shot-record-key-file` |
| `clock_fix` | `false` | `true`, `false` | Offers that script with the part against the round clock running ever faster, as `--clock-fix` does. |
| `light_fix` | `false` | `true`, `false` | Offers that script with the part against a crash a minute after a ship that fired a torpedo has warped, as `--light-fix` does. |
| `friendly_fire` | `false` | `true`, `false` | No effect. Teammates can always be hurt. | `--friendly-fire` |
| `friendly_fire_mode` | `"permissive"` | `permissive`, `warning`, `strict` | [What hurting teammates leads to](game-modes-and-scoring.md#friendly-fire). Any other word means `permissive`. | none |
| `friendly_fire_tolerance` | `1000.0` | number | In `strict`, team damage that ends the round. 0 or less turns it off. | none |
| `friendly_fire_warning_points` | `100.0` | number | In `warning` and `strict`, team damage that brings a warning. 0 or less turns it off. | none |
| `difficulty` | `1` | 0 to 2 | Not used yet. | none |
| `respawn_time` | `10` | 0 to 3600 | Not used yet. | none |
| `mode_file` | `""` | path | Not used yet. | none |
| `team1_ships` | `[]` | list of ships' names | The ships nobody flies on the first side, up to 16, in a mod's mission whose host picks them: BC Remastered's AI Deathmatch (`Multiplayer.Episode.Mission4.Mission4`). Names as in the mod's data, `["Galaxy", "Warbird"]`; the same name twice makes two. Empty means Galaxy and Sovereign, as far as the mod has them. A name the data doesn't have stops the start. Every round begins with these ships. In that mode only `time_limit` ends a round: the mod has a `frag_limit` there, too, but nothing in it ever looks at it. | none |
| `team2_ships` | `[]` | list of ships' names | The same for the second side. Empty means Warbird and BirdOfPrey. | none |

## `[data]`

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `registry` | `""` | path | [Ship data](ship-data.md) folder or file. Empty means the one in `data/`. | `--data` |
| `manifest` | `""` | path | Manifest of the game files players must have. Empty means the one in `manifests/`. | `--manifest` |
| `scripts` | `""` | path | Folder of a modded game: the scripts of its weapons, and of a mission that has rules of its own, are run, but only known content in its known place. Otherwise the server doesn't start and names the file. Experimental. | `--scripts` |
| `allow_unknown_scripts` | `false` | true or false | Also takes scripts that aren't on the list of known ones, or lie elsewhere than it says. | `--allow-unknown-scripts` |
| `mod_packs` | `[]` | list of paths, up to 8 | Not used yet. | none |

## `[gamespy]`

These keys set how the server is found.

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `enabled` | `true` | `true`, `false` | `false` does what `--no-master` and `--no-lan` do. | `--no-master` with `--no-lan` |
| `lan_discovery` | `true` | `true`, `false` | `false` does what `--no-lan` does: it closes port 6500 and doesn't hide the server. | `--no-lan` |
| `public` | `true` | `true`, `false` | `false` does what `--no-master` does: no master server is told of this one. Players at home still find it. | `--no-master` |
| `master` | `[]` | list of `"<host>:<port>"`, up to 16 | Master servers to use. Empty means `masterserver.txt`, or the built-in list. | `--master` |

`--master` on the command line replaces the list and turns announcing back on, also over `public = false`. `--lan-port` turns local search back on.
`--no-master` and `--no-lan` hold whatever the file says.

## `[master]`

| Key | Default | Values | What it does |
|---|---|---|---|
| `heartbeat_interval` | `60` | 10 to 3600 | Not used. Master servers get the original game's timing. |

## `[rcon]`

Remote administration is off without a port and a secret. See [Remote administration](../guides/remote-administration.md).

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `port` | `0` | 1 to 65535 | TCP port for the owner's commands. Leave it out for none. | `--rcon` |
| `secret_file` | `""` | path | File with the secret, 16 bytes or more. Empty means `OPENBC_RCON_SECRET`. | `--rcon-secret-file` |
| `bind` | `""` | address | Address it listens on. Empty means `127.0.0.1`. | `--rcon-bind` |
| `allow_public` | `false` | `true`, `false` | Lets `bind` name another address. The connection isn't encrypted. | `--rcon-allow-public` |

## `[telemetry]`

Telemetry is off while `address` is empty. See [Telemetry](../telemetry/README.md).

| Key | Default | Values | What it does | Option |
|---|---|---|---|---|
| `address` | `""` | `file:<path>` or `http://<host>:<port>` | Where to tell what the server does. | `--telemetry` |
| `user` | `""` | text | User name for the store. | `--telemetry-user` |
| `password` | `""` | text | Password for the store. | none |
| `key` | `""` | text | Key that names and addresses are hashed with. | none |
| `run` | `""` | text | Names this session. Empty means one is made up. | `--telemetry-run` |
| `machine` | `""` | text | Names this PC. | `--telemetry-machine` |
| `scene` | `""` | text | Says what is being played. | `--telemetry-scene` |
| `build` | `""` | text | Says which build this is. | `--telemetry-build` |
| `personal` | `false` | `true`, `false` | Sends names, addresses and message contents as they are. | `--telemetry-personal` |

## `[[modules]]`

Each `[[modules]]` section loads one module, up to 16. See [Module guide](../modding/dll-module-guide.md).

| Key | Default | Values | What it does |
|---|---|---|---|
| `name` | `""` | text | The module's name. |
| `dll` | `""` | relative path | Native library to load: `.dll` on Windows, `.so` on Linux, `.dylib` on macOS. No `..`. |
| `lua` | `""` | relative path | Lua modules aren't built yet. An entry with only `lua` is skipped. |
| `config` | `{}` | table, up to 32 keys | Settings the module reads. |

A module that can't be loaded, or has neither `dll` nor `lua`, stops the server.

## Which wins

The built-in default comes first, the file replaces it, and an option replaces the file
([Startup order](startup-contract.md)). With `port = 22110` in the file:

| You start | The server listens on |
|---|---|
| `openbc-server` | 22110 |
| `openbc-server -p 22120` | 22120 |
| `openbc-server --config <missing>` | Nothing: it stops, because the file you named isn't there. |

## Example

```toml
[server]
name = "Friday night"
password = "<your-password>"   # choose your own

[game]
map = "Multiplayer.Episode.Mission2.Mission2"
system = 3
time_limit = 20

[gamespy]
enabled = false                # friends join by address
```

With this file the start shows `Listening on port 22101 (8 max players)`, the ninth seat being the server's own, and
`Server name: Friday night | System: Multi3 (TDM)`.

*Applies to the main branch. There are no releases yet.*
