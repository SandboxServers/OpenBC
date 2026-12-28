# Repair System — Behavioral Specification

How Bridge Commander's repair system works: queue management, repair rate formula, priority toggling, wire formats, and Engineering panel behavior. This document describes observable behavior and game script values only.

---

## Overview

Each ship has a single repair subsystem that manages a queue of damaged subsystems. The repair system continuously repairs subsystems from the front of the queue, with multiple repair teams working simultaneously. Players interact via the Engineering panel to prioritize which subsystems are repaired first.

---

## 1. Repair Queue

### Data Structure

The repair queue is a **doubly-linked list** with no fixed maximum size. It grows dynamically as subsystems are damaged.

### Queue Operations

| Operation | Behavior |
|-----------|----------|
| **Add** | New subsystems are inserted at the **tail** of the queue |
| **Remove** | Subsystems are removed when fully repaired, destroyed, or manually removed |
| **Duplicate check** | The queue is walked before adding; duplicates are silently rejected |
| **Destroyed exclusion** | Subsystems with 0 HP are NOT added to the queue; instead, the UI is notified to display them as "destroyed" |

### Logical Partitions

The queue has two logical zones determined by `num_repair_teams`:

| Zone | Positions | Status |
|------|-----------|--------|
| **Active** | First `num_repair_teams` items from head | Being actively repaired |
| **Waiting** | Remaining items after active zone | Queued but not yet receiving repair |

---

## 2. Repair Rate Formula

```
raw_repair = max_repair_points * repair_system_health_pct * dt

divisor = min(queue_count, num_repair_teams)

per_subsystem = raw_repair / divisor

condition_gain = per_subsystem / subsystem_repair_complexity
```

### Key Characteristics

1. **Repair system health scales output**: A damaged repair bay repairs slower. At 50% health, repair output is halved.
2. **Multiple subsystems repaired simultaneously**: Up to `num_repair_teams` subsystems are repaired each tick.
3. **Equal division**: The raw repair amount is split equally among all active repair slots (`min(queue_count, num_repair_teams)`).
4. **RepairComplexity divisor**: Each subsystem has a complexity value that further reduces repair speed. Higher complexity = slower repair.
5. **Switched off, nothing is repaired** and the list stays as it is. No control of the stock client switches the repair system: the power bars, their keys and the alert levels leave it out.
6. **Destroyed subsystems are skipped**: If a queued subsystem reaches 0 HP, it is not repaired. Instead, a "cannot be completed" notification is sent. It does NOT consume a repair team slot.

### Example (Sovereign class, healthy repair system, 2 items queued)

```
raw_repair = 50.0 * 1.0 * 0.033 = 1.65 per tick (at 30fps)
divisor = min(2, 3) = 2
per_subsystem = 1.65 / 2 = 0.825

For a sensor (complexity=1.0): condition_gain = 0.825 / 1.0 = 0.825 HP/tick
For a phaser (complexity=3.0): condition_gain = 0.825 / 3.0 = 0.275 HP/tick
For a tractor (complexity=7.0): condition_gain = 0.825 / 7.0 = 0.118 HP/tick
```

---

## 3. Priority Toggle Algorithm

When a player clicks a subsystem in the Engineering repair panel, a priority toggle occurs:

| Current Position | Action |
|-----------------|--------|
| **Active zone** (being repaired) | **Demote**: Remove from current position, re-insert at **tail** |
| **Waiting zone** (not being repaired) | **Promote**: Remove from current position, re-insert at **head** |

This is a **binary toggle** — there is no "move up one position" or gradual reordering. Clicking always jumps to the front or the back.

### "Being Repaired" Check

A subsystem is considered "being repaired" if it appears within the first `num_repair_teams` positions from the queue head. The check walks forward from head, counting up to `num_repair_teams` nodes.

---

## 4. Queue Auto-Management

### Auto-Add on Damage

When a subsystem takes damage (its condition drops below max_condition), the repair system automatically adds it to the queue:

1. Damage event fires (subsystem_hit)
2. Repair subsystem catches the event
3. Calls add-to-queue with duplicate rejection
4. If added AND this is the host in multiplayer: broadcasts notification to all clients

One hit can damage several subsystems. They join in the order of the ship's serialization list, each system followed by its own parts, and the hull after all others. In a recorded battle on a stock server every hit on a Sovereign (60) and a Galaxy (37) that hurt more than one was announced this way. With three teams, a hull damaged together with three other subsystems has to wait.

### Auto-Remove on Full Repair

During the repair tick, when a subsystem's condition reaches max_condition:

1. A "repair completed" event is posted
2. The handler removes the subsystem from the queue
3. UI is refreshed

