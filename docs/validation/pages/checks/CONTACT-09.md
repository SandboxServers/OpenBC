# CONTACT-09: Not tested: from reading the original, ramming the starbase should do no damage to it.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-09

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Ram the starbase of Mission5 with collisions on, at low and high speed

**It passes when:** The player's ship is hurt and credited to nobody, the starbase loses nothing

## Proof

The report leaves the other party out, so the host refuses the one about the starbase (MultiplayerGame.cpp#L2018); the script also turns its collision damage off (Mission5.py:1448). Follows on from issue #215

**Note:** Found by the source audit of 2026-12-27
