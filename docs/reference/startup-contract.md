# Startup order and effective configuration

An option wins over `server.toml`, `server.toml` wins over the built-in default, and a bad value stops the server
instead of being guessed at.

Read from [`main.c`](../../src/server/main.c) (`main`) and [`config.c`](../../src/server/config.c)
(`obc_config_load`) at main `1c337a4a`.

## Order

| Step | What happens | On failure |
|---|---|---|
| 1 | Every word on the command line is checked to be an option with its value, and no option to have two values (`--master` may). | Stops. |
| | `--help` and `--version` are answered, and the server exits. | |
| 2 | The settings file is read: the one named with `--config`, or `server.toml`. | Stops on a refused file, or a named file that's missing. |
| 3 | Options are applied over the file, left to right. | Stops on a bad value, or on more players and captains than the game holds. |
| 4 | The log is opened, and a `====` line with the date, time and build is written to the file. | |
| 5 | Console and telemetry start. | Warns. |
| 6 | The manifest is found and loaded. | Stops if it's named or found and can't load, or there are several and no `--no-checksum`. |
| 7 | Ship data and the map are loaded. | Stops if there's no ship data, or no manifest without `--no-checksum`. Stops on bad data, several sets, a damaged map, a map number with no map or an unknown mission. Warns on a missing map file. |
| | The mission's rules and, with `--scripts`, the modded game's scripts are read. | Stops on a mission the data says nothing usable about, one that needs `--scripts` without it, a [`captain_ships`](server-toml.md) list the captains can't fly, or a script that isn't known. |
| | Options that need each other, and the list of maps, are checked. | Stops. |
| 8 | Track and record files are opened. | Stops. |
| 9 | Networking starts and the ban list is read. | Stops if a named ban list can't be read. |
| 10 | The game port is bound. Then remote administration is started, if asked for, and then the local search port is bound. | Stops for the game port and for remote administration. Warns for the search port. |
| 11 | Seats are made: the server takes the first. | |
| 12 | Master servers are asked. | Warns or retries. |
| 13 | The opening lines are printed. | |
| 14 | Modules are loaded. | Stops. |
| 15 | Computer captains are started, if you asked for them. | Warns, and goes on without them. |

`--help` and `--version` come before the settings file, so a broken `server.toml` doesn't stop them.
The opening lines come before the modules, so seeing them doesn't yet mean the server is up when you use modules.

## The opening lines

| Line | Proves | Doesn't prove |
|---|---|---|
| `Listening on port ...` | The game port is open on this PC. | That anyone can reach it. |
| `Checksum validation: on` | Players' files are checked. | Anything about ships. |
| `Checksum validation: partial, not checked: ...` | Only the other folders are checked: the manifest is incomplete. | That changed files in the named folders are seen. |
| `Damage authority: server (...)` | Ship data is loaded and the server works out damage. | That players' files are checked. |
| `Master servers: ... registered` | Masters answered. | That the game shows in a browser. |

The first line of all names the build. `Checksum validation` says `off (--no-checksum)` only when you asked for that. A
server that finds no manifest or no ship data prints `openbc-server: not starting.` with what it looked for, and exits.
A public server that doesn't check files also warns about that.

## Seats

`max_players` or `--max` counts the server's own seat.

| Setting | Seats for players |
|---|---|
| `9` (default) | 8 |
| `5` | 4 |
| `2` or `1` | 1 |
| `17` | 16, the most there is |

## Settings that interact

| You give | Result |
|---|---|
| `[gamespy] enabled = false` | No master server and no local search. |
| `[gamespy] public = false` | No master server. The home network still finds it. `--master` overrules it. |
| `[gamespy] public = false`, with `--master <host:port>` | That master is used. Local search isn't affected. |
| `[gamespy] enabled = false`, with `--master <host:port>` | That master is used. Local search stays off. |
| `[gamespy] enabled = false`, with `--lan-port <port>` | Local search is on at that port. Masters stay off. |
| `--no-master` with `--master` | No master server. |
| `--master` on the command line | Replaces the file's list. |
| No master named anywhere | `masterserver.txt` in the start folder, or else the built-in list. |
| `--no-checksum` with a manifest | The manifest loads, and players with any files get in. |
| `--no-checksum` with a master server | It starts, and warns that players' files aren't checked on a listed server. |
| `-p 6500 --no-lan` | Stops: the game port would be the search port. |
| `--all-systems` without `--torpedo-fix` | Stops: the players' file loads those systems. |
| `--stations` without `--all-systems` | Stops. |
| `--all-maps` with `--maps`, or with a first map that isn't 1 to 9 | Stops. |

For telemetry, an option wins over an environment variable, and a variable wins over the file. The password and key
have no option.

## Related

- [server.toml](server-toml.md)
- [Command-line options](command-line-options.md)
- [Messages and exit codes](diagnostics.md)

*Applies to the main branch. There are no releases yet.*
