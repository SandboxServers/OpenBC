# REPAIR-05: Destroyed systems are rebuilt on neither server, also when destroyed in the repair queue; the crews turn to the same others at the same times. Parts beyond repair are not flown.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Destroy queued part and attempt rebuild, repeat with irreparable or critical part

**It passes when:** Match rebuilt state, caps, cannot-complete events, removal and later damage

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene repairdead, repairkill) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, scene repairdead (tags VG, 3 pairs, flown undrawn, reference pilot): a tube, a tractor beam and a phaser bank of a Sovereign set to 0, three others damaged, then 60 s without fire. On both the three destroyed ones stayed at 0, and the others were repaired in the same order to the same health (within 0.4 percent, one reading step). Then the tube was set back to 500, and 30 s later it still read 22 percent on both while the others went on being repaired. Scene repairkill (tags VH, 3 pairs): five damaged systems, then one the crews were working on and one more destroyed. On both, the two stayed at 0, and the other three were repaired to the same health (65.9, 63.9, 44.3 percent) beginning within one second of each other, counted from each system's own damage. Both scenes graded again on 30 December by version 2, which reads the systems' health (version 1 did not read it after the change): all 6 pairs MATCHED. To do: a system that cannot be repaired, hitting a destroyed one again.

**Test or tool:** tests/test_repair_completion_events.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VH1-repairkill"></a>VH1-repairkill<br><a id="run-VH2-repairkill"></a>VH2-repairkill<br><a id="run-VH3-repairkill"></a>VH3-repairkill | 2026-12-30 | a system destroyed while it is repaired | repairkill 1 c2eac7a3 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Matched | The destroyed system stayed at 0 and the crews turned to the same others (scene version 3, systems within 0.5). |
| <a id="run-VG1-repairdead"></a>VG1-repairdead<br><a id="run-VG2-repairdead"></a>VG2-repairdead<br><a id="run-VG3-repairdead"></a>VG3-repairdead | 2026-12-30 | destroyed systems in the repair queue | repairdead 1 0f8a4136 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Matched | Destroyed systems stayed at 0 and the others were repaired alike (scene version 3, systems within 0.5). |
