# Look up a setting or game rule

Find the thing by what you'd call it. Each page gives the exact name, the values it takes and the default.

| Looking for | Also called, or measured in | Page |
|---|---|---|
| server name, port, password, seats | `name`, UDP port, `max_players`; one seat is the server's own | [server.toml](server-toml.md#server) |
| game mode, star system | `map`, mission name; system 1 to 9, more with a mod's data | [Game modes and scoring](game-modes-and-scoring.md) |
| time limit | minutes | [server.toml](server-toml.md#game) |
| score limit, frag limit | ten thousands of points, or kills | [When a round ends](game-modes-and-scoring.md#when-a-round-ends) |
| time between rounds | `restart_after`, seconds | [The next round](game-modes-and-scoring.md#the-next-round) |
| points, kills, team damage | one point for 10 units of damage to a destroyed ship | [Points, kills and deaths](game-modes-and-scoring.md#points-kills-and-deaths) |
| an option to start the server or a bot with | switch, flag | [Command-line options](command-line-options.md) |
| `players`, `kick` | admin commands | [Console commands](console-commands.md) |
| logs, ban list, master server list, data folders | `banlist.txt`, `masterserver.txt` | [Files and folders](files-and-folders.md) |
| ship figures | hull, shields, species | [Ship data](ship-data.md) |
| a message the server printed, an exit code | error, warning | [Messages and exit codes](diagnostics.md) |
| which setting wins, what happens on a bad value | precedence, startup order | [Startup order and effective configuration](startup-contract.md) |
| which computers and versions work | platform, macOS | [Version and platform matrix](compatibility.md) |
| what sets the server up for a game | profile, mod | [Profile metadata and schema](profile-format.md) |
| what a word means | seat, manifest, master server | [Glossary](glossary.md) |

For what a log line means, see [Read the log](../host/read-the-log.md). For messages between the games and the server,
see the [protocol reference](../protocol/protocol-reference.md).

*Applies to the main branch. There are no releases yet.*
