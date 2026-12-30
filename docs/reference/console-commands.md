# Console commands

With `--console`, you can type commands to a running server to see who's in and to remove a player.

```sh
./build/openbc-server --console
```

In a Windows server folder, the command is `.\openbc-server.exe --console`.

Type a command and press Enter. The answer appears in the log.

| Command | What it does |
|---|---|
| `players` | Lists the players, including those waiting for the next round. |
| `kick <name>` | Removes the player with that name. |

## Example

With one player in, `players` answers in this form:

```text
[00:03:12.004] [INFO ] [console] player <name>
```

To remove somebody, type `kick <name>` with the spelling that `players` printed. The answer is one of:

- `kicked <name>`: the player was removed.
- `kicked nobody: no one player is called <name>`: no player has that name, or more than one fits. Run `players`
  again and copy the spelling. If two names look the same as shown, typing can't tell them apart.
- `commands: players, kick NAME`: the line wasn't a command.

A waiting player is listed by `players` too and can be removed the same way.

A server run as a service has no window to type in, so these commands aren't there.

## Names

- Type the name as `players` shows it. Capital letters matter.
- A character your keyboard can't type shows as `?`. Type the `?`.
- A space at the end of a name shows as `_`. Type the `_`.
- If what you type fits more than one player, nobody is removed.

A removed player can join again. To keep them out, add them to [the ban list](files-and-folders.md#ban-list).

To stop the server, press Ctrl+C. It tells the players first. Press Ctrl+C again to stop without waiting.

*Applies to the main branch. There are no releases yet.*
