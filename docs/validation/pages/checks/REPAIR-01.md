# REPAIR-01: Systems hit again while they wait or are worked on, and then the hull, are repaired in the same order and to the same health on both. Child systems and what the player sees are not tried.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Damage one system repeatedly, multiple children, parent and hull

**It passes when:** Compare queue membership, auto-add, duplicates, eligibility and UI

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene repairagain) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, scene repairagain (tags VN, 3 pairs, flown undrawn, reference pilot): six systems of a Sovereign damaged, then one waiting tube hit twice more and one being repaired once more, then the hull, and 90 s without fire. The same parts began to be repaired at the same seconds (within one) and stood at the same health at the end (within one reading step). To do: damage to a group and its children by fire, the repair list on the player's screen. Open note (31 December, controls renewal on 124a3331, read by flight forensics): after the first light damage a system under repair is back at 99.61 in the host player's 1-a-second log 3 to 4 s after the hit on ours (3 runs) and 2 to 3 s on the original (6 runs). Too coarse and too few to call; perhaps a repair start or a health update about 1 s later on ours.

**Test or tool:** tests/test_repair_completion_events.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VN1-repairagain"></a>VN1-repairagain<br><a id="run-VN2-repairagain"></a>VN2-repairagain<br><a id="run-VN3-repairagain"></a>VN3-repairagain | 2026-12-30 | waiting and worked-on systems hit again | repairagain 1 e7e0c72e | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | The same parts were repaired at the same seconds to the same health. |