### Destroyed Subsystem Handling

If a subsystem reaches 0 HP while in the repair queue:

1. During the repair tick, the destroyed subsystem is detected (condition <= 0)
2. A "repair cannot be completed" event is posted
3. The handler removes the subsystem from the queue
4. UI moves the item to the "destroyed" display area (vs just removing it)

### Rebuilt Subsystem Re-Queue

When a destroyed subsystem is rebuilt (e.g. via script command):

1. A "subsystem rebuilt" event fires
2. The handler checks if condition < max_condition
3. If so, re-queues the subsystem for continued repair

---

## 5. Engineering Panel UI

### Three Display Areas

| Area | Content | Click Action |
|------|---------|-------------|
| **Repair Area** | Subsystems being actively repaired (first `num_repair_teams`) | Click → demote to tail |
| **Waiting Area** | Queued but waiting for a free repair team | Click → promote to head |
| **Destroyed Area** | Subsystems at 0 HP | No action |

### Player Ship Tracking

The Engineering panel tracks whichever ship the local player controls. When the player's ship changes (e.g. spectator mode, game start), the panel:

1. Clears all displayed items
2. Points to the new ship's repair subsystem
3. Sets the number of active repair slots from the new ship's `num_repair_teams`

---

## 6. Wire Protocol

### Three Network Paths

Repair events use three distinct opcodes depending on direction and purpose:

#### Path 1: PythonEvent (opcode 0x06) — Host Auto-Notifications

**Direction**: Host → All Clients (reliable, NoMe group)

The host generates these automatically during the repair tick. The three events use
different factory classes:

| Event | Event Type | Factory | Wire Size (on-wire incl. opcode) |
|-------|-----------|---------|----------------------------------|
| ADD_TO_REPAIR_LIST | 0x008000DF | 0x0101 (base TGEvent) | 17 bytes (16-byte payload + opcode) |
| REPAIR_COMPLETED | 0x00800074 | 0x010C (TGObjPtrEvent) | 21 bytes (measured on a stock server 2026-12-27) |
| REPAIR_CANNOT_BE_COMPLETED | 0x00800075 | 0x010C (TGObjPtrEvent) | 21 bytes (measured on a stock server 2026-12-27) |

> **Wire-emission clarification (2026-05-29, Pass 1)**: REPAIR_COMPLETED and
> REPAIR_CANNOT_BE_COMPLETED **DO** emit on the wire as opcode 0x06 PythonEvent in
> stock STBC.exe (host-only via `HostEventHandler FUN_006A1150` under the
> `DAT_0097fa8a != 0` IS_MULTIPLAYER gate). Earlier OpenBC working memos contained
> a contradiction suggesting these were local-only; Pass 1's binary-truth catalog
> resolves this definitively.
>
> Byte-anchored emission sites (stock `RepairSubsystem::Update @ 0x005652A0`):
>
> | Event | Site address | Branch condition |
> |-------|--------------|-------------------|
> | REPAIR_COMPLETED (0x00800074) | 0x00565447 | `curCondition / maxCondition >= 1.0f` |
> | REPAIR_CANNOT_BE_COMPLETED (0x00800075) | 0x005653A4 | `curCondition <= 0.0f` (in-queue branch) |
> | REPAIR_CANNOT_BE_COMPLETED (0x00800075) | 0x005654E0 | `curCondition <= 0.0f` (post-queue-scan branch) |
>
> Subscription is installed at `MultiplayerGame_Ctor @ 0x0069E590` to the
> HostEventHandler vtable slot for both event IDs.
>
> **OpenBC currently does NOT emit these.** The `bc_repair_tick` in
> `src/shared/game/combat.c` silently removes completed entries and silently skips
> destroyed entries with no event emission. This is a playability bug for stock
> clients connected to OpenBC — see `docs/bugs/bug-reports/20260529-repair-completion-silent-drop.md`.

> **Revision 2026-05-29 (cascade correction)**: Earlier text said all three events used
> the same "SubsystemEvent (factory 0x0101)" serialization. That was wrong on two counts:
> (1) "SubsystemEvent" was a fabricated class name — factory 0x0101 IS plain TGEvent; and
> (2) REPAIR_COMPLETED and REPAIR_CANNOT_BE_COMPLETED use factory 0x010C (TGObjPtrEvent),
> not 0x0101. Only ADD_TO_REPAIR_LIST uses the base TGEvent (0x0101) class.
>
> **Open question**: TGObjPtrEvent's extension size is currently documented as +4 bytes
> (giving a 20-byte payload / 21 bytes on-wire). A mid-batch RE memo briefly reported
> +1 byte. Not blocking — OpenBC does not currently emit REPAIR_COMPLETED or
> REPAIR_CANNOT_BE_COMPLETED events. Flag for follow-up RE before relying on the exact
> on-wire size. See `../wire-formats/tgobjptrevent-wire-format.md` for the canonical
> reference.

