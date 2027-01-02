# SPAWN-10: Not compared. Mod flights: the original sends players no StartWarp for a computer ship's warp, only EnterSet on arrival; ours sends StartWarp in story missions (read, not flown).

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-10

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** A ship that is no player's warps out and back while captains watch

**It passes when:** Compare what every captain is sent at a computer ship's warp (StartWarp and EnterSet counts, set, exit point), what each screen shows, and that no order to fire at it in warp goes on

## Proof

Modded play wf1/wf2 on the original (BC Remastered AI Deathmatch): 9 warps by computer ships, no StartWarp for them; no unmodded or story flight on the original. The rebuilt source reads as if the host announces such warps; why the flights differ is not known.

**Note:** From AUDIT-05. With BC Remastered, computer ships should follow a target through warp; ours expected not to, not shown (a mod's point, not graded here).
