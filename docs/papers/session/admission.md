# Who can enter

The server decides who gets a seat before it looks at any game file.

*For a player: you're turned away if your address is banned, the password is wrong or every seat is taken. If the
round has just ended, you wait for the next one.*

## Claim and scope

This paper covers the connect request of a stock game, up to the start of the file checks. It was read in OpenBC at
`b1a00877`. File checks are in [files](files.md), ship selection in [spawn](spawn.md), leaving in
[disconnect](disconnect.md).
Numbers and order checked against ed287389; what has changed since was read at `7fba138b`.

## Vocabulary and state

| Term | Meaning | Changes |
|---|---|---|
| Seat | A place for a player. Seat 0 is the server's own. `--max` sets the seats, 9 by default, so 8 players; 17 at most, so 16. | Taken at connect, freed at removal |
| Player number | What the games call each other by, 2 to 110 | A new one per connect. A freed one isn't given again for 15 seconds if another is free. |
| Connect key | A random number the game sends with each connect attempt | A game joining through its menus sends a new one each time |
| Guest | Somebody refused, who has no seat but is still being told why | Up to 16 at once |
| Waiting | Has a seat, the next round hasn't begun | Ends at the next round or after 46 seconds |

A seat that somebody flew from rests for 20 seconds. A newcomer gets the lowest rested seat, else the one empty
longest, so nobody waits for a seat.

## Control

| Step | Requests | Checks and changes | Is told |
|---|---|---|---|
| Ban and password | The game | [`may_join`](../../../src/server/server_dispatch.c) with [`bc_ban_listed` and `bc_password_matches`](../../../src/server/network/access.c) | The game |
| Seat | The game | [`bc_handle_connect`](../../../src/server/server_handshake.c), [`bc_peers_add_player`](../../../src/server/network/peer.c) | The game, loaded modules |
| Refusal | The server | [`bc_refuse_at_door`](../../../src/server/server_door.c) | The refused game only |

The others hear of a newcomer once the server knows a name, not at connect.

## Order and mechanism

1. A packet from an unknown address counts only if it asks to connect.
2. The ban list is read again. Both the address the packets come from and the address the game states are compared. A
   part of 255 in the list stands for any number.
3. The password is compared as wide characters. Only A to Z ignore case.
4. If this address and port had a seat and the connect key is new, the old player is removed first, even if the new
   attempt is then refused. With the same key the server only acknowledges the repeat.
5. An address that had a player removed less than 2 seconds ago gets no answer. The game asks again. This includes
   the player replaced in step 4, so that game gets in on a retry. Nor does an address, other than the server's own
   machine, that already has 4 joins unfinished.
6. If the seats are full, the game is refused with reason 3. Where a seat of the same computer has been silent for 15
   seconds, the server first asks the newcomer's name, and the same name takes that seat.
7. Otherwise the server answers with the player number and, in the same packet, asks for the first file check, or first
   about the [file it offers](files.md), if it offers one. Between two rounds it sends only the answer, and the player
   waits.

| Reason | Number | How it's told |
|---|---|---|
| Timed out (waited 46 seconds for a round, or the join took too long) | 1 | With a player number |
| Wrong password | 2 | No welcome, only the refusal |
| Server full | 3 | Welcome, then refusal |
| Removed by the person running the server | 4 | See [disconnect](disconnect.md) |
| Banned | 5 | No welcome, only the refusal |

A name already in use, whatever its capitals, gets a number added. A name has room for 32 letters and one more digit. A
letter outside one byte is kept as `?` in the server's copy. A player who comes back while their old seat has been
silent for 15 seconds replaces it first, and so keeps the name.

## Quantitative contract

- With the default 9 seats, the eighth player fits and the ninth is refused: the count of seats in use, without the
  server's own, is compared with 8. With `--max 17` it is compared with 16.
- A player who failed the file checks, was kicked or is waiting for a round still holds a seat.
- One who was told to go and doesn't is removed after 45 seconds.
- A join is ended if the first file check has no answer in 30 seconds (60 with a mod), or if the checks take more than
  3 minutes.
- Derived example: two players behind one router, one leaves, the other connects 1 second later from the same public
  address. The server ignores that attempt. A retry 2 seconds after the removal is taken. Not run.

## Why

| Behaviour | Kind of reason |
|---|---|
| Ban and password refusals carry no welcome | Compatibility: the code says the original does so |
| Checking the packets' address too | Decision (DIFF-05): a game can state any address |
| Waiting between rounds instead of refusing | Decision (DIFF-04) |
| 20 second seat rest | Decision, to avoid a ship nobody sees ([SPAWN-08](../../validation/pages/checks/SPAWN-08.md)) |
| 2 second pause per address | Ours, against rapid connect and leave. It also touches players who share an address. |
| Why player numbers stop at 110 | Unknown (DIFF-06) |

## Evidence

"Matched" below was measured against the original. Matched pages that say "to renew" aren't confirmed on the current
code.

| Claim | Evidence |
|---|---|
| Passwords are refused and accepted alike | [HOST-11](../../validation/pages/checks/HOST-11.md), Matched, to renew. The server list's password box is untried. |
| Ban list behaves as the original's, plus the second address | [JOIN-13](../../validation/pages/checks/JOIN-13.md), a deliberate difference. Not tried from outside a router. |
| Full server with two seats refuses with the same text | [JOIN-01](../../validation/pages/checks/JOIN-01.md), In progress. Larger servers not compared. |
| Race for the last seat, a join given up halfway | [JOIN-02](../../validation/pages/checks/JOIN-02.md), Matched |
| Same address and port again | [JOIN-03](../../validation/pages/checks/JOIN-03.md), In progress. Separate addresses and two behind one address are untried. |
| Same names | [JOIN-04](../../validation/pages/checks/JOIN-04.md), Matched, to renew |
| Refusal reasons | [JOIN-15](../../validation/pages/checks/JOIN-15.md), In progress |
| Ours | [`tests/test_server_door.c`](../../../tests/test_server_door.c), [`tests/test_access.c`](../../../tests/test_access.c). Read, not run for this paper. |

## Interactions

- Joining after a round has ended: the original lets nobody new in, ours takes them into the next round
  ([END-17](../../validation/pages/checks/END-17.md)). A server with nobody left after a round opens a new one.
- A waiting player isn't counted or named in the server browser. One who failed the file checks still is, until removed.
- A ban list that can't be read keeps the last list read, where the original bans nobody (DIFF-08, not measured).
- A banned address can still ask the server browser questions: those aren't checked against the list
  ([discovery](discovery.md)).

## Reproduction and limits

To check the order without the lab, start a server with `--no-master --password <word> --max 2` and a ban list, then
connect from a stock game and read the server's log. Untried: two real machines behind one address, a list changed
while a player is connecting, more than 16 refused games at once.

## Maintenance

Affected pages: [Why was I refused?](../../play/why-was-i-refused.md),
[What happens when a player joins](../../how-it-works/a-player-joins.md). Reopen on a change to
`server_door.c`, `peer.c`, `access.c`, `player_ids.h` or `bc_handle_connect`, or when a check above changes status.
