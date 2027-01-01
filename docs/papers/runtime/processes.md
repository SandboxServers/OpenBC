# Boundaries of the running system

openbc-server is one process; every player, including a bot, is a separate program that reaches it over the network.

For a host: one program runs the game. Anything that only watches or records can fail without being part of the
rules, though it still costs some of the same PC.

Read at commit `b1a00877`. Read, not run. Numbers and order checked against ed287389; what has changed since was read at
`7fba138b`.

## What there is

| Part | Where it runs | Talks to the server by |
|---|---|---|
| openbc-server | The host PC | |
| Stock game | A player's PC | The game protocol over UDP |
| Bot (`openbc-bot`, [main.c](../../../src/bot/main.c)) | Its own process | The same protocol, as a player |
| Server ships (the starbase; stations and mod mission ships where asked for) | Inside the server ([server_ships.c](../../../src/server/server_ships.c)) | Not a client |
| The server's own seat | Inside the server, seat 0 | Takes one of the seats (9 by default) |
| Modules | Inside the server's process ([module_loader.c](../../../src/server/module_loader.c)) | Function calls |
| Master servers | Elsewhere | UDP announcements and status questions |
| Telemetry receiver, if turned on | A file, or a database elsewhere | Writes from a sender thread |

A module is native code loaded into the server. It is inside the boundary: a fault in it is a fault of the server.

## Threads

The game logic runs on one thread. Others only move data in or out: writer threads for console, log, track and
recording while the game loop runs ([writer.c](../../../src/shared/log/writer.c)), a console reader
([server_console.c](../../../src/server/server_console.c)) whose lines are carried out on the game thread, and the
telemetry sender ([telemetry.c](../../../src/shared/telemetry/telemetry.c)).

## What it listens on

The game port (22101 unless changed) for players, direct browser questions and master replies; port 6500 for extra
search questions unless `--no-lan`, which hides nothing. If the game port cannot be had, the server stops. If 6500
cannot, it warns and goes on. The network code is IPv4 only ([net.c](../../../src/server/network/net.c)). With `--rcon`,
a TCP port for remote administration is open too, on 127.0.0.1 unless told otherwise.

## Files it produces

The log, and on request a track, a recording of players' messages, and telemetry. See
[files and folders](../../reference/files-and-folders.md) and [writers](writers.md).

## What follows for trust

| Boundary | What is trusted |
|---|---|
| Player to server | Little: messages are checked, the owner's position is followed ([authority](../authority.md)) |
| Module to server | Everything |
| Remote administration to server | Whoever has the secret can give every command |
| Operator's files | Settings, manifest and ship data are taken as given after parsing |

## Checks

[HOST-02](../../validation/pages/checks/HOST-02.md) (ports) and
[HOST-04](../../validation/pages/checks/HOST-04.md) (master servers) are in progress.

## Keeping this right

Reopened by a new thread, port, file or outside service.
