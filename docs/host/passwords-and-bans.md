# Set a password and ban players

A password keeps out people who don't know it. The `kick` command removes a player once. The ban list refuses an address
the next time it tries to join.

| To | Use | It takes effect |
|---|---|---|
| ask every player for a password | `password` in `server.toml` | after a restart |
| remove a player now, who may come back | `kick` | at once |
| refuse a player from now on | `banlist.txt` | at their next try |
| remove a player and keep them out | both `banlist.txt` and `kick` | at once |

## Set a password

1. In `server.toml`, under `[server]`, add:

   ```toml
   password = "<your-password>"
   ```

   Use 15 characters or fewer, because the game's password box takes no more. Capital and small letters A to Z count
   as the same.

2. Restart the server.

You can also start it with `--password <text>`, but other users of the PC can then see it in the list of running
programs. The file holds the password as plain text, so don't share it.

**Check:** try to join with a wrong password. The player sees `Disconnected: Incorrect Password`, and the server logs
`Turning a connect away, reason 2`. Then join with the right one.

## Remove a player once

Start the server with `--console`. Type `players` to see the names, then:

```text
kick <name>
```

For example, `kick Kim`. The log shows `Kim thrown out by the owner` and `kicked Kim`, and Kim can join again. If the
name matches nobody, or more than one player, nobody is removed. See
[Console commands](../reference/console-commands.md).

## Refuse the next join

1. Find the player's address in the log, in the line `Player connected from <address>:<port>`.
2. In the server folder, make or open `banlist.txt` and add the address on its own line, without the port.
3. To remove them now as well, `kick` them. A ban alone doesn't remove anyone.

A `255` in an address stands for any number in that place. Lines starting with `#` are comments. A line can also be a
host name. You don't need to restart: the server reads the file again when someone tries to join. It looks up a changed
host name only once the server is empty.

To lift a ban, remove the line. Deleting the file doesn't lift anything while the server runs.

**Check:** the banned player sees `You have been banned`, and the server logs `Turning a connect away, reason 5`.

A player's address can change, so a ban isn't a lock. Use a password too.

## Related

- [Files and folders](../reference/files-and-folders.md#ban-list)

*Applies to the main branch (there are no releases yet), on Windows and Linux. The log lines were seen with a computer
player; what the player's screen says is from our records of the game, not tried again for this page.*
