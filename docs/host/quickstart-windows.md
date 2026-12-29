# Quickstart: host a game on Windows

In these steps you download two things, start the server and get a friend into the game. You don't need Git or any
programming tools. Your server stays off the public server lists.

## Prerequisites

- A Windows PC. The server doesn't need the game installed. You can also play on the same PC.
- A friend with an unchanged Bridge Commander 1.1.
- For this first try, both PCs on the same network. For the internet, do this first, then see
  [Router, ports and firewall](router-ports-firewall.md).

## Steps

1. Download [the OpenBC files](https://github.com/SandboxServers/OpenBC/archive/refs/heads/main.zip).
2. Right-click the ZIP file and choose **Extract All**. Open the folders until you see `server.toml`. This is your
   **server folder**.
3. Open [the OpenBC build page](https://dev.azure.com/SandboxServers/abc3817e-92a1-4130-8fc9-df7d40653ecc/_build?definitionId=11).
   Open the newest run of the `main` branch in which the Windows job succeeded. Open its published artifacts and
   download `openbc-windows`. Write down the run's number; it tells you which version you have.
4. Extract that download. Copy `openbc-server.exe` into your server folder, next to `server.toml`.
5. In your server folder, make a text file with these three lines and save it as `start.bat`. In Notepad's **Save as**
   box, set **Save as type** to **All files**, or you get `start.bat.txt`.

   ```bat
   cd /d "%~dp0"
   .\openbc-server.exe --no-master --console
   pause
   ```

6. Double-click `start.bat`. A black window opens and stays open while the server runs.

> [!NOTE]
> Windows may warn you that the program comes from an unknown publisher, because it isn't signed. It may also ask
> whether to let it through the firewall. Friends can't reach the server unless you allow it for the kind of network
> you're on.

> [!IMPORTANT]
> Don't copy `openbc-server.exe` somewhere else and run it on its own. Without the files around it, the server still
> starts, but it checks nobody's game files, has no ship data and announces itself publicly.

The build page is not a release. It keeps old builds only for a while. If there's nothing to download,
[build the program yourself](build-from-source.md#windows).

## Check that it works

The window shows these lines:

```text
Listening on port 22101 (8 max players)
Checksum validation: on (manifest loaded)
Damage authority: server (...)
```

If it says `Checksum validation: off`, `start.bat` isn't in the server folder.

## Get your friend in

1. In the game, your friend chooses multiplayer, joins a game, chooses **LAN** and searches.
2. If the search finds nothing, your friend enters your PC's address. To find it, open **Command Prompt**, type
   `ipconfig` and read the **IPv4 Address** of your network connection.
3. Join the same way. On the PC the server runs on, you can enter the address `127.0.0.1`.
4. Each of you chooses a ship.
5. Ask your friend to target you, name your ship's class and watch you turn. Then swap. Seeing your own ship isn't
   enough.

If one of you can't see the other, see [My friend can't see my ship](../play/friend-cant-see-my-ship.md).

To stop the server, press Ctrl+C in its window. If Windows asks whether to end the batch job, type `Y`.

![start.bat starts the server in its folder; you and a friend on the same network join it.](images/server-folder.drawio.svg)

## Next steps

- [Configure your server](configure.md)
- [Router, ports and firewall](router-ports-firewall.md)
- [Troubleshooting](troubleshooting.md)

*Applies to the main branch (there are no releases yet), on Windows.*

<!-- to revisit when in main: no start without ship data or file list; server.toml setting: unlisted but found at home; --version with the exact build -->
