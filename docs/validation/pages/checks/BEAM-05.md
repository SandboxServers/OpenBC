# BEAM-05: A ship in the way of a phaser takes the hit on both, and as much of it, since ours measures to that ship. Turning out of the arc is not tried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross a third ship or terrain through a live beam, rotate target out of arc

**It passes when:** Compare first obstructing hit, damage recipient, aim, break and visible stop

## Proof

**Undrawn, not proven the same as drawn:** 9 of the 12 runs listed here (scene inwayfar, inwaynear, inwayswap) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

A beam held on a Sovereign with a third one on the line (scene between 1, three pairs, next2 322a169): both servers give the damage to the ship in the way, all matched. To do: the target turned or moved out of arc during the beam 30 December, scenes inwaynear, inwayfar and inwayswap (tags VK to VM, 3 runs each on the original, on ours and on ours without the mend, flown undrawn): a Sovereign's phasers aimed at a ship with another in the way. Shield points lost by the ship in the way (percent, summed over facings), original, ours, ours before: within the rated distance 13.8, 14.0, 10.6; past it 9.4, 9.5, 6.6; roles changed over 19.4, 19.4, 14.8. The ship aimed at lost nothing on either. Ours had measured the distance to the ship aimed at; mended. Turning the target out of arc: see FIRE-05 (scene holdthrough, phasers held through a turn away and back, three pairs).

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VM1-inwayswap"></a>VM1-inwayswap<br><a id="run-VM2-inwayswap"></a>VM2-inwayswap<br><a id="run-VM3-inwayswap"></a>VM3-inwayswap | 2026-12-30 | target and ship in the way changed over | inwayswap 1 1a0f6d23 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | The ship in the way loses as much shield on both. |
| <a id="run-VL1-inwayfar"></a>VL1-inwayfar<br><a id="run-VL2-inwayfar"></a>VL2-inwayfar<br><a id="run-VL3-inwayfar"></a>VL3-inwayfar | 2026-12-30 | a ship in the way past the rated distance | inwayfar 1 a36c4998 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | The ship in the way loses as much shield on both. |
| <a id="run-VK1-inwaynear"></a>VK1-inwaynear<br><a id="run-VK2-inwaynear"></a>VK2-inwaynear<br><a id="run-VK3-inwaynear"></a>VK3-inwaynear | 2026-12-30 | a ship in the way inside the rated distance | inwaynear 1 b3423598 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | The ship in the way loses as much shield on both. |
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | between 1 | between 1 31d2449e | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
