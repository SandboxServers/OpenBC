# DAMAGE-06: No player sees blast damage on either server. Players' ships have none; the starbase's goes out as the end of the game takes every ship away. Mods' computer ships aren't tried.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Explode beside multiple ships at radius boundaries with shields up and down

**It passes when:** Compare self, ally, enemy and chained damage, falloff, attribution and second explosion

## Proof

Source and scripts: only ships made by loadspacehelper.CreateShip get splash damage (a tenth of the hull, out to twice the radius), players' ships are not made so, and the values are not in the network's copy of a ship, so only the host has them. Original server, 29 Dec: a Sovereign destroying itself 7 and 11 units from another, shields up and down, hurt it in none of 8 runs (scenes splash5 and splash7, version 3). One earlier run shot the starbase down and the host's copy of a ship near it lost 60 of 100 hull; the player's own screen stayed at 100. 30 Dec (series WA, scenes starbaseblast230, 330 and 450, shields down, three pairs each, original and ours): the game ends and takes every player's ship away when the starbase has burned down, the moment the blast goes out. Up to then no screen shows any loss at any distance, and no death is counted, though on paper the blast at 230 is enough to destroy the ship. The host's log stops at the same moment, so what the host's copy took in that last instant is not seen. Ours has no blast and looks the same. A blast that ours showed would be seen by players, so ours leaves it out. Build of series WA's runs of ours, corrected 31 December (combat damage, from the server program's own stamp): 9347e871 with uncommitted changes, built 30 December 08:57, not 48b32235 as the folder's note says. Neither has bc_server_blast, so 'ours has no blast' holds.

**Test or tool:** tests/test_combat_damage.c
