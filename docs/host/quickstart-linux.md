# Quickstart: host a game on Linux

In these steps you build the server, start it and get a friend into the game. It takes a few typed commands. Your server
stays off the public server lists.

## Prerequisites

- A Linux PC with a terminal, and the right to use `sudo`. The server doesn't need the game.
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
   ```

3. Start it, from the `OpenBC` folder:

   ```bash
   ./build/openbc-server --no-master --console
   ```

4. If your PC runs a firewall, [let the server through](router-ports-firewall.md#let-the-server-through-your-firewall).

## Check that it works

The terminal shows these lines:

```text
Listening on port 22101 (8 max players)
Checksum validation: on (manifest loaded)
Damage authority: server (...)
```

If it says `Checksum validation: off`, you started it from another folder. Press Ctrl+C, run `cd OpenBC` and start
again.

## Get your friend in

1. In the game, your friend chooses multiplayer, joins a game, chooses **LAN** and searches.
2. If the search finds nothing, your friend enters your PC's address. `hostname -I` shows it.
3. If you play too, join the same way.
4. Each of you chooses a ship.
5. Ask your friend to target you, name your ship's class and watch you turn. Then swap. Seeing your own ship isn't
   enough.

If one of you can't see the other, see [My friend can't see my ship](../play/friend-cant-see-my-ship.md).

The server stops when you press Ctrl+C, and also when you close the terminal. To keep it running, see
[Run the server as a service](run-as-a-service.md).

## Next steps

- [Configure your server](configure.md)
- [Router, ports and firewall](router-ports-firewall.md)
- [Troubleshooting](troubleshooting.md)

*Applies to the main branch (there are no releases yet), on Linux.*

<!-- to revisit when in main: no start without ship data or file list; server.toml setting: unlisted but found at home -->
