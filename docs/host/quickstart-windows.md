# Quickstart: host a game on Windows

In these steps you download a program and its files, start the server and get a friend into the game. You don't need
Git or any programming tools. Your server stays off the public server lists.

## Prerequisites

- A Windows PC. The server doesn't need the game installed. You can also play on the same PC.
- A friend with an unchanged Bridge Commander 1.1.
- For this first try, both PCs on the same network. For the internet, do this first, then see
  [Router, ports and firewall](router-ports-firewall.md).

## Steps

The program and the files around it have to come from the same commit (one saved version of the source). So you choose
the build first.

1. Open [the OpenBC build page](https://dev.azure.com/SandboxServers/abc3817e-92a1-4130-8fc9-df7d40653ecc/_build?definitionId=11).
   Open the newest run of the `main` branch in which the **Windows job** succeeded. A run can show as failed because
   another system failed, and still have a good Windows job. Write down the run's number and the commit it was built
   from. Download its `openbc-windows` artifact.
2. Download the files for that commit. In your browser's address bar, type this, with the commit from step 1 in place
   of `<commit>`:

   ```text
   https://github.com/SandboxServers/OpenBC/archive/<commit>.zip
   ```

3. Right-click each ZIP file and choose **Extract All**. In the files from step 2, open the folders until you see
   `server.toml`. This is your **server folder**. Copy `openbc-server.exe` into it from the artifact.
4. In the server folder, make a text file with these three lines and save it as `start.bat`. In Notepad's **Save as**
   box, set **Save as type** to **All files**, or you get `start.bat.txt`.

   ```bat
   cd /d "%~dp0"
   .\openbc-server.exe --no-master --console
   pause
   ```

   Before you start it, the folder looks like this. Other files in it don't matter here.

   ```text
   <server folder>\
   ├── openbc-server.exe    the program, from the artifact
   ├── start.bat            you made it; it starts the program in this folder
   ├── server.toml          your settings
   ├── manifests\           what a player's game files must match
   └── data\                ship data, which the server needs to work out damage
   ```

5. Double-click `start.bat`. A black window opens and stays open while the server runs.

> [!NOTE]
> Windows may warn you that the program comes from an unknown publisher, because it isn't signed. It may also ask
> whether to let it through the firewall. Friends can't reach the server unless you allow it for the kind of network
> you're on.

The build page is not a release, and it keeps old builds only for a while. The download worked without signing in when
we tried it from the command line on 29 December 2026. If you're asked to sign in, or there's nothing to download,
[build the program yourself](build-from-source.md#windows).

## Check that it works

Among the first lines are these three:

```text
Listening on port 22101 (8 max players)
Checksum validation: on (manifest loaded)
Damage authority: server (17 ships, 15 projectiles)
```

| Line | It shows | If it's different |
|---|---|---|
| `Listening on port ...` | The server got the port. It doesn't show that anyone can reach it. | `Failed to bind port`: see [Troubleshooting](troubleshooting.md#failed-to-bind-port). |
| `Checksum validation: on` | The server read a manifest and checks players' files. | `off`: it found no manifest. Check that `start.bat` is in the server folder, and any `manifest` line in `server.toml`. |
| `Damage authority: server` | The server read ship data. | `client (relay-only, no registry)`: it found no `data`. Check the same things. |

Stop the server and fix a wrong line before you invite anyone. One good line doesn't stand in for another. If you add
`--no-checksum`, players aren't checked even though the second line can still say `on`.

> [!IMPORTANT]
> Don't run `openbc-server.exe` on its own somewhere else. Without the files around it, the server still starts, but it
> checks nobody's game files and has no ship data, and without `--no-master` it announces itself publicly.

## Get your friend in

1. **By search:** in the game, your friend chooses multiplayer, joins a game, chooses **LAN** and searches.
2. **By address:** if the search finds nothing, your friend enters your PC's address. To find it, open
   **Command Prompt**, type `ipconfig` and read the **IPv4 Address** of your network connection. On the PC the server
   runs on, you can enter `127.0.0.1`.

Then your friend chooses a ship. If you play too, join the same way.

### Finish line 1: the server is checked

You can stop here if you only run the server. The three lines are right, and the window shows `ship initialized:` with
the class your friend chose. That shows the server took the ship, not that anyone else can see it.

### Finish line 2: a shared flight

This needs two players on two screens, each with their own copy of the game.

1. Each of you chooses a ship.
2. Your friend targets you, names your ship's class and watches you turn.
3. Swap.

Seeing your own ship isn't enough. If one of you can't see the other, see
[My friend can't see my ship](../play/friend-cant-see-my-ship.md).

To stop the server, press Ctrl+C in its window once. If Windows asks whether to end the batch job, type `Y`.

Your server folder should look like this:

```text
OpenBC-main\             your server folder
  start.bat              you make it; it starts the server here
  openbc-server.exe      from the build page
  server.toml            your settings
  manifests\             for the file checks
  data\                  ships and maps
```

## Next steps

- [Configure your server](configure.md)
- [Router, ports and firewall](router-ports-firewall.md)
- [Troubleshooting](troubleshooting.md)

*Applies to the main branch (there are no releases yet), on Windows. The server was started this way from a fresh
download of commit `b1a0087`, listening on this PC only. No game joined it in that try.*

<!-- to revisit when in main: no start without ship data or file list; server.toml setting: unlisted but found at home; --version with the exact build -->
