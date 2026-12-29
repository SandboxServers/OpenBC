# Set a password and ban players

A password keeps strangers out. The ban list keeps out an address. The `kick` command removes a player who's in.

## Set a password

1. In `server.toml`, under `[server]`, add:

   ```toml
   password = "<your-password>"
   ```

   Use 15 characters or fewer, because the game's password box takes no more. Capital and small letters A to Z count
   as the same.

2. Restart the server.

You can also start it with `--password <text>`, but other users of the PC can then see it in the list of running
programs.

**Check:** a player who enters a wrong password sees `Disconnected: Incorrect Password`, and the server logs
`Turning a connect away, reason 2`.

## Remove a player

Start the server with `--console`. Type `players` to see the names, then:

```text
kick <name>
```

A kicked player can join again. See [Console commands](../reference/console-commands.md).

## Ban a player

1. Find the player's address in the log, in the line `Player connected from <address>:<port>`.
2. In the server folder, make or open `banlist.txt` and add the address on its own line, without the port.
3. `kick` the player. A ban stops the next join; it doesn't remove anyone.

A `255` in an address stands for any number in that place. Lines starting with `#` are comments. The server reads the
file again when someone tries to join, so you don't need to restart. To lift a ban, remove the line. Deleting the file
doesn't lift anything while the server runs.

A player's address can change, so a ban isn't a lock. Use a password too.

**Check:** the banned player sees `You have been banned`, and the server logs `Turning a connect away, reason 5`.

## Related

- [Files and folders](../reference/files-and-folders.md#ban-list)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
