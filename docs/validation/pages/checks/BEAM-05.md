# BEAM-05: A ship in the way of a phaser takes the hit on both, and as much of it, since ours measures to that ship. Turning out of the arc is not tried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross a third ship or terrain through a live beam, rotate target out of arc

**It passes when:** Compare first obstructing hit, damage recipient, aim, break and visible stop

## Proof

A beam held on a Sovereign with a third one on the line (scene between 1, three pairs, next2 322a169): both servers give the damage to the ship in the way, all matched. To do: the target turned or moved out of arc during the beam 30 December, scenes inwaynear, inwayfar and inwayswap (tags VK to VM, 3 runs each on the original, on ours and on ours without the mend, flown undrawn): a Sovereign's phasers aimed at a ship with another in the way. Shield points lost by the ship in the way (percent, summed over facings), original, ours, ours before: within the rated distance 13.8, 14.0, 10.6; past it 9.4, 9.5, 6.6; roles changed over 19.4, 19.4, 14.8. The ship aimed at lost nothing on either. Ours had measured the distance to the ship aimed at; mended.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | between 1 | between 1 31d2449e | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
