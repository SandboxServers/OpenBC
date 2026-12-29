# Files and folders

The server looks for its files in the folder you start it from, not the folder the program is in. Start it from the
OpenBC folder, or name each file with an [option](command-line-options.md).

## What the server reads

| File or folder | What it is | If it's missing |
|---|---|---|
| `server.toml` | [Settings](server-toml.md). | The defaults apply. |
| `manifests/*.json` | Manifest of the game files players must have. | Players aren't checked, and the server says so. |
| `data/<set>/` | [Ship data](ship-data.md). | The server passes messages on and leaves damage to the players' games. |
| `banlist.txt` | [Who may not join](#ban-list). | Nobody is banned. |
| `masterserver.txt` | [Your own master servers](#master-server-list). | The built-in list applies. |
| Module libraries | Named in `[[modules]]`. | The server doesn't start. |

With more than one manifest or data set to choose from, the server doesn't start until you name one.

## What the server writes

| File | When | Contents |
|---|---|---|
| `openbc-<date>-<time>.log` | Each start, unless `--no-log-file` | The log. The name uses your local time. |
| The `--track` file | When asked | A tab-separated table of ships' positions and health. |
| The `--record` file | When asked | What players send, for `openbc-replay`. |
| The `file:` telemetry target | When telemetry is on | Events. A name ending in `.zst` is compressed. |

The server never removes old logs. Delete them yourself when you no longer need them.

A log line looks like this: time since start, level, area, message.

```text
[00:00:00.159] [INFO ] [init] Map Multi1: 54 bodies, 0 nebulae
```

## Ban list

The ban list has one dotted IPv4 address or host name on each line. In an address, 255 stands for any value of that
part. Empty lines and lines that start with `#` are passed over.

```text
# one line for each
<address>
<host-name>
```

Replace `<address>` with a dotted address and `<host-name>` with a host name.

- The server reads the file again when someone tries to join.
- It looks up host names at start, and after a change once the server is empty.
- If the file can't be read, the last list stays in force. To unban everyone, empty the file.

## Master server list

`masterserver.txt` has one `<host>:<port>` on each line, up to 16. `#` starts a comment. The server uses it only
when you name no master server with `--master` or in `server.toml`.

## Folders in the source tree

| Folder | Contents |
|---|---|
| `build/` | The programs, after `make`: `openbc-server`, `openbc-bot`, `openbc-replay`, `openbc-hash` and `openbc-client`. |
| `data/` | Ship, projectile, map and game mode data. |
| `manifests/` | The manifest for Bridge Commander 1.1, and `openbc-bot`'s answers to the file check. |
| `docs/` | This documentation. |
| `src/`, `include/` | Source code. |
| `tests/`, `tools/` | Tests and tools for contributors. |

The Windows build also makes `openbc-play`, which starts the stock game. `openbc-client` isn't a usable client yet.

*Applies to the main branch. There are no releases yet.*
