# How openbc-server is put together

openbc-server is a single program that does the job of the host in a Bridge Commander multiplayer game, without the
game. Unchanged Bridge Commander 1.1 games join it over the network, and it needs no game installed, unless you have it
run a mod's scripts.

![Stock games and openbc-bot talk to openbc-server over UDP. On the server computer, the network part, the simulation with the starbase and the sending part work in turn; the server reads its files, writes logs and, only if asked, sends telemetry. Master servers are optional.](images/server-architecture.drawio.svg)

## What runs where

| Thing | Where it runs |
|---|---|
| A player's game | On the player's computer. It flies the player's ship. |
| openbc-server | On one computer. It keeps the shared copy of every ship. |
| A [bot](bots.md) | A separate program, `openbc-bot`, that joins over the network like a player. |
| The server's own ships: the starbase, and stations if asked for | Inside the server. They have no computer or connection of their own. |
| [Computer captains](bots.md#captains-the-server-runs-itself), if asked for | `openbc-bot` programs that the server starts beside itself. |
| Master servers | Elsewhere on the internet. Optional: `--no-master` keeps you off them. |
| Telemetry collector | Wherever you point it. Off unless you name one. |

A game needs no bot, no recorder and no collector.

## The parts

| Part | What it does |
|---|---|
| Network | Receives UDP packets, decrypts them, puts messages in order, and sends again what was lost. |
| Joining and relaying | Gives a newcomer a seat, checks the password, the ban list and the game files, and passes messages between players. |
| Simulation | Keeps its own copy of every ship: power, weapons, shields, damage, repair, cloak, tractor beam and score. |
| Sending | Collects what each player needs to know and sends it in bundles. |
| Writers | Separate threads that write the logs and recordings, so the game doesn't wait for the disk. |

## One turn of the loop

One loop runs the game. It reads every waiting packet as soon as it can, and about 30 times a second it does one tick,
in this order:

![Packets are read as they arrive and replies queued. Each tick then runs seven phases: clock, each ship, world, shots, views, time limit, send.](images/server-tick.drawio.svg)

1. Advances the game clock and, about once a second, drops silent players and tells the master servers.
2. For each ship: power, movement, planets and nebulae, shields, weapon charge, phasers, cloak, repair, tractor beam.
3. The starbase, burning wrecks, players waiting for a seat, and ships pushing apart.
4. Moves every torpedo and pulse shot.
5. Works out what each player is told about each ship.
6. Checks the time limit.
7. Sends what is queued for each player, and sends again what wasn't acknowledged in time.

Weapon charge and repair step three times a second, and power is generated once a second. The order is in
[`main`](../../src/server/main.c).

## Who decides what

Each player's game flies its own ship and tells the server where it is. The server follows that, and decides what
happens to the ship: whether a shot hits and what it damages, where torpedoes fly, how power and repairs go, and who
gets the points. See [Who decides what](who-decides-what.md), and
[Where each decision is made](../papers/authority.md) for the detail.

> [!IMPORTANT]
> The server can only referee when it has ship data. If it finds none in `data/`, it doesn't start.

## Ports

| Port | Used for |
|---|---|
| UDP 22101 | The game, server browser questions, and messages to the master servers. You can change it with `-p`. |
| UDP 6500 | An extra port for local search questions. `--no-lan` closes it; the game port still answers. |
| TCP, your choice | [Remote administration](../guides/remote-administration.md). Off unless you ask for it. |

By default the server registers with public master servers, so it appears in the public server list. To stay off the
list, start it with `--no-master` or set `public = false` in `server.toml`.

## What it reads and writes

The server reads its settings, ship data, file fingerprints and ban list from the folder you start it in. It writes a
log file there. It writes recordings only if you ask for them, and sends telemetry only if you tell it where to.

The server doesn't save anything about a game: scores are gone when it stops.

## Platforms

openbc-server is written in C and builds for Windows, Linux and macOS. The macOS build is made online, but nobody has
run it by hand.

## How we know it behaves like the original

We fly the same scripted games against the original server and against openbc-server, and compare the recordings.
[Validation](../validation/README.md) explains the method and lists what has been checked and what hasn't.

*Applies to the main branch. There are no releases yet.*
