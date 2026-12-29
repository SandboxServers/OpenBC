# SHIELD-06: A newcomer sees the same shield values while one side refills. A fully breached side is not tried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Late join with one face breached and another charging

**It passes when:** Compare normalized levels, quantization, switch state and full correction

## Proof

Somebody joins while a drained facing is charging, shields lowered: the newcomer sees the same facing values and switch state, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. To do: a breached face, the quantization read off the wire

**Test or tool:** tests/test_combat_damage.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | somebody joins while a drained facing is charging, shields lowered | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | somebody joins while a drained facing is charging, shields lowered | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | The newcomer sees the same facing values and switch state |
