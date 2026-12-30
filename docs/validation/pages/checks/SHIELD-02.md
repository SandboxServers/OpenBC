# SHIELD-02: Bolts into a shield until it gives way: what each shield hit lets through, and when it stops nothing, are the same on both. Area damage and adjacent facings are not tried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Apply less than, exact and excess remaining charge then hit again

**It passes when:** Compare absorbed amount, penetration, overload, breach events and adjacent faces

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene shieldleft) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, scene shieldleft (tags VO, 3 pairs, flown undrawn): a Bird-of-Prey's 110-point bolts into a shuttle's rear shield, every damage event logged by the original's host (pilot with a scoring log, --new-pilot) and by ours. In two pairs the same bolt for bolt over the first sixteen: six held, then two let 54 through, two passed whole, two let 65 and 67. In the third the original let 19 through on four bolts from the fifth, where ours had six held and two at 54. By the source and ours alike, a hit is judged by the facing's strength as of the last recharge, so this depends on where the bolts fall against that clock. To do: exact zero, area damage, the neighbouring facings.

**Test or tool:** tests/test_combat_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VO2-shieldleft"></a>VO2-shieldleft<br><a id="run-VO3-shieldleft"></a>VO3-shieldleft | 2026-12-30 | bolts into a shield until it gives way | shieldleft 1 e15f4a58 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Inconclusive | Six bolts held and then the same leaks bolt for bolt. |
| <a id="run-VO1-shieldleft"></a>VO1-shieldleft | 2026-12-30 | bolts into a shield until it gives way | shieldleft 1 e15f4a58 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Inconclusive | The original let 19 through on four bolts from the fifth; ours held six and then let 54 through twice. |
