# LAB-06: Joining through the game's own menus works alike on both. The host's menus and the results screen have not been recorded.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Record stock dedicated menu and clean client controls from launch to debrief

**It passes when:** Archive every reachable option, value, default and dependency. Add an ID for each unmatched branch before release

## Proof

Every option, value and default from the scripts: stock-menus.md. From a cold start through the game's own LAN browser (movies, Multiplayer, Join Game, LAN, Start Query, the game, Start, a ship, flying), three times each on the original and on ours (tools/stock_join.py, fights-20261227-join j5 to j7). The row listed is the same, 0/8 players included (j9; ours said 0/5 until the default became eight players). Not on our server: a boot by the host (HOST-12; the password and the ban list are there, HOST-11 and JOIN-13). To do: the host's menus and the debrief on a running game, in one sitting with LAB-04: sitting.md

**Test or tool:** tools/stock_controls.py
