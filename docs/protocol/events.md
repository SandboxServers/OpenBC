# Events and script messages

Many messages are one game event in a common envelope; the server passes some on, keeps others, and drops any whose
shape a stock game wouldn't send.

Code: [`bc_event_message_is_stock`](../../src/shared/protocol/game_events.c),
[`do_game_message`](../../src/server/server_dispatch.c).

## The event envelope

```text
[opcode][class:i32][event:i32][source:i32][destination:i32][what the class adds]
```

The class number says what follows the destination:

| Class | Adds | Used by |
|---|---|---|
| `0x0101` | nothing | `0x06` repair-list, `0x08`, `0x0E`, `0x0F` |
| `0x0104` | 1 byte, on or off | `0x0A` |
| `0x0105` | 1 byte | `0x12`, `0x1B` |
| `0x010C` | one object ID | `0x06` repair results, `0x09`, `0x11` |
| `0x8128` | target ID, aim point | `0x07` |
| `0x8129` | killer's number, lifetime | `0x06` exploding |
| `0x812A` | a name and four floats | `0x10` |

A client's message must have the class, size and, for `0x11` and `0x12`, the event number that its opcode has in a
stock game; the switch byte is 0 or 1, the phaser level 0 to 2 and the four numbers of a `0x10` finite and below a
billion. The server drops anything else, so that a bad class
number can't reach and crash another player's game. It never accepts `0x0B`, `0x0C` or `0x29` from a client.

A command must also name an object of the sender's own, except `0x08` and `0x0A`, which stock clients use on other
ships' systems; an `0x0A` must still name a system of some ship.

The source and destination are object IDs; `0` means none and `-1` is a marker value.

A sender's message carries one event number and a stock receiver turns some into another:

| Opcode | On the wire | What a receiver raises |
|---|---|---|
| `0x07`, `0x08` | `0x8000D8`, `0x8000DA` | `0x8000D7`, `0x8000D9` |
| `0x09` | `0x8000DC` | `0x8000DB` |
| `0x0A` | `0x8000DD` | `0x80006C` |
| `0x0E`, `0x0F`, `0x10` | `0x8000E2`, `0x8000E4`, `0x8000EC` | `0x8000E3`, `0x8000E5`, `0x8000ED` |
| `0x11`, `0x12` | `0x800076`, `0x8000E0` | the same |
| `0x1B` | `0x8000FE` | `0x8000FD` |

Our code writes `0x8000D8`, `0x8000DA` and `0x8000DD` itself and requires `0x800076` and `0x8000E0` in `0x11` and
`0x12`. The other numbers, and what a receiver raises, come from older analysis, not from a test of ours.

## Who gets what

| Opcode | Name | From a client | Passed on |
|---|---|---|---|
| `0x06` | Script event | Read, then kept (see [death](contacts.md#death)) | No |
| `0x07`, `0x08` | Open fire, let go | Held on the server | Others, reliably |
| `0x09` | Stop firing at one target | Nothing | Others, reliably |
| `0x0A` | System switched | Applied | Others |
| `0x0B`, `0x0C` | Repair list, other event | Dropped | No |
| `0x0D` | Target changed | Kept | No |
| `0x0E`, `0x0F` | Cloak | Applied | Others |
| `0x10` | Warp | Applied: the server's ship goes there; the drive isn't checked | Others |
| `0x11` | Repair priority | Applied to the repair list | Others |
| `0x12`, `0x1B` | Phaser level, torpedo type | Applied | Others |

"Others" means everyone in game but the sender. Weapons are described in [weapons](weapons.md).

The server also sends `0x0A` of its own, for instance to everyone when a ship cloaks or decloaks, and its shields with it. With
`--mend-first-switch` (off by default) it tells the owner of a new ship the state of its systems, one `0x0A` each, and
for 10 seconds sends the owner's own switches back ([`mend_first_switch`](../../src/server/server_dispatch.c)).

## Repair events

The server raises them from its own simulation, reliably to everyone:

| Event | Class | Source | Destination | Extra |
|---|---|---|---|---|
| Added to repair list `0x8000DF` | `0x0101` | the system | the repair system | |
| Repair completed `0x800074` | `0x010C` | the repair system | the ship | the system |
| Cannot be repaired `0x800075` | `0x010C` | the repair system | the ship | the system |

A client's `0x11` click on a queued system reorders the server's list.

## Script messages

Opcodes from `0x2C` up are script messages (`0x2B` is the highest engine type number, a comment in
[`opcodes.h`](../../include/openbc/opcodes.h)). The server knows these:

| Opcode | Message |
|---|---|
| `0x2C`, `0x2D` | Chat and team chat |
| `0x35` to `0x38` | Match settings, score change, score, end of game |
| `0x39` | Restart |
| `0x3F`, `0x40`, `0x41` | Team scores and team choice |

A script message has no header of its own: the payload is what the script wrote, its number first. Their layouts are in
[rounds](rounds.md). From a client the server handles only `0x2C`, `0x2D`, `0x39` and `0x41`.
Any other script message, such as one a mod adds, is logged as unhandled and **not passed on**, unless a mod's mission script that picks takes it.

## Checks

[RX-SUBSYSTEM_STATE_CHANGED](../validation/pages/checks/RX-SUBSYSTEM_STATE_CHANGED.md),
[RX-REPAIR_LIST_PRIORITY](../validation/pages/checks/RX-REPAIR_LIST_PRIORITY.md),
[RX-HOST_EVENT](../validation/pages/checks/RX-HOST_EVENT.md),
[RX-CHANGED_TARGET](../validation/pages/checks/RX-CHANGED_TARGET.md),
[NET-12](../validation/pages/checks/NET-12.md). Tests: [`test_relay_shapes.c`](../../tests/test_relay_shapes.c).

## Applies to

openbc-server at `b1a00877`.
