# SPAWN-06: Our own test passes: the number of a lost ship brings no other ship. Not compared with the original.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Miss a spawn, verify, request current object twice, then request a retired ID after respawn

**It passes when:** Only exact eligible object recovered, correct requester and no replacement or duplicate ship

## Proof

test_restart_authorization: the number of a lost ship brings no other. Not compared with the original

**Note:** b143b03 retired ID

**Test or tool:** tests/test_ship_init_parity.c
