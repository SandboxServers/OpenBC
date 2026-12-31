# REPAIR-07: Slow repair gains health as on the original. The order of repair when one hit hurts several parts is not yet shown.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems

**It passes when:** Same order of repair and same gain a second on both

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 17 runs listed here (scene repairslow) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before bd6f8d6 the hull came before most systems in the list of repairs; nacelles could not be hurt before 6e85cbf. To do: repeat the shield scene's last minute, where ours recovered from 92.2 to 93.3 percent and the original ended at 91.4 to 92.2 farm 2026-12-29, scene repairslow 2, 3 pairs matched, parts to 1/255; undrawn only. Version 1 read health 1 s after an order, too soon on both servers. 31 December: scene repairslow 2 on main 846a6f8e, three drawn pairs (ours nd-4848200-*-repairslow flown with 846a6f8e, originals na-846a6f8-*) matched against three runs of the original; this answers the older to-do about the shield scene's last minute only as far as the scene goes (a hull alone and beside two systems, watched for a minute). Second reading (flight forensics, 31 December): the gain matches, but repairslow hurts its parts in their numbering order, so it cannot tell our old order rule from the original's; not closed. To do: scene repairagain (hit order differs, hull last; matched on bf0aa04a for REPAIR-01) in three drawn pairs on the frozen build. 31 December, the to-do done: scene repairagain on main 846a6f8e, three drawn pairs (ra-846a6f8-1 to 3), hit order different from numbering order, matched against three runs of the original. Second reading (flight forensics, 31 December): does not stand. repairagain adds one part at a time, so old and new order rules give the same list, and no crew frees in it. To do: scene repairs 6 (one hit, more parts than crews, watched until a crew frees), three drawn pairs. 31 December, scene repairs 9 on main 846a6f8e: the order of repair read right in the pairs looked at (the hull waits while parts heal), but six of eight pairs (rg-846a6f8-2, 3, rh-846a6f8-1, 2, 3, 5) differ in the health of two parts after the second phaser burst, ours lower by about 3 to 6 points; cause unknown (damage or repair), so the order is not closed. Combat damage's reading of rg-1 to 3 and rh-1 to 5 (31 December, from alpha.tsv; not re-read by us): the difference is the moment of reading, not the damage. The step ends with the phasers still on and the two parts still falling, the value stepping once a second, ours 0.1 s out of phase; lowest values after the fire stops are part 11 67.06 to 67.84 (originals) against 67.06 to 69.02 (ours), part 22 38.43 to 40.00 against 38.82 to 41.96, and the repair gain after is the same. The rows stay as the comparison judged them; a new scene version must not be read while parts are still falling.

**Finding:** fixed

**Note:** Astra's review of 6683ce6

**Fixed or seen in:** bd6f8d6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rg-846a6f8-2"></a>rg-846a6f8-2<br><a id="run-rg-846a6f8-3"></a>rg-846a6f8-3<br><a id="run-rh-846a6f8-1"></a>rh-846a6f8-1<br><a id="run-rh-846a6f8-2"></a>rh-846a6f8-2<br><a id="run-rh-846a6f8-3"></a>rh-846a6f8-3<br><a id="run-rh-846a6f8-5"></a>rh-846a6f8-5 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Different | Different: after the second phaser burst (beta fire primary 1) ours has system 11 at 73.33 and 22 at 50.59 against 76.08 to 79.61 and 55.69; confirmed by further runs of ours |
| <a id="run-rh-846a6f8-4"></a>rh-846a6f8-4 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | inconclusive by the comparison (four runs of the original) |
| <a id="run-rg-846a6f8-1"></a>rg-846a6f8-1 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | could not be compared: the burst of ours missed |
| <a id="run-ra846-1"></a>ra846-1<br><a id="run-ra846-2"></a>ra846-2<br><a id="run-ra846-3"></a>ra846-3 | 2026-12-31 | order of repair differs from the parts numbering | repairagain 1 e7e0c72e | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-na846-rs-1"></a>na846-rs-1<br><a id="run-na846-rs-2"></a>na846-rs-2<br><a id="run-na846-rs-3"></a>na846-rs-3 | 2026-12-31 | hull alone and beside two other systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-m3c1-repairslow"></a>m3c1-repairslow<br><a id="run-m3c2-repairslow"></a>m3c2-repairslow<br><a id="run-m3c3-repairslow"></a>m3c3-repairslow | 2026-12-29 | hull alone, then beside two systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Same parts healed at the same rate, to one step of 1/255. The first version looked 1 s after an order, too soon on both servers. |
