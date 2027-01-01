# ORD-06: Read from the code only: ours stops homing when the target dies and the original does not. Not tried in a game.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Target cloaks, dies, respawns, exits set or leaves before impact

**It passes when:** Compare guidance loss, ballistic continuation, lifetime, removal and attribution

## Proof

Read side by side, not measured in game. Cloaked target: both steer for where it was last seen, with no lead (Torpedo.cpp SteerTowardTarget). Dead target: the original goes on homing while the exploding ship is still in the game, ours flies straight on from the moment of death; left, as it would matter only for a third ship behind the wreck. A respawned ship is not homed on by either. To do: all of it in game, leaving the set 31 December, combat damage, scene tracks 1, three flights a server (farm combat-tracks/trkc*), with a pilot newer than the references', so not table evidence. Cloak with torpedoes on the way: the same, 3 of 3. Scene wreckpast 1, three a server (combat-tracks/wrkb*): nine salvos a server arrive after the target's death and the third ship behind is unharmed on both (target at rest, so homing on a moving wreck is not told apart).

**Test or tool:** tests/test_held_weapons.c
