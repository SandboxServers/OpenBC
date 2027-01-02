# FIRE-02: Letting weapon groups go one by one and changing targets sends the same shots from the same emitters. The drawn pairs do not all grade yet: one system's damage differed in one.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Stop one target versus all while multiple weapons and targets active

**It passes when:** Preserve unaffected attempts, stop correct effects and match viewer events

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 15 runs listed here (scene stopone) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Phasers, torpedoes and cannons pressed and let go one by one, then a target change (scene stopone 2, three pairs, next2 322a169): what is fired and stopped agrees. Readings during and after fire differ by timing; in one pair our second quantum torpedo missed the hole the first had made in Beta's shield and hull (DAMAGE-05). To do: a scene that reads each weapon with nothing else flying 29 December, scene stopone 3 without a drawn screen, 6 runs a side on one machine (ours 8b51156): the set MATCHED. The scene is not proven the same undrawn, so this closes nothing; a drawn pair of it waits for the lab PC's restart. 1 January, mi1-3 (stopone 1) read by emitter: the same two phaser banks, two tubes and the start and stop orders on both. fights-m0 LB1-3 (stopone 1, drawn, d9c16759): 1 matched, 1 inconclusive, 1 to be confirmed.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-stopone-LB1-FIRE-02"></a>stopone-LB1-FIRE-02<br><a id="run-stopone-LB2-FIRE-02"></a>stopone-LB2-FIRE-02<br><a id="run-stopone-LB3-FIRE-02"></a>stopone-LB3-FIRE-02 | 2027-01-01 | weapon groups let go one by one, drawn | stopone 3 0c6d3185 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | drawn; one pair matched, one inconclusive, one to be confirmed (Beta's system 26 at 82.75 percent on ours, 76.86 or 80.0 on the original) |
| <a id="run-u1-stopone"></a>u1-stopone<br><a id="run-u2-stopone"></a>u2-stopone<br><a id="run-u3-stopone"></a>u3-stopone<br><a id="run-u4-stopone"></a>u4-stopone<br><a id="run-u5-stopone"></a>u5-stopone<br><a id="run-u6-stopone"></a>u6-stopone | 2026-12-29 | stopone 3 | stopone 3 0c6d3185 | original 1.1 dedicated server 81d884e1922c | main 8b51156 9ec11c067e46 | Inconclusive | flown without a drawn screen; the scene is not proven the same undrawn, so this closes nothing. Set verdict (6 originals, 6 ours): MATCHED, 5 runs matched, 1 inconclusive. |
| <a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | stopone 3 | stopone 3 0c6d3185 | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Inconclusive | INCONCLUSIVE: 16 steps, 3 runs of the original |
| <a id="run-mp1"></a>mp1 | 2026-12-28 | stopone 3 | stopone 3 0c6d3185 | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Different | DIFFERENT: 16 steps, the first that differs is 'wait', 3 runs of the original |
| <a id="run-mi3"></a>mi3 | 2026-12-28 | stopone 1 | stopone 1 cf3d1844 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 14 steps, the first that differs is 'fire secondary 0', 3 runs of the original |
| <a id="run-mi2"></a>mi2 | 2026-12-28 | stopone 1 | stopone 1 cf3d1844 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 14 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| <a id="run-mi1"></a>mi1 | 2026-12-28 | stopone 1 | stopone 1 cf3d1844 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 14 steps, the first that differs is 'fire secondary 1', 3 runs of the original |
