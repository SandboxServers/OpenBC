# Configure your server

Change `server.toml` in the server folder, then restart the server. Every setting is optional.

## Prerequisites

A server that [starts](README.md). On Windows, edit the file with Notepad.

## Steps

1. Open `server.toml`.
2. Change the values you want. Keep each one under its `[section]` heading. For example:

   ```toml
   [server]
   name        = "Friday night"
   max_players = 5                # one seat is the server's own: four players

   [game]
   map        = "Multiplayer.Episode.Mission2.Mission2"   # team deathmatch
   system     = 3                 # which star system, 1 to 9
   time_limit = 20                # minutes, -1 for none
   ```

   Change the lines that are there. A key written twice stops the server from starting.

3. Stop the server with Ctrl+C and start it again.

The game modes and star systems are listed in [Game modes and scoring](../reference/game-modes-and-scoring.md).

Anything you give on the command line, such as in `start.bat`, wins over the file. All keys are in
[server.toml](../reference/server-toml.md), and all options in
[Command-line options](../reference/command-line-options.md).

To keep the file as it came, copy it and start the server with `--config <your-file>`.

## Check that it works

Read the first lines the server prints. A misspelt key is named, with a line starting `config: warning:`. A value that
isn't allowed stops the server and says why.

## Related

- [Passwords and bans](passwords-and-bans.md)
- [Public or private](public-or-private.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
