# CONTACT-02: Slow rear-end rams and full-speed glancing hits end alike; full-speed head-on hits vary on the original too.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Head-on, glancing, rear-end and unequal masses at low and high relative speed

**It passes when:** Measure each hull, local parts, shields, impulse, rotation and credited cause

## Proof

**Undrawn, not proven the same as drawn:** 12 of the 15 runs listed here (scene ram, ramglance, ramhead) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 KC1-3 (ramhead) and KD1-3 (ramglance) on d9c16759, undrawn: glancing 3 of 3 matched; head-on 1 matched, 2 inconclusive. Earlier runs as recorded.

**Note:** Scene ram, a small known remainder: Alpha ends about 0.02 short of the original's. Counted over recorded runs at 1x: original y 10.064 mean (302 runs), ours 10.046 (121 older builds) and 10.041 (17 with 5ba0f88); sped up 10.064 (233) against 10.020 (189 older). Where it ends goes with the hull reading alone: at 94.12 original 10.055, ours 10.043-10.052; at 94.51 10.117 against 10.103-10.125. Ours reads the lighter hit (94.51 or more) less often, so the client hits a little harder; in the four tapped pairs the force Alpha reported was 73-84 original and 77-87 ours. No server cause found.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ramglance-VE1-CONTACT-02"></a>ramglance-VE1-CONTACT-02<br><a id="run-ramglance-VE2-CONTACT-02"></a>ramglance-VE2-CONTACT-02<br><a id="run-ramglance-VE3-CONTACT-02"></a>ramglance-VE3-CONTACT-02 | 2027-01-02 | glancing ram, screening | ramglance 1 34808bc1 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-ram-VD1-CONTACT-02"></a>ram-VD1-CONTACT-02<br><a id="run-ram-VD2-CONTACT-02"></a>ram-VD2-CONTACT-02<br><a id="run-ram-VD3-CONTACT-02"></a>ram-VD3-CONTACT-02 | 2027-01-02 | ram, screening | ram 1 dce81ae1 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | screening: to be confirmed |
| <a id="run-ramhead-KC1-CONTACT-02"></a>ramhead-KC1-CONTACT-02<br><a id="run-ramhead-KC2-CONTACT-02"></a>ramhead-KC2-CONTACT-02<br><a id="run-ramhead-KC3-CONTACT-02"></a>ramhead-KC3-CONTACT-02 | 2027-01-01 | head-on at full speed | ramhead 1 ebafe4f6 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | graded with all three originals: one matched, two inconclusive (the originals differ among themselves) |
| <a id="run-ramglance-KD1-CONTACT-02"></a>ramglance-KD1-CONTACT-02<br><a id="run-ramglance-KD2-CONTACT-02"></a>ramglance-KD2-CONTACT-02<br><a id="run-ramglance-KD3-CONTACT-02"></a>ramglance-KD3-CONTACT-02 | 2027-01-01 | glancing at full speed | ramglance 1 34808bc1 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | graded with all three originals: matched on all three |
| <a id="run-c1-ram"></a>c1-ram<br><a id="run-c2-ram"></a>c2-ram<br><a id="run-c3-ram"></a>c3-ram | 2026-12-27 | rear-end at low speed, unequal masses | ram 1 dce81ae1 | original 1.1 dedicated server | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
