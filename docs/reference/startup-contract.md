# Startup order and effective configuration

An option wins over `server.toml`, `server.toml` wins over the built-in default, and a bad value stops the server
instead of being guessed at.

Read from [`main.c`](../../src/server/main.c) (`main`) and [`config.c`](../../src/server/config.c)
(`obc_config_load`) at main `b1a00877`.

## Order

| Step | What happens | On failure |
|---|---|---|
| 1 | Every word on the command line is checked to be an option with its value. | Stops. |
| 2 | The settings file is read: the one named with `--config`, or `server.toml`. | Stops on a refused file, or a named file that's missing. |
| 3 | Options are applied over the file, left to right. A repeated option's last value counts. `--help` exits here. | Stops on a bad value. |
| 4 | The log is opened. | |
| 5 | Console and telemetry start. | Warns. |
| 6 | The manifest is found and loaded. | Stops if it's named or found and can't load, or there are several. |
| 7 | Ship data and the map are loaded. | Stops on bad data, several sets, a damaged map, a map number with no map or an unknown mission. Warns on a missing map file. |
| 8 | Track and record files are opened. | Stops. |
| 9 | Networking starts and the ban list is read. | Stops if a named ban list can't be read. |
| 10 | The game port is bound, then the local search port. | Stops for the game port. Warns for the search port. |
| 11 | Seats are made: the server takes the first. | |
| 12 | Master servers are asked. | Warns or retries. |
| 13 | The opening lines are printed. | |
| 14 | Modules are loaded. | Stops. |

Because `--help` is handled in step 3, a settings file that's refused in step 2 stops `--help` too.
The opening lines come before the modules, so seeing them doesn't yet mean the server is up when you use modules.

## The opening lines

| Line | Proves | Doesn't prove |
|---|---|---|
| `Listening on port ...` | The game port is open on this PC. | That anyone can reach it. |
| `Checksum validation: on (manifest loaded)` | Players' files are checked. | Anything about ships. |
| `Damage authority: server (...)` | Ship data is loaded and the server works out damage. | That players' files are checked. |
| `Master servers: ... registered` | Masters answered. | That the game shows in a browser. |

If the second says `off` or the third says `client (relay-only, no registry)`, stop and fix the folder or the options.

## Seats

`max_players` or `--max` counts the server's own seat.

| Setting | Seats for players |
|---|---|
| `9` (default) | 8 |
| `5` | 4 |
| `2` or `1` | 1 |

## Settings that interact

| You give | Result |
|---|---|
| `[gamespy] enabled = false` | No master server and no local search. |
| The same, with `--master <host:port>` | That master is used. Local search stays off. |
| The same, with `--lan-port <port>` | Local search is on at that port. Masters stay off. |
| `--no-master` with `--master` | No master server. |
| `--master` on the command line | Replaces the file's list. |
| No master named anywhere | `masterserver.txt` in the start folder, or else the built-in list. |
| `--no-checksum` with a manifest | The manifest loads, and players with any files get in. |
| `-p 6500 --no-lan` | Stops: the game port would be the search port. |

For telemetry, an option wins over an environment variable, and a variable wins over the file. The password and key
have no option.

## Related

- [server.toml](server-toml.md)
- [Command-line options](command-line-options.md)
- [Messages and exit codes](diagnostics.md)

*Applies to the main branch. There are no releases yet.*
