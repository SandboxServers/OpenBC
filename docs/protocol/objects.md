# Object creation and verification

A player's client creates its own ship; the server checks it, passes it on and can tell anyone who lacks it what it
looks like now.

Code: [`do_game_message`](../../src/server/server_dispatch.c) (the create cases),
[`bc_send_ship_as_it_is`](../../src/server/server_send.c),
[`bc_ship_build_spawn_health`, `bc_ship_build_create`](../../src/shared/game/ship_power.c),
[`bc_build_torpedo_object`](../../src/shared/protocol/game_builders.c).

## A ship

```text
[03][seat - 1][player number]
[class:i32 = 0x8008][object ID:i32][species:u8]
[position: 3 f32][rotation: 4 f32][heading: 3 bytes][speed:f32]
[length:u8][player name][length:u8][star system]
[systems]
```

`0x02` is the same without the player number byte. The server sends it for a ship of its own (the starbase) and for
torpedoes.

The systems block lists every system in the ship's serialization list: a condition byte for the system and each child
(`0xFF` is whole), then by kind a power percent, six shield facings, torpedo type, phaser setting, or a cloak bit. It
differs from the [state update](state.md#system-health) form. Both directions of it are in
[`ship_power.c`](../../src/shared/game/ship_power.c).

A system's object ID is the ship's ID plus the part number that a client gives it. The server takes those numbers from
its ship data.

## What the server checks

A client's create is dropped unless all of these hold:

- It is `0x03` with a readable ship header. A client's `0x02` is always dropped.
- Its class is a ship's, the two names fit in the message, and the position is finite and below a billion on each axis.
- The object ID is in the sender's own range and isn't the server's ship.
- The sender doesn't already have a ship with that number.
- The species is one the server knows and a player may fly.
- The systems block matches that ship.
- The second byte is the sender's `seat - 1`.

The third byte is set to the sender's player number, whatever was sent: a wrong value isn't valid to a stock client.

## Telling everyone

A player who is still loading gets no ship (DIFF-19): every ship there is reaches them after their
[`MissionInit`](../network-flows/join-flow.md). The server passes the create on to everyone in game, keeps it, and then sends to everyone in game,
owner included:

```text
[1D][object ID:i32]
```

`0x1D` names a ship that is in the game; it goes out once for each new ship. Never answer a request with `0x1D`: the
client would ask again without end. A client that lacks the ship asks with `[1E][object ID:i32]`, and the server
answers with the create as the ship is now: position, rotation, speed and system health. If the ship isn't there, the
server says nothing. A ship in warp isn't sent, here or to a joiner; whoever missed it gets the create, and its holes,
when it comes out. The original also sends the ship's [holes](contacts.md#holes-in-hulls) after such an answer; we
don't.

The original uses `0x02` for objects no player owns. Teams are told separately with [`0x41`](rounds.md#teams) before the create.

## The combat music after a new ship

After each ship it tells a client of (`0x03`, or `0x02` for a ship), the server sends that client the event "mission
started" for nobody in particular:

```text
[06][class:i32 = 0x0101][event:i32 = 0x00800015][source:i32 = 0][destination:i32 = 0]
```

A stock client's combat music adds handlers with every new ship until the game stands still; this event makes it begin
again. The original sends nothing of the kind (DIFF-17). `--no-fresh-music` turns it off. Code: `start_music_afresh` in
[`server_send.c`](../../src/server/server_send.c). Test: [`test_send.c`](../../tests/test_send.c).

## A torpedo in flight

A player who joins gets each torpedo and bolt that is on its way:

```text
[02][seat of the ID][class:i32 = 0x8009][ID:i32][type:u8][position: 3 f32]
[rotation: 4 f32][velocity direction: 3 bytes][speed:f32][length:u8][name]
[length:u8][star system][shooter's ship:i32][target:i32, -1 none]
[shooter's player number:u8][seconds to homing:u8 = 0]
[aim direction: 3 bytes][aim length as a part of the target's radius:u8]
```

The name is usually empty (length 0). Where the [torpedo fix](handshake.md#the-servers-own-file) is offered, or
`--named-shots-after` is given, a player without it may get a name here.

Their IDs come from the range of the 16th seat (`0x3FFFFFFF + 15 * 0x40000`), where nobody sits while players and computer captains together have fewer than 16 seats.
With 16 they start `0x30000` into that range, or into the 15th for the player in the 16th seat
(`bc_late_torpedo_ids` in [game_builders.h](../../include/openbc/game_builders.h)). Test: `torpedo_object_as_the_original` in
[`test_game_builders.c`](../../tests/test_game_builders.c).

## Removal and recreation

```text
[14][object ID:i32]
```

A lost ship is **not** removed with `0x14`; the [exploding event](contacts.md#death) shows the death and the next
ship replaces it. The server sends `0x14`:

- for a wreck or older ship of a seat that is given out again, or that sits where a new ship appears
- for its own starbase when a new round starts. No player's ship is removed then: a stock client clears its own, and
  a `0x14` after the restart message crashed it in 7 of 12 flights of eight restarts each (0 of 12 without)

`--keep-wrecks` turns off the removal of players' old ships. The starbase is removed at a new round with or without it,
as the original does; the original sends none of the others. A client's `0x14` is read and not passed on.

A new ship from the same seat is a new `0x03`, sent by the client.

## Entering a set

```text
[1F][object ID:i32][name length:i32][set name, its ending zero counted]
```

The server sends `0x1F` when a ship comes out of warp, to say where it came out: a place of a map with several, or,
with every map at once, another map. It goes reliably to every player in the game, the one who warped included, for
players' ships and computer captains alike. Nothing is sent for a place the server has no name for.

A client's `0x1F` is dropped with a warning in the log. The original's host sends the same to everybody, its
[format](../wire-formats/enter-set-wire-format.md) included: one pair of recordings shows both sending it alike. The
check still needs its full pairs, see [RX-VERIFY_EXITED_WARP](../validation/pages/checks/RX-VERIFY_EXITED_WARP.md).

## Checks

[RX-CREATE_PLAYER_OBJECT](../validation/pages/checks/RX-CREATE_PLAYER_OBJECT.md),
[RX-SEND_OBJECT](../validation/pages/checks/RX-SEND_OBJECT.md),
[RX-VERIFY_ENTER_SET](../validation/pages/checks/RX-VERIFY_ENTER_SET.md). Tests:
[`test_relay_shapes.c`](../../tests/test_relay_shapes.c), [`test_late_join.c`](../../tests/test_late_join.c).

## Applies to

openbc-server at `b1a00877`.
