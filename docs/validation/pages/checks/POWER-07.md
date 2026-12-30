# POWER-07: With the phaser banks, the tractor projectors or the shield generator under the disabled point both servers behave alike. Just above and exactly at the point are not flown.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross each disabled threshold just above, equal and below then repair through it

**It passes when:** Check child and parent combined performance, damage messages, shutdown and reactivation

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene generatordead, phasersdead, towdead) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, pilot fd340aaedc77 handed in with --new-pilot, 3 pairs each, all flown undrawn. Scene phasersdead version 2 (tags VB4 to VB6): the eight banks of a Sovereign at 71 percent; neither server's client fired, also not after repair had brought three banks over 75 percent while the button had been pressed only once, and after 82 s the banks stood at the same health on both (89.0, 86.3, 84.7 and 71.0 percent, ours within 0.4). Scene generatordead (tags VC): the target's generator at 70 percent: its shields fell to nothing and the beams left the hull at 89.8 percent on both. By the source the rule is alike: own health times the group's, under the disabled share. Version 1 of phasersdead on ours is void: the lab order could not name the group. Both scenes have since been given a version that asks for what does happen (the shield holds; the hull falls), with the same steps, and these recordings were graded by it: phasersdead 3 of 3 matched, generatordead 2 matched and 1 inconclusive (the originals themselves differ in whether the beam is on at the reading). To do: at and just above the point, tubes, tractor, engines, sensors. 30 December, scene towdead (tags VP, 3 pairs, flown undrawn): all four tractor projectors at 71 percent, then a tow of a moving ship. No tractor hit on either, and the ships moved and stood apart alike.

**Test or tool:** tests/test_power_replication.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VP1-towdead"></a>VP1-towdead<br><a id="run-VP2-towdead"></a>VP2-towdead<br><a id="run-VP3-towdead"></a>VP3-towdead | 2026-12-30 | tractor projectors under the disabled point | towdead 1 8ed2c609 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | The beam took hold on neither; the towed ship flew on alike. |
| <a id="run-VC1-generatordead"></a>VC1-generatordead<br><a id="run-VC3-generatordead"></a>VC3-generatordead | 2026-12-30 | target shield generator under the disabled point | generatordead 1 dc2b091d | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Matched | Shields fell to nothing and the hull took the beams alike. |
| <a id="run-VC2-generatordead"></a>VC2-generatordead | 2026-12-30 | target shield generator under the disabled point | generatordead 1 dc2b091d | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | One reading outside what three originals allow. |
| <a id="run-VB4-phasersdead"></a>VB4-phasersdead<br><a id="run-VB5-phasersdead"></a>VB5-phasersdead<br><a id="run-VB6-phasersdead"></a>VB6-phasersdead | 2026-12-30 | phaser banks under the disabled point | phasersdead 2 1f584194 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Matched | Neither fired, and repair brought the banks to the same health. |
