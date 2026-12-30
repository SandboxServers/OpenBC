# Console commands

With `--console`, you can type commands to a running server: see who's in, talk to players, remove them, or start a new round.

```sh
./build/openbc-server --console
```

In a Windows server folder, the command is `.\openbc-server.exe --console`.

Type a command and press Enter. The answer appears in the log.

| Command | What it does |
|---|---|
| `players` | Lists the players, including those waiting for the next round. |
| `kick <name>` | Removes the player or captain with that name. |
| `status` | Shows the build, time up, map, seats taken, round and tick times. |
| `say <text>` | Sends a chat line to everybody. |
| `tell <name> <text>` | Sends a chat line to one player. |
| `ban <name>` | Adds the player's address to the ban list and removes everyone on it. An address works too. |
| `unban <address>` | Takes the address out of the ban list. |
| `end` | Ends the round. |
| `restart` | Ends the round if need be and starts the next at once, or, while a ship is in warp, as soon as [nobody is](server-toml.md). Says which. |
| `shutdown <seconds> <text>` | Tells the players, then stops the server. The text is optional. `shutdown cancel` calls it off. |
| `password <text>` | Changes the password for those who join from now on. `password none` removes it. |
| `captains <n>` | Changes the number of computer captains. |

The same commands work from another program or machine with [remote administration](../guides/remote-administration.md).

## Example

With one player in, `players` answers in this form:

```text
[00:03:12.004] [INFO ] [console] player <name>
```

To remove somebody, type `kick <name>` with the spelling that `players` printed. The answer is one of:

- `kicked <name>`: the player was removed.
- `kicked nobody: no one player is called <name>`: no player has that name, or more than one fits. Run `players`
  again and copy the spelling. If two names look the same as shown, typing can't tell them apart.
- A line that starts with `commands:` and lists them all: the line wasn't a command.

A waiting player is listed by `players` too and can be removed the same way.

A server run as a service has no window to type in, so use [remote administration](../guides/remote-administration.md) there.

## Names

- Type the name as `players` shows it. Capital letters matter.
- A character your keyboard can't type shows as `?`. Type the `?`.
- A space in a name shows as `_`. Type the `_`.
- If what you type fits more than one player, nobody is removed.

A removed player can join again. To keep them out, add them to [the ban list](files-and-folders.md#ban-list).

To stop the server, press Ctrl+C. It tells the players first. Press Ctrl+C again to stop without waiting.

*Applies to the main branch. There are no releases yet.*