**ADD_TO_REPAIR_LIST wire format** (factory 0x0101, 17 bytes on-wire fixed):
```
Offset  Size  Type    Field            Notes
------  ----  ----    -----            -----
0       1     u8      opcode           0x06
1       4     i32     factory_id       0x00000101  (base TGEvent)
5       4     i32     event_type       0x008000DF  (ADD_TO_REPAIR_LIST)
9       4     i32     source_obj_id    Damaged subsystem's network object ID
13      4     i32     dest_obj_id      Repair subsystem's network object ID
```

**REPAIR_COMPLETED / REPAIR_CANNOT_BE_COMPLETED wire format** (factory 0x010C — pending
verification, +4-byte int32 third object reference):
```
Offset  Size  Type    Field            Notes
------  ----  ----    -----            -----
0       1     u8      opcode           0x06
1       4     i32     factory_id       0x0000010C  (TGObjPtrEvent)
5       4     i32     event_type       0x00800074 or 0x00800075
9       4     i32     source_obj_id    Subsystem's network object ID
13      4     i32     dest_obj_id      Repair subsystem's network object ID
17      4     i32     obj_ptr          Third object reference (pending verification)
```

Both `source_obj_id` and `dest_obj_id` contain **subsystem-level object IDs** (globally
unique, auto-assigned at construction), NOT ship IDs. These are resolved on the receiving
end via the global object hash table.

#### Path 2: AddToRepairList (opcode 0x0B) — Dead Code in Multiplayer

**Correction (Feb 2026)**: Opcode 0x0B was **never observed** in any stock dedicated server
trace (3-player 33.5 min, 2-player 21 min with active combat and damage). The repair queue
is managed **entirely by the host automatically** — when a subsystem takes damage, the host
adds it to the queue and broadcasts the ADD_TO_REPAIR_LIST event via PythonEvent (0x06,
Path 1 above). Players CANNOT manually add items to the repair queue.

Opcode 0x0B is registered in the generic event forward handler table and would theoretically
be relayed if sent, but no client ever generates it during normal gameplay.

#### Path 3: RepairListPriority (opcode 0x11) — Client Priority Bump

**Direction**: Client → Host → All (relayed via GenericEventForward)
**Event type**: REPAIR_INCREASE_PRIORITY (preserved, no override)

Sent when a player clicks a subsystem in the repair queue to bump its priority.
This is the **only** player-initiated repair action in multiplayer.

**Correction (Feb 2026)**: Factory confirmed as **0x010C (ObjPtrEvent)**, NOT 0x0105
(CharEvent). The extra field is a 4-byte object ID (the subsystem being prioritized),
not a 1-byte char value.

**Wire format** (21 bytes fixed):
```
Offset  Size  Type    Field            Notes
------  ----  ----    -----            -----
0       1     u8      opcode           0x11
1       4     i32     factory_id       0x0000010C
5       4     i32     event_type       0x00800076 (REPAIR_INCREASE_PRIORITY)
9       4     i32     source_obj_id    Source object
13      4     i32     dest_obj_id      Repair subsystem object ID
17      4     i32     obj_ptr_value    Subsystem being prioritized (network object ID)
```

### GenericEventForward Relay Pattern

Opcode 0x11 uses the same relay mechanism as other GenericEventForward opcodes (0x07-0x12, 0x1B):

1. Client sends to host
2. Host removes sender from "Forward" group temporarily
3. Host forwards message to remaining group members
4. Host re-adds sender
5. Host deserializes and dispatches locally

Opcode 0x11 has event type override = 0 (preserve original), meaning the event type
(0x00800076) from the wire is used directly on the receiving end.

### Multiplayer Repair Model

In multiplayer, the repair queue operates as follows:
- **Host-authoritative**: The host runs the repair tick and auto-adds damaged subsystems
- **Players can only bump priority**: Clicking a subsystem in the Engineering panel sends
  opcode 0x11 (RepairListPriority). This moves the item to the front or back of the queue.
- **Three concurrent repair teams**: Up to `num_repair_teams` subsystems (typically 3) are
  actively repaired simultaneously
- **AddToRepairList (0x0B) is dead code**: Never sent by any client in observed traces. The
  host manages queue addition automatically via PythonEvent (0x06) notifications.

---

## 7. Event Types

