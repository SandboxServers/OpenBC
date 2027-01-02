# PulseFire Wire Format (Opcode 0x1A)

A pulse weapon fires a bolt: the cannons of the Bird of Prey, Vor'cha, Warbird, Marauder and
Cardassian Hybrid. The bolt is a projectile like a torpedo. It takes time to arrive, can miss,
and hits whatever is in its way. (This message was long taken for a phaser hit and called
BeamFire. Phasers only use StartFiring, 0x07, and StopFiring, 0x08.)

**Direction**: owner to host, host to all others. **Delivery**: reliable.

| Offset | Size | Type | Field |
|---|---|---|---|
| 0 | 1 | u8 | 0x1A |
| 1 | 4 | i32 | object ID of the weapon that fired (not of the ship) |
| 5 | 1 | u8 | number of the player who fired |
| 6 | 3 | cv3 | direction of the shot, one signed byte an axis, x 127 |
| 9 | 1 | u8 | flags: 1 = play the sound, 2 = a target follows |
| 10 | 4 | i32 | object ID of the target, only with flag 2 |

## What the host does

It passes a shot on whatever its own idea of the ship's charge (it drops one from a weapon the ship does not have, and floods), and then flies the bolt
itself. Its own copy does the damage.

- The bolt is the one in the weapon's script (`SetModuleName`): `projectile` in our
  `subsystems.json`, one of `data/vanilla-1.1/projectiles/`.
- It starts at the weapon, with the bolt's launch speed along the direction plus the ship's
  velocity.
- None of the original bolts can steer. With a target, the bolt is turned, at the same speed,
  towards where the middle of the target will be when it gets there.
- Damage is the script's times 0.2, 0.5 or 1.0 for the weapon's power setting. The setting is
  0.5 and no message changes it. Damage from there on is as for a torpedo.

Cannons fire in pairs or more, in the same packet, so a limit on the rate of fire has to be
kept for each weapon. A ship that has just begun to decloak fires in the packet that says so,
sometimes ahead of the news.

## In a recorded battle

33.5 minutes, three players, one of them in a Vor'cha for a while: 52 shots, each passed on to
the two others.

## Related

- [torpedo-fire-wire-format.md](torpedo-fire-wire-format.md)
- [event-forward-wire-format.md](event-forward-wire-format.md), StartFiring and StopFiring
- [../game-systems/cloaking-system.md](../game-systems/cloaking-system.md)
