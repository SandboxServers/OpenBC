# Host and play one verified game

You start a server, check three lines it prints, get a ship into the game and stop the server safely. There are two
places you can finish: with a server you've checked, or with a game two people have flown together.

## Prerequisites

- A Windows or Linux PC for the server. It doesn't need the game.
- A friend with an unchanged Bridge Commander 1.1. For a shared flight you need a second player, on a second PC with its
  own copy of the game. You can be one of them.
- Both on the same network for this first try.

## Steps

1. Get a matching program and files: [Choose a compatible build and data set](builds.md).
2. Start the server as your quickstart says: [Windows](../host/quickstart-windows.md) or
   [Linux](../host/quickstart-linux.md). Both use `--no-master`, which keeps it off the public server lists.
3. Read the first lines.

## Read the three lines

| Line | What it tells you | What it doesn't tell you |
|---|---|---|
| `Listening on port 22101 (8 max players)` | The server got the port. | That anyone can reach it. |
| `Checksum validation: on` | A manifest was read, and players' files are checked. | Anything about ships. |
| `Damage authority: server (...)` | Ship data was read, so the server works out damage. | That every ship in a player's game matches it. |

If you see `openbc-server: not starting.` instead, the usual cause is that the server was started from another folder,
so it found no `manifests` or `data`. The message says where it looked.

> [!CAUTION]
> With `--no-checksum`, the server takes players whatever their files, and says `Checksum validation: off
> (--no-checksum)`. Don't use that option for this test.

## Get a ship in

1. Your friend searches the local network in the game, or joins by your PC's address. See
   [Join a server](../play/join-a-server.md).
2. Your friend chooses a ship.
3. Look in the server's window for `Player connected from`, and then `ship initialized:` with the ship's class.

## Finish line 1: the server is checked

You're done here if you host without playing. The three lines are right, and the log shows `ship initialized:` with the
class your friend chose. That shows the server took the ship. It doesn't show that anyone else can see it.

## Finish line 2: a shared flight

This takes two players and two screens.

1. Each of you chooses a ship.
2. Your friend targets you, reads back your ship's class and watches you turn.
3. Swap.

A ship on your own screen isn't enough, because your game shows it before the server has accepted it. If a ship is
missing, see [My friend can't see my ship](../play/friend-cant-see-my-ship.md).

## Nobody to fly with yet?

Stop the server and start it again with `--captains 1` added. It runs a [computer captain](../how-it-works/bots.md) for
you to fight, which takes no player's seat. This needs the program `openbc-bot` in the same folder as the server:

- **Windows:** a build's download already holds `openbc-bot.exe` beside `openbc-server.exe`. Add `--captains 1` to the
  line in `start.bat`. If your download has no `openbc-bot.exe`, take a newer build.
- **Linux and macOS:** run `make bot` in the `OpenBC` folder. It puts `openbc-bot` in `build/`, beside the server.

A fight with a
captain doesn't show that two people's games see each other, so it isn't finish line 2.

## Stop safely

Press Ctrl+C in the server's window once. The server tells the players first. A second Ctrl+C stops it without waiting.
Scores aren't saved when the server stops. On Windows, if you're asked whether to end the batch job, type `Y`.

## Next steps

- [Send a friend an invitation](invite.md)
- [Configure your server](../host/configure.md)
- [Router, ports and firewall](../host/router-ports-firewall.md), for a friend on the internet

*Applies to the main branch, on Windows and Linux. The messages are read from the server's source
([main.c](../../src/server/main.c), [server_dispatch.c](../../src/server/server_dispatch.c)).*
