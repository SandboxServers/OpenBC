# CLOAK-03: Weapons do no harm while cloaked and fire alike after. Ours sends the shield switch more often, and one hull reading differs.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Fire each group throughout decloak, then raise shields

**It passes when:** Measure earliest legal shot, detection, shield delay and independent recharge

## Proof

Primary fire while cloaked: no shield of the target falls on either, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: firing each group throughout the decloak, raising shields after. Primary fire from the decloak on: the phasers take the same from the other ship's shield, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). To do: the other weapon groups, the earliest legal shot, raising shields after. Under fire (scene decloaks 2, rw1-decloaks to rw3-decloaks, build 03aafc5): the shields go off at the cloak and come back a second after the decloak, and the shots take the same from shields and hull in two pairs; in the third one hull reading lies between the original's. Stated difference: ours always sends the shield generator's switch (0x0A) and the original sends it in about half of its recordings, otherwise only the cloaking device's. That ours holds the shields while the owner still says cloaked is proven by the test suite only. Also differing in these runs: the departed ship's hull at the last step, 0 against 4 to 19

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | cloak and decloak while being fired at: shields and hull of the cloaker | decloaks 2 f6902396 | 03aafc5 (combat) bc10fda97e33 | Matched | The shields go off at the cloak and come back after the decloak alike, and the shots take the same from shields and hull |
| 2026-12-28 | cloak and decloak while being fired at: shields and hull of the cloaker | decloaks 2 f6902396 | 03aafc5 (combat) bc10fda97e33 | Inconclusive | Alpha's hull reads 99.61 where the original's other runs read 98.82 or 100; shields alike |
| 2026-12-28 | cloak and decloak while being fired at: shields and hull of the cloaker | decloaks 2 f6902396 | 03aafc5 (combat) bc10fda97e33 | Matched | The shields go off at the cloak and come back after the decloak alike, and the shots take the same from shields and hull |
| 2026-12-28 | primary fire from the decloak on | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The phasers take the same from the other ship's shield after the decloak |
| 2026-12-28 | primary fire from the decloak on | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The phasers take the same from the other ship's shield after the decloak |
| 2026-12-28 | primary fire from the decloak on | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The phasers take the same from the other ship's shield after the decloak |
| 2026-12-27 | primary fire while cloaked | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | No shield of the target falls on either |
| 2026-12-27 | primary fire while cloaked | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | No shield of the target falls on either |
| 2026-12-27 | primary fire while cloaked | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | No shield of the target falls on either |
