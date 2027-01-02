# INT-03: Torpedoes of a player who left counted for them and not for the newcomer, as on the original; one more proof with screens drawn is needed.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Leave with torpedoes in flight, and let another player take the seat before they hit

**It passes when:** No hit, point or kill goes to the newcomer; the torpedoes do what they do on the original

## Proof

**Undrawn, not proven the same as drawn:** 15 of the 18 runs listed here (scene seatgalaxy, torpedofarstay, torpedokillseat) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs on d93e8ea4: fights-m0 IC1-3 (torpedokillseat, undrawn). The drawn pairs ID1-3 do not count: the newcomer mostly joined at or after the death. 2 January: at 400 units a Shuttle dies on ours and survives on the original, with the shooter staying (RC1-3, torpedofarstay) and leaving (IF, drawn): a damage difference, not one of leaving. fights-m0 RF1-3 (seatgalaxy 2, ebd431b4), undrawn, the Shuttle replaced by a Galaxy: credit alike on all six; drawn pairs queued. Rule for the drawn pairs, set 2 January 02:25 before any had landed: kill and deaths credited alike, and the points of the kill within 2 of the paired original's (the original's own spread in RF1-3 and RE3 is 207 to 209).

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-torpedokillseat-VP1-INT-03"></a>torpedokillseat-VP1-INT-03<br><a id="run-torpedokillseat-VP2-INT-03"></a>torpedokillseat-VP2-INT-03<br><a id="run-torpedokillseat-VP3-INT-03"></a>torpedokillseat-VP3-INT-03 | 2027-01-02 | leaver and newcomer, Shuttle target, screening | torpedokillseat 3 1b480f73 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | the Shuttle dies on ours and lives on the original: the known difference DIFF-67; this build is older than the change to it |
| <a id="run-torpedofarstay-VQ1-INT-03"></a>torpedofarstay-VQ1-INT-03<br><a id="run-torpedofarstay-VQ2-INT-03"></a>torpedofarstay-VQ2-INT-03<br><a id="run-torpedofarstay-VQ3-INT-03"></a>torpedofarstay-VQ3-INT-03 | 2027-01-02 | leaver stays away, Shuttle target, screening | torpedofarstay 1 116ac905 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | the known difference DIFF-67, as above |
| <a id="run-torpedokillseatfar-IF1-INT-03"></a>torpedokillseatfar-IF1-INT-03<br><a id="run-torpedokillseatfar-IF2-INT-03"></a>torpedokillseatfar-IF2-INT-03<br><a id="run-torpedokillseatfar-IF3-INT-03"></a>torpedokillseatfar-IF3-INT-03 | 2027-01-01 | leaver's seat taken, fired from 400 units, drawn | torpedokillseatfar 1 3e246a03 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Different | two pairs: the Shuttle dies on ours and lives on the original; one could not be graded |
| <a id="run-torpedokillseat-IC1-INT-03"></a>torpedokillseat-IC1-INT-03<br><a id="run-torpedokillseat-IC2-INT-03"></a>torpedokillseat-IC2-INT-03<br><a id="run-torpedokillseat-IC3-INT-03"></a>torpedokillseat-IC3-INT-03 | 2027-01-01 | leaver's seat taken before the torpedoes arrive | torpedokillseat 3 1b480f73 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | newcomer in 10 to 11 s before the death; the kill goes to the player who left on both; points 404 ours, 401, 401 and 382 original |
| <a id="run-torpedofarstay-RC1-INT-03"></a>torpedofarstay-RC1-INT-03<br><a id="run-torpedofarstay-RC2-INT-03"></a>torpedofarstay-RC2-INT-03<br><a id="run-torpedofarstay-RC3-INT-03"></a>torpedofarstay-RC3-INT-03 | 2027-01-01 | shooter stays, the control at 400 units | torpedofarstay 1 116ac905 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Different | three torpedoes destroy the Shuttle on ours and score for the shooter; on the original it lives with about 56 percent hull |
| <a id="run-seatgalaxy-RF1-INT-03"></a>seatgalaxy-RF1-INT-03<br><a id="run-seatgalaxy-RF2-INT-03"></a>seatgalaxy-RF2-INT-03<br><a id="run-seatgalaxy-RF3-INT-03"></a>seatgalaxy-RF3-INT-03 | 2027-01-01 | leaver's seat taken, Galaxy target | seatgalaxy 2 b3ce3b99 | original 1.1 dedicated server 81d884e1922c | ebd431b4 | Inconclusive | kill and points to the player who left on all six, none to the newcomer (on the list 2 to 3 s before the death); points 208 and 209 ours, 207 and 209 original; the tool does not pass the one-point spread |
