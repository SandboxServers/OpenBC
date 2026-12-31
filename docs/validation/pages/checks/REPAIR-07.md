# REPAIR-07: Slow repair of a damaged ship, its order and its gain, matches the original with drawn games.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-07

> [!NOTE]
> **Prefinal**: this check matches the original in paired games, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems

**It passes when:** Same order of repair and same gain a second on both

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene repairslow) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before bd6f8d6 the hull came before most systems in the list of repairs; nacelles could not be hurt before 6e85cbf. To do: repeat the shield scene's last minute, where ours recovered from 92.2 to 93.3 percent and the original ended at 91.4 to 92.2 farm 2026-12-29, scene repairslow 2, 3 pairs matched, parts to 1/255; undrawn only. Version 1 read health 1 s after an order, too soon on both servers. 31 December: scene repairslow 2 on main 846a6f8e, three drawn pairs (ours nd-4848200-*-repairslow flown with 846a6f8e, originals na-846a6f8-*) matched against three runs of the original; this answers the older to-do about the shield scene's last minute only as far as the scene goes (a hull alone and beside two systems, watched for a minute). Second reading (flight forensics, 31 December): the gain matches, but repairslow hurts its parts in their numbering order, so it cannot tell our old order rule from the original's; not closed. To do: scene repairagain (hit order differs, hull last; matched on bf0aa04a for REPAIR-01) in three drawn pairs on the frozen build. 31 December, the to-do done: scene repairagain on main 846a6f8e, three drawn pairs (ra-846a6f8-1 to 3), hit order different from numbering order, matched against three runs of the original.

**Finding:** checked

**Note:** Astra's review of 6683ce6

**Fixed or seen in:** 846a6f8e

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ra846-1"></a>ra846-1<br><a id="run-ra846-2"></a>ra846-2<br><a id="run-ra846-3"></a>ra846-3 | 2026-12-31 | order of repair differs from the parts numbering | repairagain 1 e7e0c72e | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-na846-rs-1"></a>na846-rs-1<br><a id="run-na846-rs-2"></a>na846-rs-2<br><a id="run-na846-rs-3"></a>na846-rs-3 | 2026-12-31 | hull alone and beside two other systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-m3c1-repairslow"></a>m3c1-repairslow<br><a id="run-m3c2-repairslow"></a>m3c2-repairslow<br><a id="run-m3c3-repairslow"></a>m3c3-repairslow | 2026-12-29 | hull alone, then beside two systems | repairslow 2 56c68ee5 | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Same parts healed at the same rate, to one step of 1/255. The first version looked 1 s after an order, too soon on both servers. |
