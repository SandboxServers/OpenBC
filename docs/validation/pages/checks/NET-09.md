# NET-09: A player whose router changes their port mid-match is dropped by our server; the original carries on.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-09

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Change the source port of a client in the middle of a match, as a router does, and keep sending

**It passes when:** The match goes on; answers go to the new port; no second player and no ghost

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene portchange) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 PC1-3 (portchange) on d93e8ea4: original sends one packet to the old port; ours 45 s, then times the player out.

**Finding:** seen

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** d93e8ea4

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-portchange-PC1-NET-09"></a>portchange-PC1-NET-09<br><a id="run-portchange-PC2-NET-09"></a>portchange-PC2-NET-09<br><a id="run-portchange-PC3-NET-09"></a>portchange-PC3-NET-09 | 2027-01-01 | source port changes mid-match | portchange 1 1ec77753 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Different | original sends one more packet to the old port and play goes on; ours keeps sending there 45 s, removes the player and leaves a still ship on the other screen |
