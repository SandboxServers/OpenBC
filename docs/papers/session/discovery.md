# Discovery and visibility

Local search, the internet server list and connecting by address are three separate paths, and switching one off
leaves the others.

*For a player: a friend on your network finds the server by searching. Somebody who knows its address can still reach
it when it's on no list.*

## Claim and scope

What makes the server findable, in OpenBC at `b1a00877`. Protocol detail is in the
[server browser protocol](../../protocol/gamespy-protocol.md). Who is let in is [admission](admission.md). Whether a
router passes the packets isn't covered here: see
[router ports and firewall](../../host/router-ports-firewall.md).
Numbers and order checked against ed287389; what has changed since was read at `7fba138b`.

## Vocabulary and state

| Path | Socket | Default | Off with |
|---|---|---|---|
| Local search by the original game | Game port, if from 22101 to 22201 | On | No option |
| Extra search port | UDP 6500 | On | `--no-lan` (or in `server.toml`) |
| Server browser questions to the game port | Game port | On | No option |
| Announcement to master servers | Sent from the game port | On | `--no-master` |
| Connecting by address (the stock game: port 22101 only) | Game port | On | No option |

A master server is a public list. A heartbeat is the short message that asks to be on it.

## Control

| Decision | Component |
|---|---|
| Which sockets open | [`main.c`](../../../src/server/main.c): `no_lan`, `no_master` |
| What an answer says | [`bc_handle_gamespy`](../../../src/server/server_dispatch.c) and [`bc_gamespy_answer`](../../../src/server/network/gamespy.c) |
| Which masters, how often | [`bc_master_init_defaults`, `bc_master_probe`, `bc_master_tick`](../../../src/server/network/master.c) |

## Order and mechanism

At start the server binds the game port and stops if it can't. It then opens the query port; if that fails it warns and
goes on. Next it chooses masters, first match wins:

1. `--master` on the command line, which replaces those in `server.toml`; or those in `server.toml`.
2. `masterserver.txt` in the working directory.
3. The built-in list.

Each master gets a heartbeat naming the game port. The master answers with a challenge, the server answers that, and
may then be asked for its status. The start-up waits up to 3 seconds for this. A closing server says it has changed
state.

An answer to a query holds only what was asked: the game's name, host name, mission, map, players, limits and whether a
password is set, and for list sites the mode and the map's name in words. A `*` before the name also marks a password.
A player waiting for the next round is neither counted nor named, and neither is a computer captain. The entry
"Dedicated Server" is listed until the first player has got in. Between rounds the state reads `debriefing`, else
`openplaying`.

## Quantitative contract

| Quantity | Value |
|---|---|
| Heartbeat | Every 5 minutes |
| Retry while unanswered | Every 30 seconds, 10 times, until the first query arrives |
| Answer datagram | Split before 1,350 bytes |
| Reports answered | At most 15 a second to one address and 120 in all; the server's own machine isn't limited |
| Offered seats | `--max` minus the server's own seat |

`--no-lan` with `-p` set to the local search port is refused at start, because the game port would answer searches
anyway.

## Why

| Behaviour | Kind of reason |
|---|---|
| Answers and field names follow the original | Compatibility |
| Announcing to several masters | Code comment: a master passes on only servers that contacted it |
| Game port answers queries even with `--no-lan` | A consequence of the game port serving both. No decision recorded. |

## Evidence

| Claim | Evidence |
|---|---|
| Local search and address both find both servers | [HOST-03](../../validation/pages/checks/HOST-03.md), In progress. The internet list isn't tried with the original. |
| Heartbeat every 5 minutes, ours also retries and says goodbye | [HOST-04](../../validation/pages/checks/HOST-04.md), In progress |
| Queries answered alike in the lobby, at the results and after a reset | [HOST-05](../../validation/pages/checks/HOST-05.md), In progress. While a player chooses a ship only one question was asked. |
| Players, names and order | [HOST-06](../../validation/pages/checks/HOST-06.md), Matched |
| Map, mission, time limit, password state | [HOST-07](../../validation/pages/checks/HOST-07.md), In progress. Joining a passworded server from the list is untried. |
| Unusual queries | [HOST-13](../../validation/pages/checks/HOST-13.md), In progress. Very long answers are covered only by our test. |
| Ours | [`tests/test_gamespy.c`](../../../tests/test_gamespy.c), [`tests/test_server_door.c`](../../../tests/test_server_door.c). Read, not run for this paper. |

A master's reply means it answered us. It doesn't show that a player's browser lists the server.

## Interactions

- A port already in use: ours stops with an error, the original runs on serving nobody
  ([HOST-02](../../validation/pages/checks/HOST-02.md)).
- Two servers on one machine: the second can't have the query port. Use `--no-lan`, or `--lan-port` for tests.
- The list after a round: see [END-17](../../validation/pages/checks/END-17.md) and
  [HOST-09](../../validation/pages/checks/HOST-09.md) (Different: at the results a full server of ours says `Too many players`
  where the original says nothing).

## Reproduction and limits

Start with `--no-master`, search from a game on the same network, then start again with `--no-lan` and connect by
address. Don't test against a real master server. Not examined: what each public master does with our heartbeat today,
and IPv6, which the address handling in these files doesn't use.

## Maintenance

Affected pages: [public or private](../../host/public-or-private.md),
[server.toml](../../reference/server-toml.md),
[command-line options](../../reference/command-line-options.md). Reopen on a change to `gamespy.c`, `master.c` or the
socket set-up in `main.c`.
