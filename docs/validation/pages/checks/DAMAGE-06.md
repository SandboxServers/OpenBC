# DAMAGE-06: Blast damage cannot reach a player in dedicated multiplayer: players' ships have none, and the starbase's goes off only as the game ends.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-06

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Explode beside multiple ships at radius boundaries with shields up and down

**It passes when:** Compare self, ally, enemy and chained damage, falloff, attribution and second explosion

## Proof

Shown by `audit`: Out of reach in dedicated multiplayer. Players' ships have no blast damage (only ships made by loadspacehelper.CreateShip get it, a tenth of the hull out to twice the radius). Of the stock multiplayer scripts (Multiplayer/ and Systems/Multi*) only Mission5.py creates such a ship, Starbase 12, and when it is destroyed DoStarbaseDestroyedCutscene marks the game over at once, so the scoring handlers ignore whatever its blast does to the host's copies, which the next round replaces. On the original, a player's ship destroying itself 7 and 11 units from another hurt it in none of 8 runs (splash5, splash7), and in three pairs each at 230, 330 and 450 from the starbase no screen showed a loss before the game ended. Not covered: the host's copy can lose hull no screen shows, and mods' computer ships are untried. Proposed by combat damage, checked in the scripts by evidence engineering, 31 December.

Out of reach in dedicated multiplayer. Players' ships have no blast damage (only ships made by loadspacehelper.CreateShip get it, a tenth of the hull out to twice the radius). Of the stock multiplayer scripts (Multiplayer/ and Systems/Multi*) only Mission5.py creates such a ship, Starbase 12, and when it is destroyed DoStarbaseDestroyedCutscene marks the game over at once, so the scoring handlers ignore whatever its blast does to the host's copies, which the next round replaces. On the original, a player's ship destroying itself 7 and 11 units from another hurt it in none of 8 runs (splash5, splash7), and in three pairs each at 230, 330 and 450 from the starbase no screen showed a loss before the game ended. Not covered: the host's copy can lose hull no screen shows, and mods' computer ships are untried. Proposed by combat damage, checked in the scripts by evidence engineering, 31 December. Earlier: Source and scripts: only ships made by loadspacehelper.CreateShip get splash damage (a tenth of the hull, out to twice the radius), players' ships are not made so, and the values are not in the network's copy of a ship, so only the host has them. Original server, 29 Dec: a Sovereign destroying itself 7 and 11 units from another, shields up and down, hurt it in none of 8 runs (scenes splash5 and splash7, version 3). One earlier run shot the starbase down and the host's copy of a ship near it lost 60 of 100 hull; the player's own screen stayed at 100. 30 Dec (series WA, scenes starbaseblast230, 330 and 450, shields down, three pairs each, original and ours): the game ends and takes every player's ship away when the starbase has burned down, the moment the blast goes out. Up to then no screen shows any loss at any distance, and no death is counted, though on paper the blast at 230 is enough to destroy the ship. The host's log stops at the same moment, so what the host's copy took in that last instant is not seen. Ours has no blast and looks the same. A blast that ours showed would be seen by players, so ours leaves it out. Build of series WA's runs of ours, corrected 31 December (combat damage, from the server program's own stamp): 9347e871 with uncommitted changes, built 30 December 08:57, not 48b32235 as the folder's note says. Neither has bc_server_blast, so 'ours has no blast' holds.

**Test or tool:** tests/test_combat_damage.c
