# server.toml

`server.toml` holds the server's settings, so you don't have to type them each time. Every key is optional.

## How the file is read

- The server reads `server.toml` from the folder you start it in, or the file you name with `--config`.
- Without `--config`, a missing file is fine.
- A [command-line option](command-line-options.md) wins over the file.
- A file that can't be parsed, is larger than 1 MB, or has a number out of range stops the server. The message says
  what's wrong.
- An unknown section or key, or a value of the wrong kind, is warned about and passed over.
- Text longer than the server can hold is cut short, with a warning.

## `[server]`

| Key | Default | Values | What it does |
|---|---|---|---|
| `port` | `22101` | 1 to 65535 | UDP port the server listens on. |
| `max_players` | `9` | 1 to 9 | Seats, one of them the server's own. |
| `name` | `"OpenBC Server"` | text | Name shown in server browsers. |
| `password` | `""` | text | Password players must give. Empty means none. |
| `log_level` | `"info"` | `quiet`, `error`, `warn`, `info`, `debug`, `trace` | How much is logged. |
| `log_file` | `""` | path | Log file. Empty means a new file for each start. |

## `[game]`

| Key | Default | Values | What it does |
|---|---|---|---|
| `map` | `"Multiplayer.Episode.Mission1.Mission1"` | mission name | [Game mode](game-modes-and-scoring.md). |
| `system` | `1` | 1 to 9 | [Star system](game-modes-and-scoring.md#star-systems). |
| `time_limit` | `-1` | 1 to 254, or -1 | Minutes in a round. -1 means none. |
| `restart_after` | `30` | 0 to 86400 | Seconds from the end of a round to the next. 0 means no new round while anyone stays. |
| `frag_limit` | `-1` | 1 to 254, or -1 | Ends the round at this many times 10,000 points. -1 means none. |
| `collision_damage` | `true` | `true`, `false` | Ships take damage when they collide. |
| `clear_wrecks` | `true` | `true`, `false` | `false` does what `--keep-wrecks` does. |
| `friendly_fire` | `false` | `true`, `false` | No effect. Teammates can always be hurt. |
| `friendly_fire_mode` | `"permissive"` | `permissive`, `warning`, `strict` | [What hurting teammates leads to](game-modes-and-scoring.md#friendly-fire). Any other word means `permissive`. |
| `friendly_fire_tolerance` | `1000.0` | number | In `strict`, team damage that ends the round. 0 or less turns it off. |
| `friendly_fire_warning_points` | `100.0` | number | In `warning` and `strict`, team damage that brings a warning. 0 or less turns it off. |
| `difficulty` | `1` | 0 to 2 | Not used yet. |
| `respawn_time` | `10` | 0 to 3600 | Not used yet. |
| `mode_file` | `""` | path | Not used yet. |

## `[data]`

| Key | Default | Values | What it does |
|---|---|---|---|
| `registry` | `""` | path | [Ship data](ship-data.md) folder or file. Empty means the one in `data/`. |
| `manifest` | `""` | path | Manifest of the game files players must have. Empty means the one in `manifests/`. |
| `mod_packs` | `[]` | list of paths, up to 8 | Not used yet. |

## `[gamespy]`

These keys set how the server is found.

| Key | Default | Values | What it does |
|---|---|---|---|
| `enabled` | `true` | `true`, `false` | `false` does what `--no-master` and `--no-lan` do. |
| `lan_discovery` | `true` | `true`, `false` | `false` does what `--no-lan` does. |
| `master` | `[]` | list of `"<host>:<port>"`, up to 16 | Master servers to use. Empty means `masterserver.txt`, or the built-in list. |

`--master` on the command line replaces the list and turns announcing back on. `--lan-port` turns local search back on.

## `[master]`

| Key | Default | Values | What it does |
|---|---|---|---|
| `heartbeat_interval` | `60` | 10 to 3600 | Not used. Master servers get the original game's timing. |

## `[telemetry]`

Telemetry is off while `address` is empty. See [Telemetry](../telemetry/README.md).

| Key | Default | Values | What it does |
|---|---|---|---|
| `address` | `""` | `file:<path>` or `http://<host>:<port>` | Where to tell what the server does. |
| `user` | `""` | text | User name for the store. |
| `password` | `""` | text | Password for the store. |
| `key` | `""` | text | Key that names and addresses are hashed with. |
| `run` | `""` | text | Names this session. Empty means one is made up. |
| `machine` | `""` | text | Names this PC. |
| `scene` | `""` | text | Says what is being played. |
| `build` | `""` | text | Says which build this is. |
| `personal` | `false` | `true`, `false` | Sends names, addresses and message contents as they are. |

## `[[modules]]`

Each `[[modules]]` section loads one module, up to 16. See [Module guide](../modding/dll-module-guide.md).

| Key | Default | Values | What it does |
|---|---|---|---|
| `name` | `""` | text | The module's name. |
| `dll` | `""` | relative path | Native library to load: `.dll` on Windows, `.so` on Linux, `.dylib` on macOS. No `..`. |
| `lua` | `""` | relative path | Lua modules aren't built yet. An entry with only `lua` is skipped. |
| `config` | `{}` | table, up to 32 keys | Settings the module reads. |

A module that can't be loaded, or has neither `dll` nor `lua`, stops the server.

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

*Applies to the main branch. There are no releases yet.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home; --version with the exact build; shipped server.toml complete -->
