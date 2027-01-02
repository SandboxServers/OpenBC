# TGObjPtrEvent Wire Format — Specification

> **Revision 2026-05-29 (cascade correction)**: "TGSubsystemEvent" was a fabricated class name propagated across earlier OpenBC docs. **Factory 0x0101 IS plain TGEvent** (the base class itself), not an intermediate "TGSubsystemEvent" subclass. The corrected 3-class hierarchy is **TGEvent (0x0101) → TGCharEvent (0x0105) / TGObjPtrEvent (0x010C)**. ADD_TO_REPAIR_LIST uses base TGEvent (factory 0x0101, **16-byte payload, 17 bytes total on-wire including the opcode byte**). Earlier "17 bytes payload" wording was counting the opcode byte. TGObjPtrEvent payload size (currently documented as +4 bytes / 20-byte payload / 21 bytes on-wire) **needs follow-up verification** — agent and memo sources disagree on whether the +size is 1 or 4 bytes; since measured as 21 bytes on a stock server; OpenBC sends REPAIR_COMPLETED / REPAIR_CANNOT_BE_COMPLETED.

Wire format specification for TGObjPtrEvent, a TGEvent subclass that carries a third object reference as an int32 network ID. On the wire it carries the repair events in `0x06`, and `0x09`, `0x0D` and `0x11`. Weapon events of this class stay on the machine that raises them: the original's `0x06` carries only the three repair events and exploding ([RX-HOST_EVENT](../validation/pages/checks/RX-HOST_EVENT.md)).

---

## Overview

TGObjPtrEvent is one of five event classes that can be serialized inside PythonEvent (opcode 0x06) or TargetChanged (opcode 0x0D) messages. It extends TGEvent with a single int32 field containing a TGObject network ID — allowing events to reference three objects (source, destination, and an additional object pointer).

### Event Class Hierarchy

```
TGEvent (factory 0x0101, 16-byte payload / 17 bytes on wire including opcode)
  ├── TGCharEvent (factory 0x0105, 17-byte payload / 18 bytes on wire, +1 byte char)
  └── TGObjPtrEvent (factory 0x010C, 20-byte payload / 21 bytes on wire, +4 byte int32)

ObjectExplodingEvent (factory 0x8129, 24-byte payload / 25 bytes on wire) — separate hierarchy
```

TGObject (factory 0x02) is the base TGObject class, not an event class; TGEvent (0x0101) is the root of the event-class hierarchy.

See also:
- [pythonevent-wire-format/](pythonevent-wire-format/) — PythonEvent (0x06) overall wire format and factory dispatch
- [set-phaser-level-wire-format.md](set-phaser-level-wire-format.md) — TGCharEvent (0x0105) wire format

---

## Wire Format (21 bytes, fixed)

TGObjPtrEvent is identified by factory ID `0x0000010C` in the PythonEvent envelope.

```
Offset  Size  Type    Field            Description
------  ----  ----    -----            -----------
0       1     u8      opcode           0x06 (PythonEvent) or 0x0D (TargetChanged)
1       4     i32     factoryID        0x0000010C (identifies TGObjPtrEvent)
5       4     i32     eventType        Event type constant (e.g., ET_WEAPON_FIRED)
9       4     i32     sourceObjID      Source object network ID (0=NULL, -1=sentinel)
13      4     i32     destObjID        Destination object network ID (same encoding)
17      4     i32     objPtrID         Third object reference (TGObject network ID)
```

**Total**: 21 bytes on-wire including the 1-byte opcode (= 20-byte payload + 1 opcode). Base TGEvent contributes the 16-byte payload (factoryID + eventType + sourceObjID + destObjID); the +4 byte int32 `objPtrID` extension is appended.

### Object ID Encoding

All three object ID fields use the same encoding:
- `0` = NULL (no object)
- `-1` = sentinel value
- Any other value = the object's network ID (from TGObject ID allocation)

---

## IsA Chain

TGObjPtrEvent responds to factory ID checks for:
- `0x010C` (TGObjPtrEvent — itself)
- `0x0101` (TGEvent — parent / event-class base)
- `0x02`   (TGObject — grandparent / engine object base)

