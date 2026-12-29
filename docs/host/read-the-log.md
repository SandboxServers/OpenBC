# Read the log

The server writes what happens to its window and to a new file for each start, `openbc-<date>-<time>.log`, in the folder
you started it from. The file's name has your local time.

## Read a line

```text
[00:00:00.161] [INFO ] [init] Map Multi1: 54 bodies, 0 nebulae
```

The parts are the time since the server started, the level, the area and the message. `ERROR` and `WARN` lines are the
ones to read first.

## Lines worth knowing

| Line | Meaning |
|---|---|
| `Player connected from <address>:<port>` | A game reached your server. |
| `ship initialized:` | The server accepted a player's ship. |
| `refused: wrong file <name>` | That player's game files differ. |
| `refused: not version` | That player has another game version. |
| `Turning a connect away, reason 2` | Wrong password. |
| `Turning a connect away, reason 5` | Banned address. |
| `Server full, refusing` | No free seat. |
| `ship created with systems ... rejecting` | The player's ship differs from the server's data. |
| `timed out (no packets)` | The server heard nothing from that player for 45 seconds. |
| `Registered with <master>` | A master server lists you. |
| `Long tick:` | The server fell behind for a moment. |

## Get more or less detail

`-v` adds debugging lines and `-vv` adds much more. `-q` turns logging off. To choose the file, use
`--log-file <path>`.

> [!CAUTION]
> A named log file is overwritten at each start. The log holds players' addresses, names and chat.

The server never deletes old logs. Delete the ones you no longer need.

## Related

- [Troubleshooting](troubleshooting.md)
- [Privacy and telemetry](privacy-and-telemetry.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: a named log is appended to -->
