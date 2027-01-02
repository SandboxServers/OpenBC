# CONTACT-08: Flying into an asteroid cloaked, unshielded or already damaged destroys the ship as on the original; other hazards and maps are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Repeat all map-specific hazards with shields down, cloaked and already damaged

**It passes when:** Identify client or host source and prevent double counting

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene rockbare, rockcloaked, rockhurt) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 NF, NG, NH 1-3 (rockcloaked, rockbare, rockhurt) on d9c16759, undrawn.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rockhurt-VI3-CONTACT-08"></a>rockhurt-VI3-CONTACT-08 | 2027-01-02 | hurt into an asteroid, screening | rockhurt 1 fcd74113 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | screening: to be confirmed |
| <a id="run-rockhurt-VI1-CONTACT-08"></a>rockhurt-VI1-CONTACT-08<br><a id="run-rockhurt-VI2-CONTACT-08"></a>rockhurt-VI2-CONTACT-08 | 2027-01-02 | hurt into an asteroid, screening | rockhurt 1 fcd74113 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-rockcloaked-VH3-CONTACT-08"></a>rockcloaked-VH3-CONTACT-08 | 2027-01-02 | cloaked into an asteroid, screening | rockcloaked 1 4314b761 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | screening: to be confirmed |
| <a id="run-rockcloaked-VH1-CONTACT-08"></a>rockcloaked-VH1-CONTACT-08<br><a id="run-rockcloaked-VH2-CONTACT-08"></a>rockcloaked-VH2-CONTACT-08 | 2027-01-02 | cloaked into an asteroid, screening | rockcloaked 1 4314b761 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-rockhurt-NH1-CONTACT-08"></a>rockhurt-NH1-CONTACT-08<br><a id="run-rockhurt-NH2-CONTACT-08"></a>rockhurt-NH2-CONTACT-08<br><a id="run-rockhurt-NH3-CONTACT-08"></a>rockhurt-NH3-CONTACT-08 | 2027-01-01 | asteroid, already damaged | rockhurt 1 fcd74113 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | destroyed, same score, all three matched |
| <a id="run-rockcloaked-NF1-CONTACT-08"></a>rockcloaked-NF1-CONTACT-08<br><a id="run-rockcloaked-NF2-CONTACT-08"></a>rockcloaked-NF2-CONTACT-08<br><a id="run-rockcloaked-NF3-CONTACT-08"></a>rockcloaked-NF3-CONTACT-08 | 2027-01-01 | asteroid, cloaked | rockcloaked 1 4314b761 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | destroyed against the rock, same score and end state, all three matched |
| <a id="run-rockbare-NG1-CONTACT-08"></a>rockbare-NG1-CONTACT-08<br><a id="run-rockbare-NG2-CONTACT-08"></a>rockbare-NG2-CONTACT-08<br><a id="run-rockbare-NG3-CONTACT-08"></a>rockbare-NG3-CONTACT-08 | 2027-01-01 | asteroid, shields unpowered | rockbare 1 8cfbf9db | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | dies at the same place and second on both; the grader finds the path differing by 17 to 19 units in the window after the death |
