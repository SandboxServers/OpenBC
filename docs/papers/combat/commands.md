# Trigger and target lifecycle

Your game says when you start and stop firing, and the server does the damage in between.

*Player summary.* Holding phasers on someone is one "start" and one "stop". Torpedoes and pulse shots are one message each.

*Scope.* Player-flown ships on a dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Vocabulary and state

| Message | Meaning |
|---|---|
| StartFiring | A weapon group or the tractor system, a target and an aim point on it. Stock games send it twice, and again for a new aim. |
| StopFiring | The group lets go. |
| StopFiringAt | Stop on one target. |
| SubsystemStatus | A system switched on or off. |
| TorpedoFire, PulseFire | One shot. |

The server keeps `phaser_target_id` and `phaser_aim` for a held group, and `tractor_target_id` for a tractor.

## Who decides

The player requests. The server refuses messages that name another player's ship or a weapon the ship does not have (`names_anothers`, `names_no_weapon` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)), then relays to the others. The server alone decides what the held beam damages ([phasers](phasers.md)). A shot's firer is rewritten to the sender's player number.

## Order and endings for phasers

| Cause | Damage still due |
|---|---|
| StopFiring | Yes, then the group is idle. |
| New target | Yes, then the new target is held. |
| Phaser group switched off | Yes. |
| Target cloaks, or the two are no longer in one place (a warp) | Yes, then release. |
| Target is destroyed and its wreck still burns | Yes: a burning wreck is still held. |
| Target is gone (left, or replaced by a new ship), or the shooter is fully cloaked | No. |

A new aim at the same ship only moves the aim point. StopFiringAt is relayed to the others but changes nothing in the server's held phasers (read from the code; we have not checked whether stock games send it without StopFiring).

A tractor beam ends the same way: on stop, if the target cloaks, warps away, dies or leaves, or when the server finds the beam no longer works, in which case it tells everyone.

Ships the server flies, such as the Mission5 starbase, choose targets in [`server_gunnery.c`](../../../src/server/server_gunnery.c): they look every few seconds, pick only what their sensors show, and give up on a target no bank bears on after about 0.67 s.

## Numbers

There are no damage numbers here; see [phasers](phasers.md). Torpedo and pulse rate limits are in [ordnance](ordnance.md).

## Why

Damage is the server's work because a stock game sends only the start and the stop (compatibility need, noted at `note_start_firing`).

## Evidence

- Tests: `phaser_group_is_told_from_the_others` in [`test_held_weapons.c`](../../../tests/test_held_weapons.c); [`test_game_events.c`](../../../tests/test_game_events.c) for parsing.
- Checks: [FIRE-01](../../validation/pages/checks/FIRE-01.md) (tap, hold, release, switch targets) matched in paired games and is to be renewed, as code has changed since. [FIRE-02](../../validation/pages/checks/FIRE-02.md), [FIRE-04](../../validation/pages/checks/FIRE-04.md), [FIRE-05](../../validation/pages/checks/FIRE-05.md) are In progress. [FIRE-03](../../validation/pages/checks/FIRE-03.md) is open.

## Interactions, limits and maintenance

Untried: lost lock, death and respawn while holding fire, weapon groupings. A newcomer does not get an old StartFiring from this code path; what a newcomer sees of a held beam is unknown. Next experiment: join while a player holds phasers. Reopen on changes to the firing handlers.
