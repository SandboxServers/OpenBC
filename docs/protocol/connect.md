# Connect and establish identity

A player sends one connect message, gets back a player number, and then tells the server their name; the server
introduces everyone to everyone else.

Code: [`bc_handle_connect`, `bc_learn_identity`](../../src/server/server_handshake.c),
[`may_join`, `handle_packet`](../../src/server/server_dispatch.c),
[`bc_refuse_at_door`](../../src/server/server_door.c). The framing is in [reliable traffic](reliability.md).

## The connect message

Transport type `0x03`, sent with direction byte `0xFF`:

```text
[03][length:u8][flags:u8][number:u16][ip:4][key:u32][password: UTF-16LE]
```

- `number` is the sender's reliable number for transport messages, 0 for this first one.
- `ip` is the address the client says it has. Behind a router it isn't the one the packets come from.
- `key` is a random number for this attempt.
- `password` is empty when there is none.

A made-up example with an empty password, before encryption:

```text
FF 01  03 0F C0 00 00  7F 00 00 01  78 56 34 12  00 00
```

A recorded stock connect with no password had this length, 15. The project's test client sends a shorter form with no key and no password
([`bc_client_build_connect`](../../src/shared/protocol/client_transport.c)). The server reads that as key 0.

## Who is turned away, and in what order

1. **Banned address.** The server looks up both the source address and the `ip` in the message.
2. **Wrong password.** Only A to Z are compared without regard to case
   ([`bc_password_matches`](../../src/server/network/access.c)).
3. **Reconnecting too fast.** An address that left less than 2 seconds ago is ignored with no answer. The client asks
   again. This is our rule.
4. **Too many joins at once.** One address may have 4 unfinished joins (checking files or waiting for a round); a
   further one is ignored with no answer. The server's own computer is exempt. This is our rule.
5. **Server full.** No seat is left.

