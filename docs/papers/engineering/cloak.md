# Cloaking as a state machine

Cloaking takes a few seconds each way, takes your shields down at once, and gives them back a second after you have reappeared.

*Player summary.* You cannot fire while fully hidden. While you are fading in or out you can fire, and be fired on.

*Scope.* Stock ships with a cloaking device, dedicated server with the registry loaded. Code read at `b1a00877`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

| State | Meaning |
|---|---|
| `DECLOAKED`, `CLOAKING`, `CLOAKED`, `DECLOAKING` | The four phases (`cloak_state`). |
| pending | Asked for, waiting for the device to look (`cloak_pending`). |
| waiting | Asked for with a disabled device; starts after repair (`cloak_waiting`). |
| requested and said | What others are shown, and the owner's last bit (`cloak_requested`, `cloak_said`). |

## Who decides

The owner's game reports a cloak bit in its position update. The server follows it (`apply_owner_cloak` in [`server_dispatch.c`](../../../src/server/server_dispatch.c)), tells the others of the device switch, and runs its own timers (`bc_cloak_step` in [`combat.c`](../../../src/shared/game/combat.c)). Explicit start and stop messages exist and are handled, but stock games have not been seen sending them.

## Order

1. Switched on: the request waits for the device's next look, up to 0.33 s (`BC_CLOAK_TICK`). A decloaking ship goes straight back up from where it was.
2. Cloaking begins: the shields go off immediately, keeping their points. Shields are switched back on only through step 4.
3. After 5 s (`BC_CLOAK_TRANSITION_TIME`) the ship is cloaked.
4. Switched off: 5 s of decloaking. Any facing at zero is set to 1 point. One second later (`BC_CLOAK_SHIELD_DELAY`) the shields are switched on again.
5. A disabled or destroyed device cannot start. A request made against one is announced to the others, and the ship cloaks once the device is repaired (`bc_cloak_resume`).

Fully cloaked, the ship cannot fire or hold beams, and others cannot hold beams or tractors on it (`bc_cloak_can_fire`). Torpedoes that were homing fly to where it was last seen.

On the server a cloak fails through energy only if the device is off or disabled, because a remote player's systems are never starved ([power](power.md)). A stock owner's game reports the reveal when its own power runs out.

## Numbers

*Derived timeline* for a ship that is fully cloaked and switches off:

| Event | Time |
|---|---|
| decloak starts | 0 s |
| visible, able to be held by beams | 0 s (decloaking) |
| fully visible | 5 s |
| shields switched on | 6 s |
| weapons meet the shields | by 6.66 s (next charge, see [shields](shields.md)) |

Interrupting a decloak 2 s in gives a 2 s climb back to fully cloaked, not 5 s.

## Why

Shields going down at once at the start is noted in the code as the original's behaviour, with its delay applying to the cloaking itself. The one-second delay after reappearing is a compatibility need. The reason the original made it is unknown.

> [!NOTE]
> Older comments in `include/openbc/ship_state.h` and `bc_cloak_shields_active` describe a window where shields stay up for a second as a cloak starts. The code does the opposite: they go off at once.

## Evidence

- Tests: [`test_cloak_shield_delay.c`](../../../tests/test_cloak_shield_delay.c) (`cloak_takes_the_shields_at_once`, `decloak_grace_window`, `a_switched_on_cloak_starts_at_the_devices_next_tick`, `a_cloak_given_up_before_it_starts_loses_no_shields`, `damage_gate_respects_the_cloak`); `server_announces_a_cloak_as_the_original_does` in [`test_system_switch.c`](../../../tests/test_system_switch.c).
- Checks: [CLOAK-08](../../validation/pages/checks/CLOAK-08.md) (shield power restored) matched in paired games and is to be renewed, as code has changed since. [CLOAK-01](../../validation/pages/checks/CLOAK-01.md) to [CLOAK-07](../../validation/pages/checks/CLOAK-07.md) are In progress. [CLOAK-04](../../validation/pages/checks/CLOAK-04.md) records a matched power exhaustion run; a destroyed device is untried. CLOAK-07's rule was read from the original and not yet compared.

## Limits and maintenance

Untried: tractor, ramming and splash against a hidden ship; joining during a fade. A newcomer sees a hidden ship the same as on the original (CLOAK-06). Next experiment: join during a transition, from each phase. Reopen on changes to the cloak functions, the shield tick or the cloak bit handling. Older reference: [cloaking system](../../game-systems/cloaking-system.md).
