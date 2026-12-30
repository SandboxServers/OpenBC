# Configure your server

Change `server.toml` in the server folder, then restart the server. Every setting is optional.

## Prerequisites

A server that [starts](README.md). On Windows, edit the file with Notepad.

## Steps

1. Open `server.toml`.
2. Change the values of lines that are there, and keep each under its `[section]` heading. For example:

   ```toml
   [server]
   name        = "Friday night"
   max_players = 5                # one seat is the server's own: four players

   [game]
   map        = "Multiplayer.Episode.Mission2.Mission2"   # team deathmatch
   system     = 3                 # which star system, 1 to 9 in the stock game
   time_limit = 20                # minutes, -1 for none
   ```

   A key written twice stops the server from starting.

3. Stop the server with Ctrl+C and start it again.

## Check that it works

With the sample above, the first lines include these:

```text
Listening on port 22101 (4 max players)
Server name: Friday night | System: Multi3 (TDM)
```

`4 max players` is right for `max_players = 5`: the server keeps one seat for itself. `Multi3` is star system 3, and
`TDM` is team deathmatch. The time limit isn't printed here.

- A misspelt key is named and passed over:
  `config: warning: server.toml line 2: [server].nmae is no setting and is passed over, did you mean name?`
- A value that isn't allowed, or a file that can't be read, stops the server and says why.

## The command line wins

Anything you give on the command line, such as in `start.bat`, wins over the file. With the sample file, this start
shows the name `Saturday`:

```bash
./build/openbc-server --no-master -n Saturday
```

On Windows, put `-n Saturday` on the server's line in `start.bat`.

To keep the file as it came, copy it, change the copy and start the server with `--config <your-file>`.

The game modes and star systems are listed in [Game modes and scoring](../reference/game-modes-and-scoring.md), all keys
in [server.toml](../reference/server-toml.md), and all options in
[Command-line options](../reference/command-line-options.md).

## Related

- [Passwords and bans](passwords-and-bans.md)
- [Public or private](public-or-private.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
