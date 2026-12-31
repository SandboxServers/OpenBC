# CLOAK-06: A newcomer sees a hidden ship, and one that is just hiding or appearing, the same as on the original. Targeting it is not tried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join during fade, fully hidden and appearing

**It passes when:** Compare visibility, targeting, gear, health and correction after first full cycle

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene cloakjoin) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Somebody joins while it is fully hidden: the newcomer sees the same cloak state, gear and health, also after the decloak, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). Farm 2026-12-31, scene cloakjoin, three pairs (cj21, cj31, cj41): somebody joins about 2.4 s after the cloak order, inside the 5 s fade. While the ship hides, the newcomer's first reading is mid-fade on both servers; while it appears, the newcomer shows it visible at once, on both. That first reading is not compared by the scene's rules (they see each step's end, 15 s later): it was compared by hand from the newcomer's recorded gear rows, and about 2.4 s after the order it is 1100 while hiding and 0000 while appearing in all six flights. Both then follow a full cycle. Matched in 16 steps with three originals. To do: targeting by the newcomer.

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-cj21-cloakjoin"></a>cj21-cloakjoin<br><a id="run-cj31-cloakjoin"></a>cj31-cloakjoin<br><a id="run-cj41-cloakjoin"></a>cj41-cloakjoin | 2026-12-31 | somebody joins while the ship hides, and again while it appears | cloakjoin 1 bf81f57e | original 1.1 dedicated server 81d884e1922c | ac26bb5b df67e1cccc62 | Matched | All 16 steps matched: the newcomer reads the fading ship as the original newcomer does. |
| <a id="run-cn1-cloaks"></a>cn1-cloaks<br><a id="run-cn2-cloaks"></a>cn2-cloaks<br><a id="run-cn3-cloaks"></a>cn3-cloaks | 2026-12-28 | somebody joins while it is fully hidden | cloaks 3 853399bb | original 1.1 dedicated server 81d884e1922c | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The newcomer sees the same cloak state, gear and health, also after the decloak |
