# Rehearse recovery on a spare installation

Restore your backup into a separate folder and get the same result a player sees, before you need it in a hurry.

## When you need it

Once after your first backup, and again after an upgrade.

## Prerequisites

- A [backup](back-up.md) with your settings, the program, its `data` and `manifests`, and the commit written down.
- A spare folder, on this PC or another.
- A friend with the game, or on Linux [a bot](../reference/command-line-options.md#openbc-bot).

## Steps

1. Note what you expect: the server's name, the player limit, the mode and system, and a ship class.
2. Restore into a **new** folder. Don't write over the one in use.
   - **From a whole-folder copy:** copy it to the new folder.
   - **Linux, from your own files:** build the same commit, then copy your files in.

     ```bash
     git clone https://github.com/SandboxServers/OpenBC.git OpenBC-drill
     cd OpenBC-drill
     git checkout <commit>
     make server
     cp <backup>/server.toml .
     cp <backup>/banlist.txt .
     ```

3. Start the restored server from its folder, beside the one in use: on another port, and unlisted.

   ```bash
   ./build/openbc-server --no-master --no-lan -p 22102
   ```

   On Windows:

   ```bat
   .\openbc-server.exe --no-master --no-lan -p 22102
   ```

4. Join it and choose the ship class you noted. If your server has a password, use a stock game: the bot can't give
   one. Without a password, on one Linux PC, a bot can do it:

   ```bash
   make bot
   ./build/openbc-bot --join 127.0.0.1:22102 --ship sovereign --duration 10
   ```

## Check that it works

Compare with your notes:

- `Server name:` and `Listening on port 22102 (... max players)` show your name and limit.
- `Checksum validation: on` and `Damage authority: server (...)`.
- `ship initialized:` shows the class you chose.
- If you use a password, a wrong one is refused.

With two players, also [target each other](quickstart-linux.md#finish-line-2-a-shared-flight). Then stop the spare
server with Ctrl+C. Delete its folder when you no longer need it, since it holds copies of your password and ban list.

If something differs, your backup is missing a file or has a different build. Fix the backup now.

## Related

- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux. The Linux steps with a bot were tried
under WSL at commit `b1a0087`; the Windows steps weren't.*
