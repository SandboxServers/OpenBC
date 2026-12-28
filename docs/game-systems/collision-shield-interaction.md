# Collision-Shield Interaction

How collision damage interacts with shields in Bridge Commander multiplayer, documented from observable behavior, network packet captures, and the game's shipped Python scripting API.

---

## Overview

Collision damage **bypasses** shields. An earlier version of this page said the opposite; a stock capture disproved it.

The three damage paths each have distinct shield behavior.

---

## Three Damage Paths and Their Shield Behavior

### 1. Collision Damage: Shields Play No Part

Measured from a stock dedicated server and stock client on 2026-12-26: three full-speed hits on an asteroid, by a Galaxy, a Sovereign and a Nebula with full shields.

1. All six shields and the shield generator were still at full afterwards
2. The hull took the full damage of each contact
3. So did every system near a contact point, without reducing what the hull took
4. The torpedo, phaser and tractor systems were lost in all three hits. Individual tubes were not
5. The Nebula was destroyed with hull left (1,938 of 12,000), because its Bridge had reached zero: a ship is lost with its first critical system

Damage per contact is `force / mass / contacts x 900 + 500`, applied in full to the hull
and to each system near that contact. Checked with staged rams on the original server
(2026-12-26, see [staged-fights.md](../guides/staged-fights.md)), with one contact and
with two: force 182.62 on an Akira left its hull at 6151.9 of 9000.

When the shield generator falls below its disabled level, all six shields go to zero.

### 2. Weapon Damage: Binary Shield Gate + Per-Subsystem

When a weapon hits:

1. **Pre-filter (binary gate)**: The engine traces the weapon's ray against the shield ellipsoid. If the ray intersects and the shield facing has HP, the hit is **fully absorbed** — no damage reaches hull at all
2. About 72% of weapon hits are stopped at this gate (observed in stock 3-player combat)
3. If the weapon passes through (shield facing depleted, or angle/geometry allows penetration), damage enters the same per-subsystem pipeline as collisions
4. Weapon damage **excludes the power subsystem** from the hit list when multiple subsystems are in range

### 3. Explosion Damage: Uniform Area-Effect

When a ship explodes (area-of-effect):

1. **Uniform shield drain**: Damage is divided equally across all 6 shield facings (1/6 each)
2. Each facing independently absorbs up to its current HP for its share
3. Whatever isn't absorbed by shields flows through to subsystem/hull damage
4. A ship with 5 full facings and 1 empty facing still loses 1/6 of the damage to hull

---

## Comparison Table

| Aspect | Collision | Weapon | AoE Explosion |
|--------|-----------|--------|---------------|
| Shield check | None | Binary gate + per-subsystem | Uniform 1/6 per facing |
| Shield bypass rate | 100% | ~72% absorbed at gate | 0% bypass (always checked) |
| Damage reach rate | 100% enters pipeline | ~28% enters pipeline | 100% enters pipeline |
| Power subsystem hit? | Yes | No (excluded from list) | Yes (via subsystem path) |
| Facing selectivity | None | Hit-facing only | All 6 equally |
| Contact multiplication | Per-contact point | Single hit | Single area |

---

## Observable Consequences

### What a Stock Server Sends When a Collision Destroys a Ship

1. OBJECT_EXPLODING (0x06), 6-8 ms after the report, with a lifetime of 12.4 to 13.8 s
2. The score (0x36)
3. One ADD_TO_REPAIR_LIST (0x06) for each system this hit took to zero and for each weapon system, which go to zero with any lost ship. Systems on the repair list already get none, and nor do damaged ones
4. Ordinary health updates (flag 0x20) until the lifetime ends. The hull keeps falling by 5% of its maximum about every 0.58 s

### Stock Trace Data (15-minute 3-player session)

| Metric | Value |
|--------|-------|
| Collision checks | 79,605 |
| Actual collision damage events | 229 (0.3% trigger rate) |
| Weapon hits | 1,939 |
| Weapon hits past shields | 536 (28% pass rate) |
| Total damage events reaching subsystems | 765 (536 weapon + 229 collision) |

---

## Server Implementation Notes

Collisions: `bc_combat_apply_collision()` in `src/shared/game/combat.c`. The three captured hits are test vectors in `tests/test_collision_damage.c`. The exploding lifetime is fixed at 9.5 s, shorter than stock. Every report counts: the original has no limit on the host, only on how often a client reports.

### Shield Facing Determination

The facing is determined by the dominant component of the impact direction in ship-local space:

| Direction | Facing |
|-----------|--------|
| +Y (forward) | Front |
| -Y (aft) | Rear |
| +Z (up) | Top |
| -Z (down) | Bottom |
| +X (starboard) | Right |
| -X (port) | Left |

This is a maximum-component test (equivalent to cube face selection), not a dot-product projection.

### Power Subsystem Exclusion

The stock game excludes the power subsystem (reactor/warp core) from the subsystem hit list for weapon damage but NOT for collision damage. This means collisions can directly damage the reactor, potentially causing cascading power failures. The `isCollision` flag controls this behavior.

---

## Wire Format Impact

Collision damage uses the same network messages as other damage types:
- **Opcode 0x15** (CollisionEffect): Client → Host, carries collision force and contact points
- **Flag 0x20** (StateUpdate): Host → Client, carries authoritative subsystem conditions
- **Opcode 0x06** (PythonEvent): Host → Client, carries ADD_TO_REPAIR_LIST events

The server works out the damage from opcode 0x15, then sends the resulting subsystem conditions via flag 0x20 health updates and repair events via opcode 0x06.

---

## Relationship to Other Docs

- [collision-damage-event-chain.md](../bugs/collision-damage-event-chain.md) — How collision damage generates PythonEvent messages (the event chain after damage is applied)
- [collision-effect-wire-format.md](../wire-formats/collision-effect-wire-format.md) — Opcode 0x15 wire format
- [pythonevent-wire-format/](../wire-formats/pythonevent-wire-format/) — Opcode 0x06 wire format for subsystem damage events
