# Files and folders

The server looks for its files in the folder you start it from, not the folder the program is in. Start it from the
OpenBC folder, or name each file with an [option](command-line-options.md).

## How paths are read

- A path in an option or in `server.toml` that isn't absolute starts at the folder you started in. It doesn't start
  at the folder of the settings file.
- `--config` names the settings file itself. Nothing else moves with it.
- A module path in `server.toml` has to be relative, without `..`. Write it with a folder, such as
  `modules/<name>.so`: a bare name is looked up where the system keeps its libraries.

## What the server reads

The server doesn't start without ship data, or without a manifest unless you give `--no-checksum`. The rest it can do
without.

| File or folder | What it is | If it's missing | Secret? | Keep at an upgrade? |
|---|---|---|---|---|
| `server.toml` | [Settings](server-toml.md). | The defaults apply. A file named with `--config` must exist. | If it holds a password or telemetry key | Yes. Compare it with the new one. |
| `manifests/*.json` | Manifest of the game files players must have. | The server doesn't start, unless you give `--no-checksum`. | No | Take the one that came with the program. |
| `data/<set>/` | [Ship data](ship-data.md). | The server doesn't start. | No | Take the one that came with the program. |
| `banlist.txt` | [Who may not join](#ban-list). | Nobody is banned. A file named with `--banlist` must be readable. | Holds addresses | Yes |
| `masterserver.txt` | [Your own master servers](#master-server-list). | The built-in list applies. | No | Yes |
| Module libraries | Named in `[[modules]]`. | The server doesn't start. | No | Rebuild for the new server if it asks. |

With more than one data set to choose from, or more than one manifest and no `--no-checksum`, the server doesn't start
until you name one.

## What the server writes

| File | When | Contents | Secret? |
|---|---|---|---|
| `openbc-<date>-<time>.log` | Each start, unless you name a log file or give `--no-log-file` | The log. The name uses your local time. | Addresses, names and chat |
| The `--log-file` or `log_file` file | When asked | The log, added to at each start. A `====` line marks where each begins. | Addresses, names and chat |
| The `--track` file | When asked | A tab-separated table of ships' positions and health. | Players' names |
| The `--record` file | When asked | What players send, for `openbc-replay`. | Everything players send |
| The `file:` telemetry target | When telemetry is on | Events. A name ending in `.zst` is compressed. | Names and addresses are hashed, unless `--telemetry-personal` |

The server never removes old logs. Delete them yourself when you no longer need them. Look through any of these files
before you give it to somebody; see [Privacy and telemetry](../host/privacy-and-telemetry.md).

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
