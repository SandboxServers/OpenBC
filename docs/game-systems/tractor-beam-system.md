# Tractor Beam System — Specification

> **2026-05-29 cascade correction**: References to "TGSubsystemEvent (factory 0x0101)" in this document are inaccurate per binary RE. **Factory 0x0101 IS plain TGEvent** (the base event class itself), not a "TGSubsystemEvent" subclass. The corrected hierarchy is TGEvent (0x0101) → TGCharEvent (0x0105) / TGObjPtrEvent (0x010C). Behavioral findings still stand — only the class label is wrong. See `../wire-formats/tgobjptrevent-wire-format.md` for the canonical reference.

Behavioral specification of the Bridge Commander tractor beam mechanics: what a beam does to its target, when it starts and ends, what it costs, and what the server does.

---

## Overview

The tractor beam is a weapon system that applies force to a target ship instead of dealing damage. In a multiplayer match it can only tow; the other modes belong to scripts and the computer's ships. It drains the main battery fast, and does not slow the ship it comes from.

See also:
- [weapon-system.md](weapon-system.md) — weapon charge/recharge mechanics (shared base class)
- [combat-system.md](combat-system.md) — damage pipeline (tractor does NOT deal damage)
- [power-system/](power-system/) — power budget for tractor subsystem

---

## Class Hierarchy

```
WeaponSystem
  └── TractorBeamSystem (container, manages all projectors)

Weapon → EnergyWeapon
  └── TractorBeamProjector (individual beam emitter)
```

A ship may have multiple TractorBeamProjectors (e.g., forward and aft) managed by a single TractorBeamSystem.

---

## Hardpoint Configuration

### TractorBeamSystem (Container)

| Parameter | Accessor | Typical (Galaxy) | Description |
|-----------|----------|-------------------|-------------|
| MaxCondition | `SetMaxCondition()` | 3000.0 | System HP |
| WeaponSystemType | `SetWeaponSystemType()` | WST_TRACTOR | Must be set to tractor type |
| SingleFire | `SetSingleFire()` | 1 | Only one projector fires at a time |
| AimedWeapon | `SetAimedWeapon()` | 0 | Not an aimed weapon |
| NormalPowerPerSecond | `SetNormalPowerPerSecond()` | 600.0 | Power draw rate |

### TractorBeamProjector (Per-Emitter)

| Parameter | Accessor | Typical (Galaxy Fwd) | Typical (Galaxy Aft) | Description |
|-----------|----------|---------------------|---------------------|-------------|
| MaxDamage | `SetMaxDamage()` | 50.0 | 80.0 | Maximum tractor force (NOT damage) |
| MaxDamageDistance | `SetMaxDamageDistance()` | 118.0 | 118.0 | Range: the beam reaches no further, and never beyond 500 |
| MaxCharge | `SetMaxCharge()` | 5.0 | 5.0 | Not used by tractor beams |
| MinFiringCharge | `SetMinFiringCharge()` | 3.0 | 3.0 | Not used |
| NormalDischargeRate | `SetNormalDischargeRate()` | 1.0 | 1.0 | Not used |
| RechargeRate | `SetRechargeRate()` | 0.3 | 0.5 | Not used |

**Note**: Despite the name "MaxDamage", tractor beams do NOT deal damage. The MaxDamage value represents the maximum tractor force output.

---

## Tractor Beam Modes

The tractor system has 6 operational modes. The mode is TOW to begin with and TOW again after every stop, and only the computer's ships and scripts choose another. No control a player has does, and the mode is not sent, so **in multiplayer every beam tows**.

| Value | Mode | Description |
|-------|------|-------------|
| 0 | HOLD | Zero target's velocity — hold in place |
| 1 | TOW | Move target toward source ship (default mode) |
| 2 | PULL | Pull target closer to source |
| 3 | PUSH | Push target away from source |
| 4 | DOCK_STAGE_1 | Docking approach — tow + transition to DOCK_STAGE_2 |
| 5 | DOCK_STAGE_2 | Docking final alignment |

### Mode Behavior Details

#### HOLD (Mode 0)
- Computes the force needed to stop the target: `neededForce = targetMass * targetSpeed`
- If tractor force ≥ needed force: target velocity set to zero, excess force returned
- If tractor force < needed force: target velocity is scaled down by `(1.0 - force/neededForce)`
- Target maintains position but cannot accelerate away

#### TOW (Mode 1) and DOCK_STAGE_1 (Mode 4)
- First stops the target (same as HOLD)
- What force is left draws the target to a point 10 units out from the projector, at most 3 units a second and no further than the force pays for: `distance = force / targetMass`
- The step is also set as the target's velocity, so the next frame has to stop it again: a target at rest is drawn in at about half that rate
- Turning is slowed by the same share as the velocity, and stopped with it
- In DOCK_STAGE_1: automatically transitions to DOCK_STAGE_2 when target is close enough

