# POWER-07: With the phaser banks or the shield generator under the disabled point both servers behave alike: no fire, the same repair, the same hull damage. Just above and exactly at the point are not flown.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Cross each disabled threshold just above, equal and below then repair through it

**It passes when:** Check child and parent combined performance, damage messages, shutdown and reactivation

## Proof

30 December, pilot fd340aaedc77 handed in with --new-pilot, 3 pairs each, all flown undrawn. Scene phasersdead version 2 (tags VB4 to VB6): the eight banks of a Sovereign at 71 percent; neither server's client fired, also not after repair had brought three banks over 75 percent while the button had been pressed only once, and after 82 s the banks stood at the same health on both (89.0, 86.3, 84.7 and 71.0 percent, ours within 0.4). Scene generatordead (tags VC): the target's generator at 70 percent: its shields fell to nothing and the beams left the hull at 89.8 percent on both. By the source the rule is alike: own health times the group's, under the disabled share. Version 1 of phasersdead on ours is void: the lab order could not name the group. Both scenes have since been given a version that asks for what does happen (the shield holds; the hull falls), with the same steps, and these recordings were graded by it: phasersdead 3 of 3 matched, generatordead 2 matched and 1 inconclusive (the originals themselves differ in whether the beam is on at the reading). To do: at and just above the point, tubes, tractor, engines, sensors.

**Test or tool:** tests/test_power_replication.c
