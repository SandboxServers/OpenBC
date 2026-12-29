# FIRE-01: Tapping, holding, releasing and switching targets with the fire button behaves like the original.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-01

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Tap, hold, release, repeat start and release after switching targets

**It passes when:** Compare first and last fire, selected weapon, one stop and no lingering beam

## Proof

Tap, hold, release, a second press while held and release after changes of target (scene refire 5, three pairs, next2 322a169): all matched, and in the banks' own log the same banks start and stop within about 0.2 s. Which weapon is selected and the other two groups held across a change of target: scene stopone. The taps are not read on the screen, only in the banks' log. A lit strip at 3 of 5 charge or more fired on every press inside the arc, and one under 3 gave no beam until it reached 3, on both (same scenes). Renewed on 53602b3 (scene controls, speed 4): 3 of 3 pairs matched. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | refire 5 | refire 5 e11ffbdd | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 18 steps, 3 runs of the original |
| 2026-12-28 | refire 5 | refire 5 e11ffbdd | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 18 steps, 3 runs of the original |
| 2026-12-28 | refire 5 | refire 5 e11ffbdd | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 18 steps, 3 runs of the original |
| 2026-12-28 | refire 3 | refire 3 af684611 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 19 steps, 3 runs of the original |
| 2026-12-28 | refire 3 | refire 3 af684611 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 19 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| 2026-12-28 | refire 3 | refire 3 af684611 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 19 steps, 3 runs of the original |
| 2026-12-28 | refire 2 | refire 2 48c4d995 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 18 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| 2026-12-28 | refire 2 | refire 2 48c4d995 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 18 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| 2026-12-28 | refire 2 | refire 2 48c4d995 | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 18 steps, 3 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 15 steps, the first that differs is 'fire primary 1', 6 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| 2026-12-28 | refire 1 | refire 1 b0d99bdd | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| 2026-12-27 | primary start and release on one target | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Phasers on and off and the Sovereign shield falling, the same |
| 2026-12-27 | primary start and release on one target | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Phasers on and off and the Sovereign shield falling, the same |
| 2026-12-27 | primary start and release on one target | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Phasers on and off and the Sovereign shield falling, the same |

## What changed since

- 3e2b799 Late joiners are sent each projectile's kind as its script names it
- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 2b93227 Server browser queries are answered as by the original: the keys asked, rising numbers, parts
- 04a8af8 Relay: a state message must name a system of a ship
