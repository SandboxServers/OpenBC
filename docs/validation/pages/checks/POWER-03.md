# POWER-03: A newcomer sees a draining ship's batteries as its own player does. A late slider change and low engine power seen at first happen with the original server too.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join halfway through depletion, then wait for periodic power reports

**It passes when:** Compare initial host snapshot versus live charge, correction latency and owner view

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene powerjoin) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Somebody leaves and joins again while a ship drains its batteries (scene powerjoin). Version 1, pairs pj1, pj21, pj31: 14 steps matched with three originals. Version 2, pairs pj61, pj71, pj81, reads the batteries: the newcomer's figure is within 1% of the owner's own from the first reading after the join, on both servers. Two things looked like differences and are not. (1) In version 2 the other screen twice showed a slider change up to 1 s later on ours: each screen is read once a second, and those runs had their readings only 0.12 to 0.38 s apart, closer than in any original run. In tapped runs of another scene (controls) the original server passed a new slider value on after 0.28 s median and up to 2.07 s (34 changes), ours after 0.34 s and up to 0.80 s (31). (2) With both batteries empty two version 1 runs of ours gave the engines 15 instead of 41 (disruptor cannons 0, torpedoes 61). Six more originals of version 1 (pj911 to pj961): pj931 did the same in 52 of its samples. The power is worked out by the game of the ship's owner. Not measured: how long a correction takes before the first reading after the join.

**Test or tool:** tests/test_power_replication.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-engnc3-powerjoin"></a>engnc3-powerjoin | 2027-01-02 | somebody joins while a ship drains its batteries (scene powerjoin 2) | powerjoin 2 a6a565f6 | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Inconclusive | One reading differs once, not confirmed (grader asks two more runs): power Shield_Generator 125. |
| <a id="run-engnc1-powerjoin"></a>engnc1-powerjoin<br><a id="run-engnc2-powerjoin"></a>engnc2-powerjoin | 2027-01-02 | somebody joins while a ship drains its batteries (scene powerjoin 2) | powerjoin 2 a6a565f6 | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Matched | All steps as on the original. |
| <a id="run-engnb5-powerjoin"></a>engnb5-powerjoin<br><a id="run-engnb6-powerjoin"></a>engnb6-powerjoin | 2027-01-02 | somebody joins while a ship drains its batteries (scene powerjoin 2) | powerjoin 2 a6a565f6 | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Different | Beta's view of Alpha's settings differs at: power Impulse_Engines 125; power Torpedoes 125; power Disruptor_Cannons 125. The same steps show the setting a moment later. |
| <a id="run-engnb4-powerjoin"></a>engnb4-powerjoin | 2027-01-02 | somebody joins while a ship drains its batteries (scene powerjoin 2) | powerjoin 2 a6a565f6 | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Different | Beta's view of Alpha's settings differs at: power Impulse_Engines 125; power Shield_Generator 125; power Torpedoes 125. The same steps show the setting a moment later. |
| <a id="run-pj61-powerjoin"></a>pj61-powerjoin<br><a id="run-pj71-powerjoin"></a>pj71-powerjoin<br><a id="run-pj81-powerjoin"></a>pj81-powerjoin | 2026-12-31 | somebody joins while a ship drains its batteries, batteries read | powerjoin 2 a6a565f6 | original 1.1 dedicated server 81d884e1922c | ac26bb5b df67e1cccc62 | Inconclusive | The newcomer's battery figure within 1% of the owner's own from the first reading on, on both. Steps graded Different over the three pairs: a slider change seen up to a second later on ours in two of them. |
| <a id="run-pj1-powerjoin"></a>pj1-powerjoin<br><a id="run-pj21-powerjoin"></a>pj21-powerjoin<br><a id="run-pj31-powerjoin"></a>pj31-powerjoin | 2026-12-31 | somebody joins while a ship drains its batteries | powerjoin 1 e3731c22 | original 1.1 dedicated server 81d884e1922c | ac26bb5b df67e1cccc62 | Matched | All 14 steps matched; the batteries ran out after the rejoin on both. |
