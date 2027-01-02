# SPAWN-01: Choosing a ship and two coming back together near each other give the same places, teams, numbers and sight of each other; neither server gives collision grace. Waiting for the pilot's proof.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-01

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Choose ship, cancel, reselect and simultaneously spawn nearby

**It passes when:** Compare start location, rotation, team, allocation, collision grace and observer visibility

## Proof

1 January, build c24bc48a (read from the recordings by evidence engineering with its own code), scene m2spawn: three drawn flights of each server (m2-drawn), all steps done; three undrawn before them read the same. A waiting player is listed without a ship. At every moment every screen has each ship at the same place (0 units apart), facing (within 0.8 degrees), name, kind and number, no number twice; player numbers agree; the team column ends the same on all screens and on both servers (the original's screens differ for one second on the way). Hull and shields full. Two returning at once both get in and every screen ends with the same three ships. Not shown: collision grace. The third ship was ordered to the first's spot and the lab's own pilot moved it 10 units back, on both servers in all flights ('moved over' in its log); the radii are 3.24 and 3.93. Needs a scene in which the pilot leaves it there. Cancel and reselect not flown: the ship menu sends nothing before Start (MissionMenusShared.SelectSpecies, read). 1 January, scene m2spawn version 2 (the third ship left exactly on the first), three drawn a side (wu1, wy2, wy3; read by evidence engineering): on both servers the third ship is hurt within 1 s, the screens then differ by thousands of units, and the first ship was destroyed in 2 of 3 on the original and 3 of 3 on ours. No grace on either (a ship collides from its construction; world consistency's source reading). Place, team and numbers rest on the version 1 flights above. Still missing: 'simultaneously spawn nearby' (the two that return together are placed by the game's own random draw). Beside it, a difference not mended and not yet looked at (world consistency's measurement): at that one-hit kill ours sends each bystander 33 events, the original 8. The 33 events against 8: looked into, not mended (world consistency's measurements over 244 kills, shared/results/world.md, not re-measured by evidence engineering): nobody sees or hears the extra ones (both engineer scripts for the event return at once, and the repair pane shown is the dead ship's own); ordinary kills do not differ like this; and the original has no fixed count (7 to 19 'added' and up to 9 'cannot' at other deaths in the same runs). 1 January, scene m2spawn version 4 (two players given ships one after the other at the menu, 12 units apart), three drawn, tapped pairs (wp1, ws1, wt1), rule written before flying: created 0.26 to 0.67 s apart, the pilot moved neither; every screen lists and shows all three ships, place and facing 0.00 off the owner's own, the same ship and player numbers, team column alike, hull and shields full, nothing of the old ships. Second reading by evidence engineering with its own code: holds. With this, 'simultaneously spawn nearby' is flown; cancel and reselect send nothing (read, above); collision grace is none on either (version 2, above). Beside the check, a fault of ours in the kept score (DIFF-01, JOIN-22): in wp1 and wt1 one returner's screen shows the other's kept death as 0 while the other screens show 1. That is c24bc48a's: mended since by #428 (two who come back together hear of each other's score, test two_who_come_back_together_hear_of_each_other); not re-flown on a build with the mend. 2 January: waiting for the pilot's proof. Its runs flew pilot 734562, never the farm's reference and with no proof found (to be proven); both servers of each pair flew the same one.

**Test or tool:** tests/test_ship_init_parity.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-wp1-m2spawn"></a>wp1-m2spawn<br><a id="run-ws1-m2spawn"></a>ws1-m2spawn<br><a id="run-wt1-m2spawn"></a>wt1-m2spawn | 2027-01-01 | two coming back together near each other | m2spawn 4 56cad366 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Matched | Every row of the rule passes; ids and places alike on every screen. |
