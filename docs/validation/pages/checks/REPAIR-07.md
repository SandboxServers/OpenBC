# REPAIR-07: Slow repair of a damaged ship gains health as on the original. The order of repair when one hit hurts several parts is not yet shown.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems

**It passes when:** Same order of repair and same gain a second on both

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 17 runs listed here (scene repairslow) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before bd6f8d6 the hull came before most systems in the list of repairs; nacelles could not be hurt before 6e85cbf. To do: repeat the shield scene's last minute, where ours recovered from 92.2 to 93.3 percent and the original ended at 91.4 to 92.2 farm 2026-12-29, scene repairslow 2, 3 pairs matched, parts to 1/255; undrawn only. Version 1 read health 1 s after an order, too soon on both servers. 31 December: scene repairslow 2 on main 846a6f8e, three drawn pairs (ours nd-4848200-*-repairslow flown with 846a6f8e, originals na-846a6f8-*) matched against three runs of the original; this answers the older to-do about the shield scene's last minute only as far as the scene goes (a hull alone and beside two systems, watched for a minute). Second reading (flight forensics, 31 December): the gain matches, but repairslow hurts its parts in their numbering order, so it cannot tell our old order rule from the original's; not closed. To do: scene repairagain (hit order differs, hull last; matched on bf0aa04a for REPAIR-01) in three drawn pairs on the frozen build. 31 December, the to-do done: scene repairagain on main 846a6f8e, three drawn pairs (ra-846a6f8-1 to 3), hit order different from numbering order, matched against three runs of the original. Second reading (flight forensics, 31 December): does not stand. repairagain adds one part at a time, so old and new order rules give the same list, and no crew frees in it. To do: scene repairs 6 (one hit, more parts than crews, watched until a crew frees), three drawn pairs. 31 December, scene repairs 9 on main 846a6f8e, drawn, graded with the rule that a ship's condition does not count while it is fired at (rg-846a6f8-1 to 3, rh-846a6f8-1 to 5): the hull waits while parts heal; five pairs are inconclusive; three (rh-2, 3, 5) still differ after the fire has stopped, ours having system 22 about 3.5 points higher. Combat damage (from alpha.tsv) finds the lowest values overlap, 38.43 to 40.00 on originals and 38.82 to 41.96 on ours, and the repair gain the same, and reads it as how long the burst happened to last; that is not shown. To do: a scene whose burst ends the same on both, then three pairs. Regraded the same day: scene repairs hangs on chance. The original's game sends or keeps back 'shields down' by a flag it never sets (original-defects.md), and only with it is the ship hurt; in all 16 runs of rg-1 to 3 and rh-1 to 5 the two go together (Beta's copy of Alpha; ours also server.log). Kept back in 4 of 8 original and 2 of 8 of ours. So rh-2 and rh-5 are not pairs; rh-3 stays different. The next scene switches the shield generator off by an order on the host and hurts by a counted torpedo volley.

**Finding:** fixed

**Note:** Astra's review of 6683ce6

**Fixed or seen in:** bd6f8d6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rh-846a6f8-2"></a>rh-846a6f8-2<br><a id="run-rh-846a6f8-5"></a>rh-846a6f8-5 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | not a pair: the original's game did not send shields down and its ship took no damage, ours did and was hurt; the comparison had held ours against another original |
| <a id="run-rg-846a6f8-2"></a>rg-846a6f8-2<br><a id="run-rg-846a6f8-3"></a>rg-846a6f8-3<br><a id="run-rh-846a6f8-1"></a>rh-846a6f8-1<br><a id="run-rh-846a6f8-4"></a>rh-846a6f8-4 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | nothing differs that can be judged: readings taken while the phasers fired do not count, and the rest is not enough to call it a match |
| <a id="run-rh-846a6f8-3"></a>rh-846a6f8-3 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Different | both hurt: after the fire has stopped ours has system 22 higher (40.78 against 38.43 at the low point) at every later reading, the repair gain alike; combat damage reads it as burst length, not shown |
| <a id="run-rg-846a6f8-1"></a>rg-846a6f8-1 | 2026-12-31 | one hit on several parts, phasers only | repairs 9 072e4e76 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | not a pair: ours did not send shields down and took no damage, the original did and was hurt |
| <a id="run-ra846-1"></a>ra846-1<br><a id="run-ra846-2"></a>ra846-2<br><a id="run-ra846-3"></a>ra846-3 | 2026-12-31 | order of repair differs from the parts numbering | repairagain 1 e7e0c72e | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-na846-rs-1"></a>na846-rs-1<br><a id="run-na846-rs-2"></a>na846-rs-2<br><a id="run-na846-rs-3"></a>na846-rs-3 | 2026-12-31 | hull alone and beside two other systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-m3c1-repairslow"></a>m3c1-repairslow<br><a id="run-m3c2-repairslow"></a>m3c2-repairslow<br><a id="run-m3c3-repairslow"></a>m3c3-repairslow | 2026-12-29 | hull alone, then beside two systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Same parts healed at the same rate, to one step of 1/255. The first version looked 1 s after an order, too soon on both servers. |
