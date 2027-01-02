# NET-07: Ours came through four rounds of six leaving and coming back in 3 of 3; the original's server stopped answering in 3 of 3. Handles, queues, tick drift, slots and wrap are not measured.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Soak multiple rounds through wrap, long empty interval, mass reconnect and shutdown

**It passes when:** Track memory, handles, queue lengths, tick drift, slot growth, stale objects and shutdown

## Proof

net07-result.md, d93e8ea4, about 100 min a run, 3 runs a server: every wave in and out on ours, private memory level from the second empty stretch (65 to 71 MiB, under 10 % growth), clean stop 3 of 3; original server game stopped answering at a round restart (55 to 80 min). Not measured: handle count (farm read 0), queue lengths, tick drift, slot growth, sequence wrap Of rule item 4 only the private memory part is shown; handle counts were not recorded.

**Test or tool:** tests/test_client_transport.c
