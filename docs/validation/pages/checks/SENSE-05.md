# SENSE-05: Shots that just miss a hull on the original may hit it on ours; so a phaser aimed at a Bird-of-Prey's warp core hurts other systems. Open difference. Other aim points are not tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Aim hull, child system, damaged and destroyed part then switch hulls

**It passes when:** Check aim offset, legal selection, line of sight, range, actual impact and clearing stale part

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene aimcore, aimparts) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, found by the ship sweeps (scene aimparts) and repeated with the original host's own hit log (scene aimcore, tags VQ, 3 pairs, flown undrawn): a Sovereign at 15 60 0 aims at sensors, port warp engine and warp core. The aim point sent is the same. Sensor and port warp volleys hurt the same systems (hits within 0.04). Core volleys land at 0.035 0.398 0.000 on the original and at 0.102 0.663 0.001 on ours, which hurts the forward torpedo tube instead of core, sensors and cloak; hull loss 25.5/25.0/25.5 percent against 23.9/24.7/24.3. Cause: the beam passes a thin ledge of the neck by less than a cell of our measured hull grid. Of 870 line traces of the original in tests/fixtures/hull_lines.txt, 6 are met by one side only and 9 of 804 hits are over 0.2 off. The same day, 6000 lines picked to graze (400 a ship, work/hull-survey, scene givenlines, tag VT1) answered by the original's host: ours meets a hull the original misses on 1599, the other way round on 2; every ship but the shuttle. These lines were chosen to be hard. Mends tried offline on the present survey opened holes or did not reach the warp core case. To do: a finer survey and a mend graded by these lines, after the player evening. The first sweep, scene aimparts 5 (three pairs, fights-sweeps aq81 to aq83), had the same aim, fire messages and positions on both. Its versions 1 to 4 had shields up and measured nothing. Not tried: a destroyed part, range and line of sight. The same coarseness reaches torpedoes that leak through a weak shield: a few percent of what they do to other systems differs (31 December, scene shotshits: our hit point lay 0.022 off the model).

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-aq81-aimparts"></a>aq81-aimparts<br><a id="run-aq82-aimparts"></a>aq82-aimparts<br><a id="run-aq83-aimparts"></a>aq83-aimparts | 2026-12-30 | aimed phasers: sensor, warp nacelle, warp core, switch ships | aimparts 5 fa0680aa | 81d884e1922c | 22db5c8e aim parts 8ef76cdcd12e | Different | sensor and nacelle volleys damage the same systems; after aiming at the warp core the original damages the front systems again, ours stays on the nacelle |
| <a id="run-VQ1-aimcore"></a>VQ1-aimcore<br><a id="run-VQ2-aimcore"></a>VQ2-aimcore<br><a id="run-VQ3-aimcore"></a>VQ3-aimcore | 2026-12-30 | phaser aimed at a Bird of Prey warp core | aimcore 1 28d4ef35 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Different | The original hurts warp core, sensors and cloak; ours only the torpedo tube. Hull damage about the same. The grader does not compare which systems were hurt. |
