# Departure and timeout messages

A player leaves by saying goodbye, being booted or going silent; the others are told which, and the ship is gone with
them.

Code: [`bc_handle_peer_disconnect`, `tell_of_leaver`](../../src/server/server_handshake.c),
[`server_door.c`](../../src/server/server_door.c).

## Four ways out

| How | Leaver gets | Others get | When the seat is free |
|---|---|---|---|
| Quits | ACKs, repeated for 15 s if needed | goodbye `0x05` | at once |
| Silent for 45 s (60 before the first file answer where a mod is played) | nothing | boot `0x04`, reason 1 | at once |
| Thrown out: by the host, for changed ship data, far too many shots, warping on while a new round waits, or when it can't be told of a new map | boot `0x04`, reason 4 | boot `0x04`, then goodbye when the player goes | on its goodbye or after 45 s |
| [Too slow to join](handshake.md#file-check-requests), or the [file box](handshake.md#the-servers-own-file) unanswered | boot `0x04`, reason 1 | goodbye `0x05` when the player goes | on its goodbye or after 45 s |
| Without a part of our file that the server needs | boot `0x04`, reason 0 | goodbye `0x05` when the player goes | on its goodbye or after 45 s |
| Refused at the file check | `0x22` or `0x23` | nothing about a ship | on its goodbye or after 45 s |

The server accepts a client's `0x05` or `0x06` as goodbye. The stock game sends `0x05`. A goodbye from an address the
server doesn't know is acknowledged, at most once in half a second for each address.

A player who is still loading hears of a leaver once it has acknowledged its match settings, and nothing about a player
it was never introduced to.

## Boot reasons

```text
[04][07][C0][number:u16][reason:u8][player number:u8]
```

| Reason | Meaning |
|---|---|
| 0 | Disconnected |
| 1 | Timed out |
| 2 | Wrong password |
| 3 | Server full |
| 4 | By the host |
| 5 | Banned |

A client ends its game only for a boot or goodbye with its own number or the server's (1); otherwise it takes that
player off its list.

## Goodbye

```text
[05][0A][C0][number:u16][player number:u8][ip:4]
```

For a player who left, `ip` is the made-up address that player was [told under](connect.md#identity).

## After the message

If the leaver had a ship or a wreck, the others also get:

```text
[18][length:i32][name]
```

which shows that the player has left. Then, if the ship was alive, it is destroyed as by [self-destruct](contacts.md#death):
exploding event, score and repair events. Their torpedoes fly on and still count under their number. Nobody sends
`0x17` for a leaver.

The leaver's score is kept by name, for a return (with a mod's mission script, the script keeps the scores).

Test: `who_leaves_loses_the_ship_and_the_number` in [`test_join_flow.c`](../../tests/test_join_flow.c).

## The server stops

It sends each player `0x05` with player number 1 and address zero, resends it, and waits until each one has said
goodbye back, has nothing left unacknowledged after at least a second, or 15 seconds have passed (4 when its console
window is closed; asking it to stop a second time ends the wait). A client that hears
nothing for 45 seconds gives up by itself (a comment in the code).

Tests: `goodbye_is_repeated_until_answered`, `silent_player_is_dropped_after_45_seconds`,
`stopping_server_waits_only_for_its_players` in [`test_server_door.c`](../../tests/test_server_door.c).

## Checks

[JOIN-11](../validation/pages/checks/JOIN-11.md), [JOIN-12](../validation/pages/checks/JOIN-12.md),
[JOIN-16](../validation/pages/checks/JOIN-16.md), [NET-10](../validation/pages/checks/NET-10.md),
[RX-DELETE_PLAYER_FROM_GAME](../validation/pages/checks/RX-DELETE_PLAYER_FROM_GAME.md).

## Applies to

openbc-server at `b1a00877`.
