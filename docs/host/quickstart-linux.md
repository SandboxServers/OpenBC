# Quickstart: host a game on Linux

In these steps you build the server, start it and get a friend into the game. It takes a few typed commands. Your server
stays off the public server lists.

## Prerequisites

- A Linux PC with a terminal, and the right to use `sudo`. The PC doesn't need the game installed.
- A friend with an unchanged Bridge Commander 1.1.
- For this first try, both PCs on the same network. For the internet, do this first, then see
  [Router, ports and firewall](router-ports-firewall.md).

## Steps

1. Open a terminal and install the tools. These commands are for Ubuntu and Debian:

   ```bash
   sudo apt update
   sudo apt install git build-essential
   ```

2. Download the server and build it:

   ```bash
   git clone https://github.com/SandboxServers/OpenBC.git
   cd OpenBC
   make server
   git rev-parse --short HEAD
   ```

   The last line prints the commit you built. Write it down: the server doesn't tell you.

3. Start it, from the `OpenBC` folder:

   ```bash
   ./build/openbc-server --no-master --console
   ```

4. If your PC runs a firewall, [let the server through](router-ports-firewall.md#let-the-server-through-your-firewall).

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
| `Checksum validation: on` | The server read a manifest and checks players' files. | `off`: it found no manifest. Check that you're in the `OpenBC` folder, and any `manifest` line in `server.toml`. |
| `Damage authority: server` | The server read ship data. | `client (relay-only, no registry)`: it found no `data`. Check the same things. |

To fix a wrong line, press Ctrl+C, correct the cause and start again. One good line doesn't stand in for another. If you
add `--no-checksum`, players aren't checked even though the second line can still say `on`.

## Get your friend in

1. **By search:** in the game, your friend chooses multiplayer, joins a game, chooses **LAN** and searches.
2. **By address:** if the search finds nothing, your friend enters your PC's address. `hostname -I` shows it.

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

The server stops when you press Ctrl+C, and also when you close the terminal. To keep it running, see
[Run the server as a service](run-as-a-service.md).

## Next steps

- [Configure your server](configure.md)
- [Router, ports and firewall](router-ports-firewall.md)
- [Troubleshooting](troubleshooting.md)

*Applies to the main branch (there are no releases yet), on Linux. The build and the three lines were tried under WSL
(Ubuntu) at commit `b1a0087`, with a computer player in place of a friend.*

<!-- to revisit when in main: no start without ship data or file list; server.toml setting: unlisted but found at home -->
