# DAMAGE-06: Exploding player ships hurt nobody, on the original as on ours. Only the siege starbase's explosion does damage, as the round ends; ours does not do that.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Explode beside multiple ships at radius boundaries with shields up and down

**It passes when:** Compare self, ally, enemy and chained damage, falloff, attribution and second explosion

## Proof

Source and scripts: only ships made by loadspacehelper.CreateShip get splash damage, and multiplayer player ships are made by Multiplayer/SpeciesToShip.py, which sets none (stock, and BC Remastered). Original server, 29 Dec: a Sovereign destroying itself 7 and 11 units from another, shields up and down, hurt it in none of 8 runs (scenes splash5 and splash7, version 3, fights-combat SS1 and SS2). The starbase shot down with a ship 160 to 230 units away: in one run (SS1-splashbase) the host's copy of that ship lost 60 of 100 hull at about 10 s, the player's own screen still 100; in the others the recording ended 5 to 14 s after the hull reached zero and showed nothing, and the burning can take 15 s. No score or death changed. To do, if wanted: ours does not apply the starbase's splash

**Test or tool:** tests/test_combat_damage.c
