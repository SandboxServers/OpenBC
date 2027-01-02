# NET-09: A player whose router changes their port mid-match plays on, as on the original. Waiting for the pilot's proof.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-09

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Change the source port of a client in the middle of a match, as a router does, and keep sending

**It passes when:** The match goes on; answers go to the new port; no second player and no ghost

## Proof

**Undrawn, not proven the same as drawn:** 15 of the 18 runs listed here (scene portchange, portdead, portfight, porttwice) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 NA, NB, NC and ND 1-3 (portchange, porttwice, portfight, portdead), twelve pairs on d9c16759 with the mend of #488; undrawn, judged on seats, places, kills and scores. 2 January: fights-m0 NE1-3 (portchange, drawn) matched on all three. Second reading (evidence engineering, 2 January): NE1 to NE3 graded again, matched 3 of 3, drawn, no crash or hang; the port change shows in ours server's log (slot 2 moved). For a second or two ours still sends to the old port; the original does not. 2 January: waiting for the pilot's proof. Its runs flew pilot 2422efa5d481, never the farm's reference and with no proof found (to be proven); both servers of each pair flew the same one.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-porttwice-NB1-NET-09"></a>porttwice-NB1-NET-09<br><a id="run-porttwice-NB2-NET-09"></a>porttwice-NB2-NET-09<br><a id="run-porttwice-NB3-NET-09"></a>porttwice-NB3-NET-09 | 2027-01-01 | source port changes mid-match | porttwice 1 59ab13bc | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | changed twice: the seat moves twice, places alike, nobody removed |
| <a id="run-portfight-NC1-NET-09"></a>portfight-NC1-NET-09<br><a id="run-portfight-NC2-NET-09"></a>portfight-NC2-NET-09<br><a id="run-portfight-NC3-NET-09"></a>portfight-NC3-NET-09 | 2027-01-01 | source port changes mid-match | portfight 1 8b9308c1 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | changed, then a fight and a kill: counted on both; the points (365 to 439) take the same values on both |
| <a id="run-portdead-ND1-NET-09"></a>portdead-ND1-NET-09<br><a id="run-portdead-ND2-NET-09"></a>portdead-ND2-NET-09<br><a id="run-portdead-ND3-NET-09"></a>portdead-ND3-NET-09 | 2027-01-01 | source port changes mid-match | portdead 1 c7361013 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | changed while the player's ship was gone: they fly again, places and scores alike |
| <a id="run-portchange-PC1-NET-09"></a>portchange-PC1-NET-09<br><a id="run-portchange-PC2-NET-09"></a>portchange-PC2-NET-09<br><a id="run-portchange-PC3-NET-09"></a>portchange-PC3-NET-09 | 2027-01-01 | source port changes mid-match | portchange 1 1ec77753 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Different | original sends one more packet to the old port and play goes on; ours keeps sending there 45 s, removes the player and leaves a still ship on the other screen |
| <a id="run-portchange-NE1-NET-09"></a>portchange-NE1-NET-09<br><a id="run-portchange-NE2-NET-09"></a>portchange-NE2-NET-09<br><a id="run-portchange-NE3-NET-09"></a>portchange-NE3-NET-09 | 2027-01-01 | source port changes mid-match, drawn | portchange 1 1ec77753 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | drawn; graded with all three originals: matched on all three |
| <a id="run-portchange-NA1-NET-09"></a>portchange-NA1-NET-09<br><a id="run-portchange-NA2-NET-09"></a>portchange-NA2-NET-09<br><a id="run-portchange-NA3-NET-09"></a>portchange-NA3-NET-09 | 2027-01-01 | source port changes mid-match | portchange 1 1ec77753 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | changed once: the seat moves, both screens have the ship where the original has it (within 1 unit), nobody removed, on all three |
