# Read the log

The server writes what happens to its window and to a new file for each start, `openbc-<date>-<time>.log`, in the folder
you started it from. The file's name has your local time.

## Read a line

```text
[00:00:00.161] [INFO ] [init] Map Multi1: 54 bodies, 0 nebulae
```

The parts are the time **since the server started**, the level, the area and the message. To get the clock time, add it
to the time in the file's name. Read `ERROR` and `WARN` lines first. A few lines at the start have no such prefix.

## A good join

```text
[00:00:01.153] [INFO ] [net] Player connected from <address> -> slot 1 (1/8), connect key 24848561
[00:00:01.163] [INFO ] [net] slot=1 player name: <player>
[00:00:01.203] [INFO ] [handshake] slot=1 reached LOBBY state
[00:00:02.731] [INFO ] [game] slot=1 ship initialized: Galaxy (species=3, hull=15000, repair_obj=0x4000001F)
```

| Line | It means | Do this |
|---|---|---|
| `Player connected from` | A request to join arrived. The password, ban and seat checks are passed; the file check comes next. | Nothing. |
| `reached LOBBY state` | The file check is passed. | Nothing. |
| `ship initialized:` | The server accepted the ship. It doesn't show that others see it. | Ask another player to target it. |
| `graceful disconnect` | The player left. | Nothing. |

## A refusal or rejection

```text
[00:00:01.163] [INFO ] [handshake] slot=1 refused: wrong file scripts
```

| Line | It means | Do this |
|---|---|---|
| `Turning a connect away, reason 2` | Wrong password. | Send the password again. |
| `Turning a connect away, reason 5` | Banned address. | Remove it from `banlist.txt` if that was a mistake. |
| `Server full, refusing` | No free seat. | Wait, or raise `max_players`. |
| `refused: wrong file <name>` | That player's game files differ. | They need an unchanged copy. |
| `refused: not version` | That player has another game version. | They need version 1.1. |
| `has not, rejecting`, `which the game lacks, rejecting` | The player's ship differs from the server's data, or isn't in it. | See [My friend can't see my ship](../play/friend-cant-see-my-ship.md). |
| `with changed figures` | The player's ship has other shield, engine or power figures, and was removed. | The player removes the mod. |
| `waits for the next round` | They joined while results were showing. | Wait for the round. |

## The server and the network

| Line | It means | Do this |
|---|---|---|
| `timed out (no packets)` | The server heard nothing from that player for 45 seconds. | Have them check their network and join again. |
| `Failed to bind port` | The game port is taken. The server stops. | Close the other copy. |
| `Could not bind LAN query port 6500` | Another program has the extra search port. The server goes on. | Nothing, on a port from 22101 to 22201. |
| `Registered with <master>` | A master server answered the announcement. It doesn't show that a list shows you. | Look yourself up from a game, or give out your address. |
| `Listed on <master> (status check)` | A master server asked about your server. Also not a list you've seen. | The same. |
| `Long tick:` | The server fell behind for a moment. | If it repeats, see [Sizing and performance](sizing-and-performance.md). |
| `Lines dropped because their writer fell behind` | The window or disk couldn't keep up. The log has gaps. | Look for what else is busy on the PC. |
| `Server stopped.` | It ended in order. | Nothing. |

## Get more or less detail

`-v` adds debugging lines and `-vv` adds much more. `-q` turns logging off: a log file is still
made, holding only its header line (`--no-log-file` makes none). To choose the file, use
`--log-file <path>`.

> [!CAUTION]
> A named log file is never emptied: each start adds to it, after a line such as
> `==== <date> <time> OpenBC Server 0.1.0 (<commit> <date>) ====`. The log holds players' addresses, names and chat.

The server never deletes or shortens logs. Delete the ones you no longer need.

## Related

- [Troubleshooting](troubleshooting.md)
- [Privacy and telemetry](privacy-and-telemetry.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux. The sample lines are from runs with a
computer player; the other messages are read from the source.*
