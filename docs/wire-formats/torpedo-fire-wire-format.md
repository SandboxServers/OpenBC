# TorpedoFire Wire Format (Opcode 0x19)

Wire format specification for torpedo launch messages in Bridge Commander multiplayer, documented from network packet captures and the game's shipped Python scripting API.

---

## Overview

TorpedoFire (opcode 0x19) is sent when a player launches a torpedo. It is the 4th most frequent game opcode in active combat sessions (1,089 wire packets in a 33.5-minute, 3-player battle).

**Direction**: Client (owner) → Server → all other clients
**Delivery**: Reliable (ACK required)
**Server behavior**: The original passes it on unchecked, and each game creates and flies the torpedo. Our server checks the weapon, corrects the player number and does the damage itself ([weapons](../protocol/weapons.md)).

---

## Wire Format

### Without Target (10 bytes)

When the torpedo has no lock-on target (bit 2 of flags set):

```
Offset  Size  Type    Field
------  ----  ----    -----
0       1     u8      opcode              0x19
1       4     i32     subsystemObjectID   Torpedo tube network object ID (LE)
5       1     u8      playerId            Who fired: player number
6       1     u8      flags               Bit field (see Flags below)
7       3     cv3     velocity            Torpedo velocity direction (CompressedVector3)
```

### With Target (18 bytes)

When the torpedo has a lock-on target (bit 2 of flags clear):

```
Offset  Size  Type    Field
------  ----  ----    -----
0       1     u8      opcode              0x19
1       4     i32     subsystemObjectID   Torpedo tube network object ID (LE)
5       1     u8      playerId            Who fired: player number
6       1     u8      flags               Bit field (see Flags below)
7       3     cv3     velocity            Torpedo velocity direction (CompressedVector3)
10      4     i32     targetObjectID      Target ship network object ID (LE)
14      4     cv4     targetBBox          Target bounding position (CompressedVector4)
```

---

## Field Descriptions

### subsystemObjectID (i32)

The network object ID of the torpedo tube subsystem that fired. This is NOT the ship's object ID — it is the specific TorpedoTube subsystem's ID, allocated from the owning player's object ID range.

To determine which player fired: extract the player slot from the object ID using the standard formula `(objectId - 0x3FFFFFFF) >> 18`.

### playerId (u8)

The player number of whoever fired. Numbers are given in turn (the first player is 2), so after a rejoin it does not follow from the seat. Earlier versions of this document took
it for a torpedo type. The type is not in the message: every game knows which torpedo
a ship has loaded from its own copy of the ship, and changes come by opcode 0x1B.

### flags (u8)

| Bit | Name | Meaning |
|-----|------|---------|
| 0 | play sound | Named so in the original's source |
| 1 | skew fire | Named so in the original's source. The receiver takes bits 0 and 1 in the other order, so our server reads bit 1 as "heard" |
| 2 | noTarget | If set: no target data follows (unguided torpedo) |

**Conditional fields**: `targetObjectID` and `targetBBox` are present ONLY when bit 2 is clear (torpedo has a target).

### velocity (cv3)

The torpedo's velocity direction at the moment of fire. CompressedVector3: three signed bytes, each encoding a direction component as `round(component * 127.0)`, range -1.0 to +1.0.

### targetObjectID (i32)

The network object ID of the torpedo's lock-on target. Only present when `!(flags & 0x04)`.

### targetBBox (cv4)

Target bounding position, 4 bytes: three signed direction bytes, and one byte for the distance as a part of the target's radius, which each game takes from its own model data.

Only present when `!(flags & 0x04)`.

---

## Torpedo Type Table

Source: `scripts/Multiplayer/SpeciesToTorp.py` (shipped with the game)

| Index | Constant | Torpedo Script |
|-------|----------|----------------|
| 0 | UNKNOWN | — |
| 1 | DISRUPTOR | Disruptor |
| 2 | PHOTON | PhotonTorpedo |
| 3 | QUANTUM | QuantumTorpedo |
| 4 | ANTIMATTER | AntimatterTorpedo |
| 5 | CARDTORP | CardassianTorpedo |
| 6 | KLINGONTORP | KlingonTorpedo |
| 7 | POSITRON | PositronTorpedo |
| 8 | PULSEDISRUPT | PulseDisruptor |
| 9 | FUSIONBOLT | FusionBolt |
| 10 | CARDASSIANDISRUPTOR | CardassianDisruptor |
| 11 | KESSOKDISRUPTOR | KessokDisruptor |
| 12 | PHASEDPLASMA | PhasedPlasma |
| 13 | POSITRON2 | Positron2 |
| 14 | PHOTON2 | PhotonTorpedo2 |
| 15 | ROMULANCANNON | RomulanCannon |

MAX_TORPS = 16 (indices 0-15; only 1-15 are valid).

---

## Relay Behavior

The original's host passes the message on unchecked and creates the torpedo in its own game; each peer computes hit and damage for itself.

Our server differs: it drops a shot from a weapon the ship does not have or that is destroyed, writes the sender's player number into it, limits how fast damage counts, and is the only one that does the damage ([weapons](../protocol/weapons.md)).

---

## Observed Frequency

From a 33.5-minute, 3-player FFA combat session:

| Metric | Value |
|--------|-------|
| Total wire packets | 1,089 |
| Unique torpedo events (pre-relay) | 363 |
| Relay ratio | 3:1 (consistent with 3-player relay) |
| Average rate | ~0.54 torpedoes/second |

---

## Implementation Notes

1. **Variable length**: Message is 10 bytes without a target, 18 bytes with a target. Parse the `flags` byte before reading target fields.

2. **Subsystem ID, not ship ID**: The `subsystemObjectID` identifies the specific torpedo tube, not the ship. Use the object ID range formula to determine the owning player.

3. **Mod compatibility**: Mods may define torpedo types beyond index 15 (sent by opcode 0x1B). Our server drops a `0x1B` that names a slot the ship does not have.

4. **Not relay only**: our server checks the data and does the damage.

---

## Related Documents

- **[stateupdate-wire-format/](stateupdate-wire-format/)** — Position data for tracking torpedo tube subsystems
- **[explosion-wire-format.md](explosion-wire-format.md)** — Explosion messages generated on torpedo impact
- **[objcreate-wire-format/](objcreate-wire-format/)** — SpeciesToTorp table reference
- **[../protocol/protocol-reference.md](../protocol/protocol-reference.md)** — Complete opcode table
