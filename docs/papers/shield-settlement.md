# How much damage reaches the hull

A weak shield facing lets part of a weapon hit through before the facing is empty, and a nearly empty one lets
all of it through.

For a player: the shield figure on the screen is not a second hull bar. Below full strength by enough, some of
every hit leaks, and below a tenth the facing stops nothing.

Read at commit `b1a00877`. The code and tests named here were read, not run, for this page. Numbers and order checked against ed287389; what has changed since was read at `9abd876d`.

## Scope

This covers one weapon hit (phaser, pulse bolt or torpedo) that meets one shield facing on openbc-server with ship
data loaded. It doesn't cover collisions, blasts, burning in nebulae or suns, or which systems inside the hull are
hurt. The server does not start without ship data.

## Words and state

Each ship has six facings: front, rear, top, bottom, left and right. For each one the server holds:

| Symbol | Field | Meaning |
|---|---|---|
| `M` | the ship class's `shield_hp` | Full strength of the facing |
| `H` | `shield_hp` of the ship | Strength left now |
| `D` | `shield_drained` | Strength taken since the last charging step |
| `W` | the hit | Damage of the hit |
| `s` | `(H + D) / M` | The strength the facing is judged by |

`s` is [shield_level](../../src/shared/game/combat.c). Because it counts what was drained, a hit does not weaken the
facing for the next hit until the shields charge again.

## Who does what

| Step | Who |
|---|---|
| Asks | The shooter's game: start firing, or a torpedo or pulse launch |
| Checks and changes | The server: flight or beam, facing, shield, hull, score ledger |
| Passes on | The server relays the firing message to the other players |
| Sees | The other players get facing strengths and system conditions in later state updates |

The shooter's game does not report how much damage it did.

## The rule

The facing stops shots only if the ship's shields count as up for weapons: they were up at the last charging step
and the shield generator is not disabled ([bc_combat_apply_shot](../../src/shared/game/combat.c) through
`weapons_meet_shields`). A torpedo or beam coming in needs `s >= 0.1` to meet the shield. A shot fired from inside
the shield bubble needs `s > 0.1`, and meets the hull first if the hull is in the way.

Then [shield_weapon](../../src/shared/game/combat.c) splits the hit:

| `s` | Share that bleeds through, `b` |
|---|---:|
| below 0.10 | 1.00 |
| 0.10 up to, not including, 0.60 | `0.60 x (1 - 2 x (s - 0.10))` |
| 0.60 and more | 0 |

The bled part is `W x b`. The rest, `W x (1 - b)`, is taken from `H`. If `H` is too small, what is left over goes
through as well. So the facing stops `min(H, W x (1 - b))`, and `D` grows by the same amount.

```text
s = (H + D) / M
through = b(s) x W
stopped = min(H, W - through)
through = W - stopped
H = H - stopped
D = D + stopped
```

## Worked figures

One facing with `M = 100` and `D = 0`:

| `H` / `W` before | `s` | Bled share | Through | Stopped | `H` after |
|---|---:|---:|---:|---:|---:|
| 9 / 20 | 9% | all | 20 | 0 | 9 |
| 10 / 20 | 10% | 60% | 12 | 8 | 2 |
| 35 / 20 | 35% | 30% | 6 | 14 | 21 |
| 70 / 100 | 70% | 0 | 30 | 70 | 0 |

Now hit the third facing again before it charges. `H` is 21 and `D` is 14, so `s` is still 35%. Another 20 again
leaks 6 and stops 14, and `H` becomes 7. Without `D`, the second hit would have been judged at 21% and leaked more.

The last row shows that no bleeding does not mean nothing reaches the hull.

These figures were worked from the formula. The tests below check the shares (with other hit sizes), not these
four rows.

## What happens to the part that gets through

The path from one shot to what another player sees:

1. A phaser: the shooter's game sends a start-firing message. The server relays it and then, on its own clock,
   decides which banks fire and what each one meets ([bc_combat_phaser_hold_tick](../../src/shared/game/combat.c)).
   A torpedo: the server relays the launch, flies its own copy
   ([bc_torpedo_tick](../../src/shared/game/torpedo_tracker.c)) and decides what it meets.
2. [apply_weapon_damage](../../src/server/server_dispatch.c) calls
   [bc_combat_apply_shot](../../src/shared/game/combat.c) when the target's hull shape is known.
3. The facing is chosen from where the shot crosses the shield bubble
   ([bc_combat_strike](../../src/shared/game/combat.c)).