This means code that checks `IsA(0x0101)` (TGEvent) will match TGObjPtrEvent instances. Implementations must preserve this inheritance chain.

---

## Difference from TGCharEvent (0x0105)

Both TGObjPtrEvent and TGCharEvent are subclasses of TGEvent (factory 0x0101), but they carry different payload types:

| Property | TGObjPtrEvent (0x010C) | TGCharEvent (0x0105) |
|----------|----------------------|---------------------|
| Extension field | int32 (object network ID) | byte (single char value) |
| Wire extension | 4 bytes | 1 byte |
| Total wire size | 21 bytes | 18 bytes |
| Primary use | Weapon fire, target change, repair | Phaser intensity, subsystem control |

---

## Python API

The scripting API exposes TGObjPtrEvent through SWIG bindings:

```python
# Create a TGObjPtrEvent
pEvent = App.TGObjPtrEvent_Create()
pEvent.SetSource(sourceObject)
pEvent.SetDestination(destObject)
pEvent.SetObjPtr(thirdObject)         # sets the int32 object ID field
pEvent.SetEventType(App.ET_WEAPON_FIRED)
App.g_kEventManager.AddEvent(pEvent)

# Read the object pointer (resolves ID via hash table)
pObject = pEvent.GetObjPtr()
```

The SWIG `SetObjPtr` and `GetObjPtr` functions are called **exclusively from Python** — they have zero C++ call sites. All C++ producers write the field directly.

---

## C++ Event Types Carried by TGObjPtrEvent

### Network-Forwarded Events (cross the wire)

| Event Type | ET_ Constant | Context | objPtrID Contains |
|-----------|-------------|---------|-------------------|
| ET_WEAPON_FIRED | Offset 0x7C | All weapon fires (phaser, torpedo, tractor) | Target ID or 0 |
| ET_PHASER_STARTED_FIRING | Offset 0x81 | Phaser beam begins | Target ID |
| ET_PHASER_STOPPED_FIRING | Offset 0x83 | Phaser beam ends | Target ID |
| ET_TRACTOR_BEAM_STARTED_FIRING | Offset 0x7D | Tractor beam begins | Target ID |
| ET_REPAIR_INCREASE_PRIORITY | Offset 0x76 | Repair priority reorder (opcode 0x11) | Repair target subsystem ID |
| ET_STOP_FIRING_AT_TARGET_NOTIFY | Offset 0xDC | Stop firing notification (opcode 0x09) | Target ship ID or 0 |

### Local-Only Events (never sent over network)

| Event Type | ET_ Constant | Context | objPtrID Contains |
|-----------|-------------|---------|-------------------|
| ET_SET_PLAYER | Offset 0x0E | Player assignment | New player ship ID |
| ET_TARGET_WAS_CHANGED | Offset 0x58 | Ship re-targets | **Previous** target ID (not new) |
| ET_SUBSYSTEM_HIT | Offset 0x6B | Subsystem takes damage | Subsystem's own ID |
| ET_TRACTOR_TARGET_DOCKED | Offset 0x85 | Tractor docking complete | Docked ship ID |
| ET_SENSORS_SHIP_IDENTIFIED | Offset 0x88 | Sensor scan identifies ship | Identified ship ID |

Event type constants are offsets from `ET_TEMP_TYPE` (the base event constant defined in the scripting API).

### Dual-Fire Pattern

Weapon fire functions create **two** TGObjPtrEvent events simultaneously:

- **Phaser fire**: ET_PHASER_STARTED_FIRING + ET_WEAPON_FIRED
- **Tractor fire**: ET_TRACTOR_BEAM_STARTED_FIRING + ET_WEAPON_FIRED
- **Torpedo fire**: ET_WEAPON_FIRED only

This dual-fire pattern means every phaser/tractor firing cycle generates at least 4 TGObjPtrEvent messages (start_specific + weapon_fired + stopped_specific + stop_notify).

### ET_TARGET_WAS_CHANGED — Previous Target