#### PULL (Mode 2)
- Applies force vector pulling the target directly toward the source ship
- Does not first stop the target (target can still drift)

#### PUSH (Mode 3)
- Applies force vector pushing the target away from the source ship

#### DOCK_STAGE_2 (Mode 5)
- Final docking alignment
- Precisely positions and orients the target relative to the source
- Posts ET_TRACTOR_TARGET_DOCKED event on completion

---

## Force Computation

```
force = maxDamage * projectorCondition * systemCondition * engineCondition * dt
```

- `engineCondition` is that of the towing ship's impulse engines, averaged over the engines
- A beam only reaches as far as MaxDamageDistance, so within reach distance makes no difference

---

## No Speed Drag

The impulse engines do ask the tractor system how much of its force is in use, and would slow the ship by that share. But the system clears that number at the end of its own update, which comes after the beams have worked and before any engine looks. The engines always read zero: **a ship that tows is not slowed**.

---

## Tractor Beam Does NOT Deal Damage

After comprehensive analysis of all six mode handler functions, **none of them call any damage function on the target ship**. The tractor beam only manipulates the target's velocity and angular velocity.

---

## Beam Lifecycle

The player's game sends StartFiring (0x07) with the tractor system, the target and the point aimed at. From then on the ship holds that target, and the beam goes on and off by itself until the hold ends.

### The beam is on while

- the projector's condition times the system's is not below its disabled level
- the **main** battery holds 5% of its capacity, or 1% once this projector's beam is on. The backup battery does not count
- the point aimed at is in range and inside the projector's arcs
- the ship is not fully cloaked, and its sensors are on, powered and not disabled
- no other ship is on the line between the projector and that point

Only one projector works at a time. The last one used is tried first.

### The hold ends when

- the player stops it: StopFiring (0x08)
- the target cloaks fully, is destroyed or leaves
- the system is switched off or disabled. The host then sends StopFiring to every player

### Power

The system draws its normal power only while a beam is on, from the main battery first and from the backup when that is empty. Only the host keeps the batteries: clients never lower their own and show what the health updates (0x20) tell them.

---

## Friendly Fire Tractor Penalty

In single player the mission scripts track how long the player tractors friendly ships. Multiplayer missions set up the warnings for weapon hits only, not this:

| Parameter | Description |
|-----------|-------------|
| FriendlyTractorTime | Accumulated time spent tractoring friendlies |
| FriendlyTractorWarning | Time threshold for warning the player |
| MaxFriendlyTractorTime | Time threshold for the end of the mission |

A warning fires each time another warning threshold is passed. Nothing makes the ship let go of the beam.

---

## Network Events

| Event | Name | Direction |
|-------|------|-----------|
| ET_TRACTOR_BEAM_STARTED_FIRING | Tractor activated | Local notification |
| ET_TRACTOR_BEAM_STARTED_HITTING | Beam is hitting target | Local notification |
| ET_TRACTOR_BEAM_STOPPED_HITTING | Beam lost target | Local notification |
| ET_WEAPON_FIRED | Generic weapon fire (dual-fired with above) | Local notification |
| ET_STOP_FIRING_AT_TARGET_NOTIFY | Stop firing at target (host-only) | Host → All (opcode 0x09) |
| ET_TRACTOR_TARGET_DOCKED | Docking complete | Local notification |

### Multiplayer Propagation

A beam uses the same messages as phasers: StartFiring (0x07) and StopFiring (0x08), with the
object ID of the tractor system. The host passes them on. Every game, the host's included, then
works the beam on its own copies of the two ships. The target's own game tows its ship for real
and reports the new position as always, so the host does not correct it.

---

## Implementation Requirements

The server (`src/shared/game/tractor.c`):

1. **Passes on** StartFiring and StopFiring, and notes who holds whom
2. **Tows its own copy** of the target, which shots hit and other players see, as above
3. **Drains the batteries** while a beam is on, which is what ends a long tow
4. **Sends StopFiring** to all when the system is switched off or disabled
5. Does no damage, and does not slow the towing ship

---

## Constants

| Name | Description |
|------|-------------|
| TBS_HOLD | Mode 0: Hold target in place |
| TBS_TOW | Mode 1: Tow target toward source (default) |
| TBS_PULL | Mode 2: Pull target closer |
| TBS_PUSH | Mode 3: Push target away |
| TBS_DOCK_STAGE_1 | Mode 4: Docking approach |
| TBS_DOCK_STAGE_2 | Mode 5: Docking final alignment |
| WST_TRACTOR | WeaponSystemType constant for tractor systems |