4. `shield_weapon` returns the part that gets through. A torpedo's damage radius shrinks by the same share.
5. The part that got through hurts the hull and the systems it reaches.
6. The server notes the damage for the score. A hit on a shield counts there with its full strength, before the
   split, so points are not the same as strength lost.
7. Other players get the result in later state updates: each facing as a share of `M` (from `H`, not from
   `H + D`), and the condition of systems. If the ship dies, they get the explosion and the score.

## Exceptions that change the result

| Case | What the code does |
|---|---|
| A ship fires more than one phaser bank that has been lit long enough, and they stop together | All but the first go past the shields to the hull ([bc_combat_release_past_shields](../../src/shared/game/combat.c)) |
| Shields lowered or cloaked | Weapons meet them or not according to the last charging step, not this instant |
| Shield generator disabled | Weapons pass, and the facings are emptied on the next update |
| Shot from inside the bubble | The hull is tried first |
| Hull shape unknown | A simpler path without the bubble ([bc_combat_apply_weapon, bc_combat_apply_torpedo](../../src/shared/game/combat.c)) |

Charging happens in steps of about two thirds of a second (`BC_SHIELD_STEP` in
[combat.h](../../include/openbc/combat.h), [bc_combat_shield_tick](../../src/shared/game/combat.c)). A step sets `D`
back to zero and adds power to `H`. So the same two hits can leak differently on either side of a step.

## Why it works this way

| Question | What can be said |
|---|---|
| Why does a weak facing leak? | Compatibility. The rule follows the original. Why its makers chose it is unknown. |
| Why is `D` kept? | So that hits between two charges are judged alike. A comment in our test says the original's pulses did that. |
| Why a tenth differs going in and out | Compatibility. |

## Evidence

Tests in [test_combat_damage.c](../../tests/test_combat_damage.c) expect:

| Test | Expects |
|---|---|
| `weak_shields_let_part_of_a_hit_through` | Shares of 100%, 60%, 30%, 12%, 0 and 0 at strengths 5%, just over 10%, 35%, 50%, 60% and full |
| `hits_between_two_charges_bleed_alike` | Two hits between steps leak alike; after a step the next leaks more |
| `a_facing_at_a_tenth_stops_shots_in_and_not_out` | 99.9, 100 and 100.1 of 1000, in and out |
| `past_the_first_bank_a_release_goes_through_the_shields` | The release exception |
| `no_shields_without_a_working_generator` | A disabled generator |
| `damage_left_over_behind_a_shield` | Left-over damage |
| `weapon_meets_the_shields_that_face_the_shooter` | The facing |

Comparison with the original:

| Check | Status | Covers |
|---|---|---|
| [SHIELD-01](../validation/pages/checks/SHIELD-01.md) | Open | |
| [SHIELD-02](../validation/pages/checks/SHIELD-02.md) | Open | |
| [SHIELD-03](../validation/pages/checks/SHIELD-03.md) | In progress | Refilling a drained side |
| [SHIELD-04](../validation/pages/checks/SHIELD-04.md) | Open | |
| [SHIELD-05](../validation/pages/checks/SHIELD-05.md) | In progress | Lowered shields |
| [SHIELD-06](../validation/pages/checks/SHIELD-06.md) | In progress | What a newcomer sees |
| [SHIELD-07](../validation/pages/checks/SHIELD-07.md) | In progress | Refilling while lowered or cloaked |
| [SHIELD-08](../validation/pages/checks/SHIELD-08.md) | In progress | A newcomer and lowered shields |

The bleed shares are confirmed by our tests against our own code. This page has found no check that states them as
matched against the original, so treat them as not yet confirmed by comparison.

## Next experiment

1. Put one facing just below, at and just above 10% and 60%, on both servers, with the same ships and power.
2. Fire one bank once, then two hits before a charging step, then the same across a step.
3. Release two or more banks together, separately from the one-bank case.
4. Record the facing strength before and after on the host and on a second player's screen, and the hull.
5. Repeat at least three pairs, and run the original against itself first
   (see [what proven means](../testing/what-proven-means.md)).

## Limits

Nothing here was flown for this page. A figure on a player's screen is rounded to one byte per facing and arrives
later than the hit, so a screen reading alone cannot confirm a boundary case.

## Keeping this right

This page is reopened by a change to `shield_weapon`, `shield_level`, `facing_holds`,
`bc_combat_shield_tick`, `bc_combat_apply_shot` or `bc_combat_release_past_shields`, or by a SHIELD check that
differs. Related: [tick order](tick-order.md), [who decides what](authority.md).