| Event | Event Type | Direction | Trigger |
|-------|-----------|-----------|---------|
| ADD_TO_REPAIR_LIST | 0x008000DF | Host → All (opcode 0x06) | Subsystem damaged and auto-queued |
| REPAIR_COMPLETED | 0x00800074 | Host → All (opcode 0x06) | Subsystem reached max HP |
| REPAIR_CANNOT_BE_COMPLETED | 0x00800075 | Host → All (opcode 0x06) | Subsystem destroyed while queued |
| REPAIR_INCREASE_PRIORITY | 0x00800076 | Client → Host (opcode 0x11) | Player clicked priority toggle |
| SUBSYSTEM_HIT | 0x0080006B | Internal only | Damage triggers auto-add to queue |
| SUBSYSTEM_REBUILT | 0x00800070 | Internal only | Subsystem condition restored to max (NOT "SUBSYSTEM_DAMAGED" — earlier docs mislabelled this code; the binary string at the corresponding constant address is `SUBSYSTEM_REBUILT`) |
| SET_PLAYER | 0x0080000E | Internal only | Player's ship changed, reconfigure UI |

---

## 8. Collision → Repair Chain

When two ships collide, the following chain generates approximately **14 repair queue events**:

1. Collision detected → collision damage applied to both ships
2. Each damaged subsystem's condition drops below max → SUBSYSTEM_HIT event fires
3. Repair subsystem catches SUBSYSTEM_HIT → adds subsystem to queue (rejects duplicates)
4. If add succeeds on host: posts ADD_TO_REPAIR_LIST event
5. HostEventHandler serializes as opcode 0x06 → sends reliably to all clients
6. Each client deserializes, resolves object IDs via hash table, adds to local queue

**Per collision**: ~7 subsystems per ship x 2 ships = ~14 PythonEvent messages. Exact count varies with collision geometry and duplicate rejection.

---

## 9. Server Implementation Notes

### Host-Only Repair Processing

The repair tick (Update function) is **gated on host or standalone**:
- Standalone (not multiplayer): always processes repairs
- Multiplayer host: processes repairs
- Multiplayer client: does NOT process repairs (relies on host notifications)

### Event Broadcasting

The host broadcasts three event types via HostEventHandler (opcode 0x06):
- ADD_TO_REPAIR_LIST — so clients update their local queues
- REPAIR_COMPLETED — so clients remove completed items
- REPAIR_CANNOT_BE_COMPLETED — so clients show destroyed indicators

All three are sent reliably (ACK required).

### Object ID Resolution

Repair events reference subsystems by their globally unique network object IDs. These are NOT derived from ship IDs — they are sequential values assigned at construction time from a global auto-increment counter. The receiving end resolves IDs via a global hash table lookup.

A server implementation must:
1. Assign unique object IDs to every subsystem at ship creation time
2. Maintain a lookup table mapping ID → subsystem object
3. Use these IDs in all repair-related events

---

## 10. Ship Reference Values

### Sovereign-Class Repair Properties

| Property | Value |
|----------|-------|
| MaxRepairPoints | 50.0 |
| NumRepairTeams | 3 |
| Repair MaxCondition | 8,000 |
| Repair RepairComplexity | 1.0 |

### Subsystem RepairComplexity Values

| Subsystem | RepairComplexity | Effect |
|-----------|-----------------|--------|
| Sensor Array | 1.0 | Fastest repair (no divisor penalty) |
| Repair System | 1.0 | Fastest |
| Warp Core | 2.0 | 2x slower than complexity 1.0 |
| Hull | 3.0 | 3x slower |
| Impulse Engines | 3.0 | 3x slower |
| Bridge | 4.0 | 4x slower |
| Tractor System | 7.0 | Slowest (7x penalty) |
| Tractor Projector | 7.0 | Slowest |

Higher RepairComplexity = proportionally slower repair for that subsystem. The complexity value acts as a direct divisor on the repair points received.

---

## Related Documents

- [combat-system.md](combat-system.md) — Consolidated combat system spec (shields, weapons, cloak, tractor, repair summary)
- [collision-damage-event-chain.md](../bugs/collision-damage-event-chain.md) — Collision → damage → repair event chain
- [collision-shield-interaction.md](collision-shield-interaction.md) — Shield absorption during collisions
- [pythonevent-wire-format/](../wire-formats/pythonevent-wire-format/) — PythonEvent (opcode 0x06) polymorphic transport
- [set-phaser-level-wire-format.md](../wire-formats/set-phaser-level-wire-format.md) — GenericEventForward pattern reference
- [ship-subsystems/](ship-subsystems/) — Full subsystem catalog with HP and properties
