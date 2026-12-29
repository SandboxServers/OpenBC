# How openbc-server is put together

openbc-server is a single program that does the job of the host in a Bridge Commander multiplayer game, without the
game. Unchanged Bridge Commander 1.1 games join it over the network, and it needs no game installed.

![openbc-server between the players and the master servers, with the files it reads and writes](images/server-architecture.drawio.svg)

## The parts

| Part | What it does |
|---|---|
| Network | Receives UDP packets, decrypts them, puts messages in order, and sends again what was lost. |
| Joining and relaying | Gives a newcomer a seat, checks the password, the ban list and the game files, and passes messages between players. |
| Simulation | Keeps its own copy of every ship: power, weapons, shields, damage, repair, cloak, tractor beam and score. |
| Sending | Collects what each player needs to know and sends it in bundles. |

The server runs these in one loop, about 30 times a second. It hands the writing of logs and recordings to separate
threads, so that a slow disk doesn't hold up the game.

## Who decides what

Each player's game flies its own ship and tells the server where it is. The server follows that, and decides what
happens to the ship:

- Whether a shot hits, which shield takes it, and what it damages.
- Where torpedoes fly.
- How power, repairs and cloaking proceed.
- Who gets the points.

In the starbase mission, the server also flies the starbase. No player owns it.

> [!IMPORTANT]
> The server can only referee when it has ship data. If it finds none in `data/`, it passes messages on and leaves
> damage to the players' games. The startup banner says which of the two you have.

## Ports

| Port | Used for |
|---|---|
| UDP 22101 | The game, server browser questions, and messages to the master servers. You can change it with `-p`. |
| UDP 6500 | Server browser questions on your local network. `--no-lan` leaves this port closed. |

By default the server registers with public master servers, so it appears in the public server list. To stay off the
list, start it with `--no-master`.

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

<!-- to revisit when in main: server.toml setting: unlisted but found at home -->
