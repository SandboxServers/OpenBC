# FIRE-03: Torpedo spreads and phaser settings behave the same, tube by tube; which phaser banks fire per grouping is not compared yet.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cycle every offered weapon grouping, single fire, linked and staggered

**It passes when:** Measure selected emitters, order, reuse, timing, cycling and resource consumption

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene groupings) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 FG1-3 (groupings) on d93e8ea4: same tube order, ammunition and settings; shield within 0.3. fights-m0 LA1-3 (groupingswire, d9c16759): the same four tubes three times each on both; its phaser presses fired no beam on either.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-groupings-FG1-FIRE-03"></a>groupings-FG1-FIRE-03<br><a id="run-groupings-FG2-FIRE-03"></a>groupings-FG2-FIRE-03<br><a id="run-groupings-FG3-FIRE-03"></a>groupings-FG3-FIRE-03 | 2027-01-01 | torpedo spreads 1, 2, 4 and phaser settings | groupings 1 98a4894d | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | same tube order and ammunition, same phaser settings; the other ship's shield within 0.3 |
