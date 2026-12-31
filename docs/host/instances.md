# Run independent servers on one machine

Give each server its own folder and its own port. Then their settings, ban lists and logs stay apart.

## When you need it

You want a second game mode running, or more players than one server takes: eight by default, 16 at most.

## Prerequisites

A server that [works](README.md), and enough of the PC left over; see [Sizing and performance](sizing-and-performance.md).

## Steps

1. Make one folder per server, each a full copy with its own `server.toml` and `banlist.txt`.
2. Give each its own port and name. For the second one, in its `server.toml`:

   ```toml
   [server]
   port = 22102
   name = "Friday night 2"

   [gamespy]
   lan_discovery = false
   ```

   Use a port from 22101 to 22201, which the game's LAN search asks. `lan_discovery = false` leaves port 6500 to the
   first server; without it the second one warns `Could not bind LAN query port 6500` and goes on. Change the lines
   that are there.

3. Start each from its own folder. The log is written there.
4. For each port that needs it, add a [firewall rule](router-ports-firewall.md#let-the-server-through-your-firewall)
   and a router forward.
5. Write down who looks after each one: who may restart it, and where its folder is.

On Linux with [services](run-as-a-service.md), make one unit file per server, such as `openbc.service` and
`openbc-2.service`, each with its own `WorkingDirectory` and `ExecStart`. On Windows, make one `start.bat` in each
folder.

## Check that it works

Each window shows its own `Server name:` and `Listening on port`. The LAN search should list both (read from the
original's code; not tried with two servers and a game).

> [!IMPORTANT]
> The stock game joins by address on port 22101 only, and doesn't understand a port typed behind the address (read in
> the game's own code). A server on another port is reached through the game's LAN search or the internet server list.
> We haven't tried the list with the stock game, so count on the second server for players on your network only.

## Related

- [Configure your server](configure.md)
- [Upgrade and roll back](upgrade-and-roll-back.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
