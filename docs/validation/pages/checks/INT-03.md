# INT-03: Torpedoes of a player who left counted for them and not for the newcomer, as on the original; one more proof with screens drawn is needed.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Leave with torpedoes in flight, and let another player take the seat before they hit

**It passes when:** No hit, point or kill goes to the newcomer; the torpedoes do what they do on the original

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene torpedokillseat) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs on d93e8ea4: fights-m0 IC1-3 (torpedokillseat, undrawn). The drawn pairs ID1-3 do not count: the newcomer mostly joined at or after the death.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-torpedokillseat-IC1-INT-03"></a>torpedokillseat-IC1-INT-03<br><a id="run-torpedokillseat-IC2-INT-03"></a>torpedokillseat-IC2-INT-03<br><a id="run-torpedokillseat-IC3-INT-03"></a>torpedokillseat-IC3-INT-03 | 2027-01-01 | leaver's seat taken before the torpedoes arrive | torpedokillseat 3 1b480f73 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | newcomer in 10 to 11 s before the death; the kill goes to the player who left on both; points 404 ours, 401, 401 and 382 original |
