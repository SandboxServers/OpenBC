# Messages and exit codes

Find the message `openbc-server` printed, and see what it means and what to do.

The messages are copied from the source at main `b05ba09f`; `...` stands for the part that changes. A log line shows
the time, the level, an area in brackets and the message. A line without them was printed before the log was open. The
game's own screen messages are in [Why was I refused?](../play/why-was-i-refused.md).

## Exit codes

| Exit code | Meaning |
|---|---|
| `0` | `--help`, `--version`, or a normal stop: Ctrl+C, a kill signal or a closed window. |
| `1` | The server didn't start. The message above says why. |

Another code, or no message, isn't something the server does on purpose. [Report it](../host/report-a-bug.md) with the
log.

## The command line and settings file

| Message | Area | Meaning | What to do |
|---|---|---|---|
| `unknown option ...` | start | A word isn't an option. | Check [Command-line options](command-line-options.md). |
| `... wants a value` | start | An option stands without its value. | Add it. For a password that starts with `--`, use `--password=<text>`. |
| `... wants a number from ...` | start | A number is out of range or isn't a number. | Correct it. |
| `... wants 1 to 254, or -1 for none` | start | A time or frag limit is out of range. | Correct it. |
| `--bind wants an address` | start | `--bind` didn't get four numbers with dots. | Give an address such as `127.0.0.1`. |
| `is given twice, with two values` | start | One option has two different values. | Keep one. |
| `there is no file` | start | The file named with `--config` doesn't exist. | Correct the path. |
| `is not allowed: it takes a whole number` | config | A number in `server.toml` is out of range. | Correct the key the line names. |
| `failed to parse` | config | `server.toml` isn't valid TOML. | Fix the line it names. |
| `not starting with` | start | The settings file was refused. | Read the line above. |
| `--no-lan leaves port` | init | `-p` is the local search port, which `--no-lan` leaves alone. | Use another port. |
| `--lab-orders needs --no-master` | lab | A test option without its guard. | Add `--no-master`. |

## Data, files and network at start

| Message | Area | Meaning | What to do |
|---|---|---|---|
| `manifests in manifests/: choose one with --manifest` | init | Several manifests. | Name one, or keep one. |
| `Failed to load manifest: ...` | init | The manifest can't be read. | Check the path and the file. |
| `... does not list ...: players may join with changed ...` | init | The manifest leaves out the folders named, as one from an older tool leaves out scripts/Multiplayer. Those files aren't checked. The server still starts. | Make it again with `openbc-hash generate`. |
| `openbc-server: not starting.` | (none) | Something the server can't do without is missing. The lines below say what. | Read them. |
| `No ship data: looked for` | (none) | No ship data in `data/` of the folder you started in. | Start from the OpenBC folder, or use `--data`. |
| `No file list: looked for` | (none) | No manifest in `manifests/` of the folder you started in. | Start from the OpenBC folder, or use `--manifest`. `--no-checksum` runs without file checks. |
| `Players' files are not checked, and the server is on the public list` | init | `--no-checksum` on a listed server. It still starts. | Check files, or use `--no-master`. |
| `collision cubes of ... for a large ship` | (none) | A ship is too large for the usual collision grid, so coarser cubes are used. | Nothing. |
| `Several sets of ship data in data/` | init | More than one data set. | Name one with `--data`. |
| `Failed to load ship registry: ...` | init | The ship data can't be loaded. | Check the folder. See [Profile metadata](profile-format.md). |
| `No data for map` | init | The star system's map is missing. Ships and shots pass through what's on it. | Use a data folder with `maps/`. |
| `The data of map ... is damaged or more than the server takes: ...` | init | The map's file can't be used, and the server doesn't start. | Choose another map with `--system`, or make the data again. |
| `Map ... is not fit for multiplayer: ...` | init | The data says that this map can't be the same for all players; the text gives the reason. The server doesn't start on it. | Choose another map with `--system`. |
| `Map ... is left out, it is not fit for multiplayer: ...` | init | The same for a map from the list or from `--all-maps`. The other maps are played. | Nothing. |
| `There is no map ...` | init | No stock system has that number and the data has no map for it. | Correct `--system`. |
| `Cannot play ...: ...` | (none) | The server knows nothing usable about the mission; the text gives the reason. | Choose another mission with `-m`, or data that has it; see `report.txt` of `tools/mod_data.py`. |
| `This mission has no score limit: ...` | init | A starbase mission counts the defenders' kills, not points. | Nothing. |
| `No starbase in this mission: the data has no ship ...` | game | The mission names a starbase that the data lacks. | Use data that has it. |
| `... in the timings is not a number` | (none) | A `timings` entry of the data is wrong, and the data is refused. | Correct the file. |
| `Cannot write track file: ...` | init | The `--track` file can't be opened. | Choose another path. |
| `Cannot write recording: ...` | init | The `--record` file can't be opened. | Choose another path. |
| `Failed to initialize networking` | init | The system's networking didn't start. | Restart the PC and report it if it stays. |
| `Cannot read the ban list` | init | The file named with `--banlist` can't be read. | Correct the path. |
| `Failed to bind port ...` | init | The game port can't be opened. | Close the other program, or use `-p` with `--no-lan`. |
| `Could not bind LAN query port` | init | Local search won't find this server. The server still starts. | Join by address. |
| `DNS resolution failed for: ...` | master | A master server's name wasn't found. | Check the name and the internet connection. |
| `Module loading failed` | init | A module stopped the start, after the server had printed its opening lines. | Read the module line above. |
| `was built for an older server` | module | A module doesn't fit this server. | Rebuild the module. |
| `missing entry point` | module | A library isn't an OpenBC module. | Check the `dll` path. |

