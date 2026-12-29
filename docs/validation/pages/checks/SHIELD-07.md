# SHIELD-07: Shields now refill while lowered or cloaked, and lowered ones match the original. Battery use and cloak are not compared.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Drain two facings, then lower shields for 20 s, and repeat with a 20 s cloak, reading both batteries

**It passes when:** Compare gain of each facing while off, its rate against raised shields, which battery pays, and the level when they come up

## Proof

Before bd6f8d6 lowered shields filled from the backup battery only and cloaked ones not at all. Now as in the reference. To do: paired runs reading both batteries. A drained facing with the shields lowered for 20 s and more: it fills as with the shields raised and comes up at the same level, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. To do: two facings, the same under a cloak, both batteries read, which battery pays

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Issue:** 223

**Fixed or seen in:** bd6f8d6

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | a drained facing with the shields lowered for 20 s and more | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | a drained facing with the shields lowered for 20 s and more | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | It fills as with the shields raised and comes up at the same level |
