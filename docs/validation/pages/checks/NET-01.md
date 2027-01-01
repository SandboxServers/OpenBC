# NET-01: How the servers pack messages into datagrams was measured on both; the rest of the check has not been.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare connect, clock sync, first reliable messages, combined traffic and idle heartbeat

**It passes when:** Measure framing, ordering, packing, acknowledgement and shipless cadence

## Proof

Packing only, measured by M0 closeout on 31 December from the tapped recordings of 73 pairs since 29 December (list build-win/shared/net01-packing-folders.tsv, script net01-packing.py; no loss, not 8 players). Server to player, original / ours: 10.4 / 10.1 datagrams a second, 569 / 549 bytes a second, 2.21 / 2.02 messages a datagram, mean 53 / 55 bytes, largest 506 / 512, busiest second median 762 / 750 and worst 3,318 / 3,178, five or more messages in 5.0 % / 1.4 % of datagrams. Not measured: connect order, clock sync, acknowledgement, idle heartbeat, cadence without a ship.

**Test or tool:** tests/test_client_transport.c