## While the server runs

| Message | Area | Meaning | What to do |
|---|---|---|---|
| `Registered with` | master | A master server answered. It isn't proof that players see you listed. | Look for your game in a browser. |
| `Player connected from` | net | A game reached the server. | Nothing. |
| `Turning a connect away, reason` | net | Refused at the door: 2 wrong password, 5 banned, 3 full. | See [Why was I refused?](../play/why-was-i-refused.md). |
| `Server full, refusing` | net | No free seat. | Wait, or raise `max_players`. |
| `waits for the next round` | net | Someone joined while results were shown. | Nothing. |
| `waited in vain for the next round` | net | No round started within 46 seconds. | Check `restart_after`. |
| `wrong file` | handshake | A player's file differs or is missing. | The player needs an unchanged game. |
| `not version` | handshake | A player has another game version. | They need version 1.1. |
| `was refused and did not leave` | net | The server removed a refused player's seat after 45 seconds. | Nothing. |
| `ship initialized:` | game | A player's ship was accepted. | Nothing. |
| `which the game lacks, rejecting` | cheat | The server's data has no such ship. | [My friend can't see my ship](../play/friend-cant-see-my-ship.md) |
| `which no player flies, rejecting` | cheat | The ship is the server's own. | The player chooses another. |
| `has not, rejecting` | cheat | The player's ship has systems the server's copy lacks. | The player needs the stock ship. |
| `with changed figures` | state | A ship's figures differ, and the player was removed. | The player needs the stock ship. |
| `thrown out by the owner` | net | A `kick` command removed a player. | Nothing. |
| `may be any of ... players` | net | The typed name fits more than one player. | See [Console commands](console-commands.md#names). |
| `timed out (no packets)` | net | Nothing heard from a player for 45 seconds. | Check their network. |
| `Restored score for reconnecting player` | handshake | A player came back in the same round. | Nothing. |
| `Long tick:` | tick | One step took more than 33 ms. | See [Sizing and performance](../host/sizing-and-performance.md). |
| `Lines dropped because their writer fell behind` | log | The disk or window was too slow. The log has holes. | Use a faster disk or less detail. |
| `events were lost` | telemetry | The telemetry target was full or unreachable. | Check the store. |
| `Server stopped.` | shutdown | A normal stop. | Nothing. |

A word in the `cheat` area is the server's label for a message it refuses. It doesn't prove that the player cheated: a
mod does the same.

## Related

- [Read the log](../host/read-the-log.md)
- [Troubleshooting](../host/troubleshooting.md)

*Applies to the main branch. There are no releases yet.*
