# Weapon and target messages

The client says what it fires or holds; the server passes the shot on for others to draw and works out the damage
itself.

Code: [`do_game_message`](../../src/server/server_dispatch.c),
[parsers](../../src/shared/protocol/game_events.c), [builders](../../src/shared/protocol/game_builders.c).

## Aim points

A point on a ship is 4 bytes: a direction from the ship's centre (3 signed bytes, each divided by 127; +X right, +Y
forward, +Z up) and a distance as a part of the ship's radius (divided by 255).

## Holding phasers and tractor beams

```text
[07][class:i32 = 0x8128][event:i32][source:i32 = 0][weapon system ID:i32][target ID:i32][aim point]   25 bytes
[08][class:i32 = 0x0101][event:i32][source:i32 = 0][weapon system ID:i32]                             17 bytes
```

A client sends `0x07` when it opens fire and `0x08` when it lets go; in recordings, `0x07` comes as two equal
messages in one packet. A new aim at the same target is another `0x07`. The server relays both reliably to the others (with the warp beam guard, on by default, not a `0x07` whose shooter or target is in warp), then holds the weapon on its own copy: it
charges and drains, and hits what the beam meets first, which can be another ship or a planet or rock. A phaser beam
ends when the ship or the target cloaks or is gone (a burning wreck is still held), or the two are no longer in the same
part of the map; switching the phaser system off releases it.

`0x09` (stop firing at one target, class `0x010C`, 21 bytes) is relayed and nothing else. The server itself sends
`0x07` and `0x08` for the beams of the ships it flies itself (the starbase, for one), and `0x08` when a player's tractor
system stops working. When a ship starts to warp, it also sends `0x08` for the beams from it or at it to everyone in game, the owner included. For those ships it also sends the torpedo and pulse messages below.

## Torpedoes

```text
[19][tube ID:i32][player number:u8][flags:u8][velocity direction: cv3]
unless flags & 0x04: [target ID:i32][aim point]
```

10 bytes without a target, 18 with one. Stock clients set bit 0 of the flags. The server reads bit 1 as "the launch is
heard", which it is when the torpedo was fired as one of a group. An older page reads bit 0 as "tube reloading"; we
haven't confirmed that. The type isn't sent: it is what the
sender's tubes hold, which `0x1B` changes.

## Pulse weapons

```text
[1A][weapon ID:i32][player number:u8][direction: cv3][flags:u8]
if flags & 0x02: [target ID:i32]
```

10 bytes, or 14 with a target. Cannons fire in pairs or more in one packet, and bolts don't steer. Bit 0 of the last flags byte means "play the sound". With a target the server leads
it; the direction in the message counts only without one.

## What the server does with a shot

- It drops a shot whose weapon isn't a torpedo tube or pulse cannon of the sender's ship (or the ship before it).
- It writes the sender's player number into the message.
- It relays the message to the others before the damage rate check below. Only a flood far beyond what a ship can fire
  (more than 512 shots at once, refilled at 12 a second) isn't relayed, and a player who keeps it up is thrown out.
- It skips the damage, not the drawing, for shots faster than one torpedo per 0.3 s on average (faster for a ship whose tubes load faster), or one pulse per 0.25 s (less for a cannon that is ready again in under 0.2 s, as some mods' are)
  per cannon; up to eight may arrive together (for torpedoes, or as many as the ship's tubes hold).
- It flies its own torpedo or bolt and applies the damage when that hits. A pulse does half its script's damage.

A shot from a cloaked ship is a sign that the ship is decloaking, and the server shows it to everyone.

## Settings of the weapons

| Message | Layout | Server |
|---|---|---|
| `0x12` phaser level | `[12][class 0x105][event 0x8000E0][ship][weapon][level 0..2]`, 18 bytes | Applies it and relays |
| `0x1B` torpedo type | `[1B][class 0x105][event][system][system][slot]`, 18 bytes | Refuses a type the ship lacks; applies and relays |

## Cloak and warp

`0x0E` and `0x0F` (class `0x0101`, 17 bytes) start and stop cloaking. In our recordings stock clients report cloaking
only through the [state update](state.md); the server still handles the two messages and relays them. `0x10` (warp,
class `0x812A`; after the common fields a length byte, a set name, and four floats: the arrival point and the warp time;
34 bytes plus the name) is relayed without a look at the drive. A message with a float that is no number or impossibly
large is dropped. The server also moves its own copy of the ship: on the way it meets nothing, and it arrives a few
seconds after the warp time.

## Checks

[RX-START_FIRING](../validation/pages/checks/RX-START_FIRING.md),
[RX-STOP_FIRING](../validation/pages/checks/RX-STOP_FIRING.md),
[RX-CREATE_TORP](../validation/pages/checks/RX-CREATE_TORP.md),
[RX-CREATE_PULSE](../validation/pages/checks/RX-CREATE_PULSE.md),
[RX-SET_PHASER_LEVEL](../validation/pages/checks/RX-SET_PHASER_LEVEL.md),
[RX-TORPEDO_TYPE_CHANGED](../validation/pages/checks/RX-TORPEDO_TYPE_CHANGED.md). Tests:
[`test_game_events.c`](../../tests/test_game_events.c), [`test_relay_shapes.c`](../../tests/test_relay_shapes.c),
`held_phasers_hurt_until_released` in [`test_world_convergence.c`](../../tests/test_world_convergence.c).

## Applies to

openbc-server at `b1a00877`.
