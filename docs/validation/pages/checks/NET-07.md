# NET-07: Over long runs ours holds the same slots, queues, handles and memory after every wave; the original's server stops answering. The message number wrap is not measured.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Soak multiple rounds through wrap, long empty interval, mass reconnect and shutdown

**It passes when:** Track memory, handles, queue lengths, tick drift, slot growth, stale objects and shutdown

## Proof

net07-result.md, d93e8ea4, about 100 min a run, 3 runs a server: every wave in and out on ours, private memory level from the second empty stretch (65 to 71 MiB, under 10 % growth), clean stop 3 of 3; original server game stopped answering at a round restart (55 to 80 min). Not measured: handle count (farm read 0), queue lengths, tick drift, slot growth, sequence wrap Of rule item 4 only the private memory part is shown; handle counts were not recorded. 2 January: net07-counts-result.md (build caa37278, ours only, undrawn, three runs of 101 min, rule before reading): slots, ships, queues, torpedoes, handles and memory level after each of four waves, no tick over 33 ms; read once a minute. Left: the wrap of message numbers (NET-02). 2 January, headless/net02-wrap (d0919875): message numbers wrapped in both directions on ours and the original alike, no line lost, nobody dropped; one run a server on pilot 5a9e3b0c, not proven, so not counted. Two more pairs after the proof.

**Test or tool:** tests/test_client_transport.c
