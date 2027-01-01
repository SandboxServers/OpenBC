# State updates by observer

Each player's client says where its own ship is; the server flies its own copy and tells every other player about it,
with what each one needs.

Code: [`bc_parse_state_update`](../../src/shared/protocol/game_events.c),
[`handle_state_update_input`](../../src/server/server_dispatch.c),
[`bc_viewer_build_update`](../../src/shared/game/viewer_update.c),
[`bc_updates_tick`](../../src/server/server_updates.c).

## Layout

```text
[1C][object ID:i32][game time:f32][flags:u8][fields]
```

The fields follow in this order. Note that `0x40` comes before `0x20`.

| Flag | Field |
|---|---|
| `0x01` | Position: 3 f32, then a bit "data checksum follows" and, if set, `u16` |
| `0x02` | Offset from the last whole position: cv4 |
| `0x04` | Forward direction: cv3 |
| `0x08` | Up direction: cv3 |
| `0x10` | Speed: cf16 |
| `0x40` | Cloak: one bit (shares a bit byte with the checksum bit) |
| `0x20` | [System health](#system-health), runs to the end |
| `0x80` | [Power settings](#power), runs to the end |

The offset counts from the last **whole** position, not from the previous offset. Updates can arrive out of order, so
each part is taken only if its game time is newer than the last one taken.

## A worked example

Derived from the encoder, not captured: object `0x3FFFFFFF` at game time 10.0 facing +Y at speed 5.0, flags
`0x04 | 0x10`.

```text
1C  FF FF FF 3F  00 00 20 41  14  00 7F 00  1B 47
```

Speed `0x471B` decodes to 4.998: cf16 is lossy.

## What a client sends

The server uses a client's update as input only and never passes its bytes on. It drops an update that names another
object than the sender's current ship (or, while that burns, its wreck), that holds a float that isn't finite, or whose
whole position is impossibly far out. A game whose positions keep being no numbers has lost its ship's place: the player
is told in chat, and if that goes on, the ship is destroyed. A client's whole position carries a checksum of its ship's
figures; if the server knows the class's figure and it differs, the player is thrown out.

Just out of a warp, a game reports the position (0, 0, 0) for some seconds. The server flies its copy in from the
arrival point of the [warp message](weapons.md#cloak-and-warp) until the game reports a believable whole position.

Stock clients report cloaking through the `0x40` bit. When it changes, the server announces the switch with
[`0x0A`](events.md#the-event-envelope) at once.

Seen from stock clients: the power flag is usually set with no pair after it, since only a changed setting is written;
a new ship sends all its settings within a second; and a ship that can cloak sends the cloak bit in every full update.

## What the server sends

A player who has no ship, or wreck, is told nothing. Each viewer has their own record of each ship.

| Viewer | Gets |
|---|---|
| The ship's owner | System health only (`0x20`), with no power values |
| Another player in the same star system and the same part of the map | Position, direction, speed, cloak, system health |
| A player in another star system or part of the map, or with either ship in warp | Nothing |

A warp takes a ship to another part of the map. When two ships are in the same part again, each is told everything about
the other afresh.

Once a second a viewer gets every part again, with a whole position; in between only the parts that changed, plus the
next few systems. There is no resending of a lost update. Updates are unreliable unless one is too long for
[one part](reliability.md#parts).

### Rates

The base interval is 0.1 s, or 0.125 s for a modem viewer in a game of more than four. By distance between the ships:

| Distance (game units) | Interval |
|---|---|
| under 170 | base |
| under 228 | 2 times base |
| under 343 | 5 times base |
| further | 1 s |

Test: [`test_viewer_rates.c`](../../tests/test_viewer_rates.c).

## System health

```text
[first entry:u8] then, per entry from there:
[condition:u8] [condition of each child:u8]
  powered or shield: [bit] and, if set, [power percent:u8]; shields add 6 facing bytes
  battery: [main:u8][reserve:u8]
```

The window stops once it holds 10 bytes or more, counting the first byte, or has gone once round. The next update
starts where it stopped. A condition is `current / maximum * 255`, rounded down. The "has power" bit is 0 for the
owner (no byte follows) and 1 for others. The bits of one window share bit bytes, up to five each.

The entry order comes from the ship's data. Power values here are slider positions; on or off is said with `0x0A`,
and a negative value appears only in the [create](objects.md#a-ship).

A captured update to a ship's owner from a stock server, flags `0x20`, starting at entry 8 (`0x60` is three power
bits, all 0):

```text
1C FF FF FF 3F 00 A0 1B 42 20 08 FF 60 FF FF FF FF FF FF FF FF FF FF FF FF
```

Test: `owner_health_windows_match_stock` in [`test_stock_vectors.c`](../../tests/test_stock_vectors.c), which holds
bytes a stock server sent.

## Power

A client's `0x80` block is pairs `[entry index:u8][setting:u8]`, with 255 meaning 125%. The server applies them to its
copy and others see them in the health block.

## Checks

[RX-SHIP_UPDATE](../validation/pages/checks/RX-SHIP_UPDATE.md), [JOIN-14](../validation/pages/checks/JOIN-14.md).
Tests: `delta_offsets_from_last_absolute`, `late_updates_do_not_undo_newer_ones`,
`positions_go_whole_once_a_second` in
[`test_world_convergence.c`](../../tests/test_world_convergence.c).

## Applies to

openbc-server at `b1a00877`.