A banned or wrong-password client gets an acknowledgement and a boot (`0x04`) with player number `0xFF`. A client
refused for a full server first gets a connect answer with a temporary number (111 and up), then the boot. Boot
reasons are in [departure](departure.md#boot-reasons).

## The answer

The server answers with transport type `0x03` too, one byte of body:

```text
[03][06][C0][number:u16][player number:u8]
```

It acknowledges the client's connect with the system form of ACK (see [reliability](reliability.md#acknowledgements))
and puts the first [file check request](handshake.md) in the same packet. Between two rounds only the answer goes
out; the player waits, gets the one-byte `0x02` about every 5 seconds, and is booted as timed out after 46 seconds
([`bc_waiting_tick`](../../src/server/server_door.c)).

## Which number is which

| Number | Range | Where it appears |
|---|---|---|
| Seat | 1 to the number of player seats (16 at most); settings send `seat - 1` | Settings, object IDs, the second byte of a ship's create |
| Player number | 1 is the server, 2 to 94 players, 95 to 110 players [asked their name at a full server](#connecting-again), 111 and up refused guests | Byte 0 of the client's packets, chat, scores, identity, the third byte of a ship's create |
| Object ID | `0x3FFFFFFF + (seat - 1) * 0x40000` and up | Ships, their systems, torpedoes |

A player number goes to the next free one after the last given out, and a number that was just left isn't given out
again for 15 seconds ([`bc_player_id_take`](../../include/openbc/player_ids.h)). A seat whose player flew a ship rests
for 20 seconds while another is free, because the next ship would get the same object ID
([`bc_peers_add_player`](../../src/server/network/peer.c)).

The server only logs a packet whose direction byte doesn't match the player's number. It identifies a player by
source address and port.

## A port that changes

A router can give a player a new port in mid-match. The original knows the sender by byte 0 and carries on
([NET-09](../validation/pages/checks/NET-09.md)). Our server moves a seat only when all of this holds
([`server_rebind.c`](../../src/server/server_rebind.c)):

- The packet has the seat's player number and comes from the seat's address, on another port. It isn't a connect.
- The old port has said nothing for 2 seconds.
- The new port sends back the numbers of four probes. Each probe is a reliable message whose number, picked at
  random, is 0x4000 or more past the next one the game expects. The game acknowledges it and throws it away, so
  only somebody who receives at that address can answer, and the game does nothing else with it. The seat's own
  counter isn't used. The original's comparison doesn't wrap, so no probe is numbered past 65535.

Until then nothing but the probes goes to the new port and nothing from it is taken. The old port speaking ends the
asking; for 5 seconds after a move it also takes the seat back. An asking ends after 3 seconds, 8 wrong numbers
where probes are, or 128 acknowledgements of anything else,
and the next one for that seat waits 3 seconds, then 6, and so on up to a minute. Test:
[`test_rebind.c`](../../tests/test_rebind.c).

## Identity

The client sends its name in transport type `0x00`:

```text
[00][length][C0][number:u16][player number:u8][ip:4][name: UTF-16LE, ends 00 00]
```

The server keeps what it got and tells others with the same layout, under its own number, with the subject's player
number in the body. It replaces `ip` with an address made from the seat: first byte 240, then two zero bytes, then the
seat. That range belongs to no computer, and the games talk through the server. It passes on neither the address a
client says it has nor the one it comes from (DIFF-18). When the first identity arrives:

1. The newcomer hears of every player already there, highest number first.
2. If the name was taken, everyone including the newcomer hears it as typed, then with a number added.
3. Everyone including the newcomer hears it as it is now.

Names are compared ignoring case. A later player gets `1`, `2` and so on added, and is told the new name again in the
[settings](handshake.md#settings). A character outside one byte becomes `?` in the server's own copy. If a player
never sends a name, the server makes one up when the player says "ready".

Tests: `players_are_introduced_before_they_are_named`, `a_taken_name_is_told_as_it_came_and_then_numbered` in
[`test_join_flow.c`](../../tests/test_join_flow.c); `two_players_do_not_share_a_name` in
[`test_world_convergence.c`](../../tests/test_world_convergence.c).

## Idle lines

A line on which the server has sent nothing for 5 seconds gets the single byte `0x02`, which has no length and no
body. It applies from the first file check on, to players waiting for a place too. Never send `00 02`: an original game reads it as a broken length and crashes
(comment in [`bc_outbox_add_keepalive`](../../src/server/network/transport.c)). Identity isn't echoed again.

A player who is silent for 45 seconds is dropped (60 before the first file answer where a mod is played). Any packet
from them counts. A join has [time limits of its own](departure.md#four-ways-out).

## Connecting again

A connect from a known address with a **different key** means the game was restarted: the old player leaves and the
new one goes through admission (subject to the 2-second rule, so the second or third try gets in). The same key is a
repeat and is only acknowledged. Tests: `player_who_comes_again_replaces_the_old_one` in
[`test_server_door.c`](../../tests/test_server_door.c).

A game that is started again comes from a **new port**. Its old seat is its own if it was sent from the same address,
said the same address of its own, has been silent for 15 seconds and has the **same name**, written the same way (as a kept score is). Then the old
player leaves as anybody does, before the newcomer is there, and the score goes with the name; the ship doesn't. A
player who is talking, or has another name, is never touched. A full server that has such a silent seat from that
address answers the connect without giving a seat, under a number from 95 up, and waits 2 seconds for the name. If it is
the silent player's, that player leaves and the caller is seated under the number it has; if it is another, or none
comes, the caller is booted as "server full". Code: [`bc_door_ask_name`, `bc_door_caller`](../../src/server/server_door.c).
Tests: in [`test_server_door.c`](../../tests/test_server_door.c) and
`a_silent_player_coming_back_leaves_before_they_arrive`.

## Checks

[JOIN-01](../validation/pages/checks/JOIN-01.md), [JOIN-03](../validation/pages/checks/JOIN-03.md),
[JOIN-04](../validation/pages/checks/JOIN-04.md), [JOIN-13](../validation/pages/checks/JOIN-13.md),
[JOIN-15](../validation/pages/checks/JOIN-15.md), [JOIN-17](../validation/pages/checks/JOIN-17.md).

## Applies to

openbc-server at `b1a00877`.
