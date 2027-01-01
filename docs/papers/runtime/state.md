# Where authoritative data lives

Almost everything about a game is held in the server's memory and is gone when it stops.

For a host: there is no saved game and no lasting score board.

Read at commit `b1a00877`. Read, not run. Numbers and order checked against ed287389; what has changed since was read at
`7fba138b`.

## By lifetime

| Lifetime | Data | Where |
|---|---|---|
| From start to stop | Ship and projectile registry, manifest, map (a new one each round with `--maps`), settings | [ship_data.c](../../../src/shared/game/ship_data.c), [server_state.c](../../../src/server/server_state.c) |
| One connection | Stage, name, last heard, queues, inbox, ship, chosen class | `bc_peer_t` in [peer.h](../../../include/openbc/peer.h) |
| One ship | Hull, systems, shields, power, weapons, position | `bc_ship_state_t` in [ship_state.c](../../../src/shared/game/ship_state.c) |
| Outliving its owner | Torpedoes, wrecks, holes, damage and score filed by number or name | `server_state.c`, [server_dispatch.c](../../../src/server/server_dispatch.c) |
| One round | Scores, kills, deaths, team totals, damage ledger, kept scores | `server_state.c`, cleared by `reset_round_for_restart` |
| While the server runs | Session statistics, master server state, seat rest times | `server_state.c`, `bc_peer_mgr_t` |
| On disk | Log, and on request track, recording, telemetry | [writers](writers.md) |

The ban list and the list of master servers are read from files. The server writes only the ban list, at the owner's
`ban` and `unban` commands.

## What a new round clears

Scores, kills, deaths, team totals, the damage ledger, kept scores of those who left, wrecks, torpedoes, holes and
every player's ship. Connections, names and player numbers stay. The list of ship numbers used in each seat stays
too, because a connected game meets them again.

## One authority per fact

The server's copy of a ship is the one that shots are judged against. A game holds its own copy, and they can differ
for a while: position follows the owner, and health is sent from the server ([authority](../authority.md)). A player
who joins gets the server's copy ([join](../join.md)).

## One file is read from a fixed place

What a mission is (teams, starbase) is read at start from `gamemodes/<mission>.json` in the data folder, with the
stock missions built in ([server_mode.c](../../../src/server/server_mode.c), `bc_mode_load`).

## Evidence

[test_late_join.c](../../../tests/test_late_join.c) covers what survives a leaver;
[test_restart_authorization.c](../../../tests/test_restart_authorization.c) who may start a round. Checks:
[JOIN-22](../../validation/pages/checks/JOIN-22.md) (a deliberate difference),
[SPAWN-07](../../validation/pages/checks/SPAWN-07.md) (in progress).

## Keeping this right

Reopened by any new table in `server_state` or by anything the server starts to save.