Uniquely, ET_TARGET_WAS_CHANGED stores the **previous** target's ID in objPtrID, not the new target. This allows handlers to clean up references to the old target before the new one is applied.

### ET_STOP_FIRING_AT_TARGET_NOTIFY

The phaser and tractor systems raise it with no check for being the host, and a client sends `0x09` ([events](../protocol/events.md)).

---

## Python Script Event Types (72+ call sites)

Python scripts create TGObjPtrEvents for 27+ additional event types, all **local-only** (never network-forwarded). Most common:

| ET_ Constant | Usage | Game System |
|-------------|-------|-------------|
| ET_ACTION_COMPLETED | 54 sites | Action/sequence callbacks |
| ET_CHARACTER_ANIMATION_DONE | 46 sites | Bridge crew animation completion |
| ET_SET_ALERT_LEVEL | 15 sites | Red/Yellow/Green alert |
| ET_MISSION_START | 11 sites | Mission initialization |
| ET_PLAYER_BOOT_EVENT | 8 sites | Player boot from server |
| ET_HAIL | 2 sites | Ship hailing |

---

## An older count

In a 33.5-minute 3-player battle (59 kills, 84 collisions):
- **1,718 of 3,825 PythonEvents** used factory 0x010C (TGObjPtrEvent)
- An older analysis explained the count by weapon events in `0x06`. They don't travel in it, so what made up the count is not known

---

## Decoded Packet Example

The layout, filled in with a weapon event. It is not a recording: weapon events are not sent in `0x06`.

```
06                    opcode = 0x06 (PythonEvent)
0C 01 00 00           factoryID = 0x0000010C (TGObjPtrEvent)
7C 00 80 00           eventType = ET_WEAPON_FIRED
FF FF FF 3F           sourceObjID = 0x3FFFFFFF (Player 0's ship base ID)
FF FF FF 3F           destObjID = 0x3FFFFFFF (same ship — self-reference)
2A 00 00 00           objPtrID = 0x0000002A (weapon subsystem's TGObject ID)
```

---

## Implementation Requirements

An OpenBC implementation SHALL:

1. **Register factory ID 0x010C** in the TGStreamedObject factory for PythonEvent deserialization
2. **Serialize/deserialize the int32 objPtrID** as the last field after the base TGEvent fields
3. **Preserve the IsA chain**: 0x010C → 0x0101 (TGEvent) → 0x02 (TGObject) — a 3-class hierarchy, not 4
4. **Send no weapon events in `0x06`**
5. **Take `0x09` from clients**: its event is not raised by the host alone
6. **Store previous target ID** (not new) in ET_TARGET_WAS_CHANGED events
7. **Forward network events** through the PythonEvent path (opcode 0x06 server→client, 0x0D client→server) or GenericEventForward path (opcodes 0x09, 0x11) as appropriate

---

## Factory ID Summary Table

| Factory ID | Class | Wire Size (incl. opcode) | Extension |
|-----------|-------|--------------------------|-----------|
| 0x0002 | TGObject | (base engine object, not serialized as an event) | — |
| 0x0101 | TGEvent (event-class base) | 17 bytes (16-byte payload + 1 opcode) | (none) |
| 0x0105 | TGCharEvent | 18 bytes | +1 byte (char) |
| **0x010C** | **TGObjPtrEvent** | **21 bytes** | **+4 bytes (int32 object ID) — pending verification** |
| 0x8129 | ObjectExplodingEvent | 25 bytes | +4 int32 + 4 float |

**Settled 2026-12-27**: a stock server sends 21 bytes for REPAIR_COMPLETED, `06 0C010000 74008000 <repair system> <ship> <system>`, so +4 bytes is right. OpenBC sends the same. **Former open question (2026-05-29 cascade)**: TGObjPtrEvent extension size is documented here as +4 bytes (int32 objPtrID), but a mid-batch agent memo reported "+1 byte" while a later resolution memo reaffirmed "+4 bytes". OpenBC does not currently emit the affected REPAIR_COMPLETED / REPAIR_CANNOT_BE_COMPLETED events, so this is not blocking; flag for follow-up RE before relying on TGObjPtrEvent's exact on-wire size.
