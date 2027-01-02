# NET-01: Connecting looks the same on the wire; the original repeats each receipt nine times, ours sends it once.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-01

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare connect, clock sync, first reliable messages, combined traffic and idle heartbeat

**It passes when:** Measure framing, ordering, packing, acknowledgement and shipless cadence

## Proof

Packing only, measured by M0 closeout on 31 December from the tapped recordings of 73 pairs since 29 December (list build-win/shared/net01-packing-folders.tsv, script net01-packing.py; no loss, not 8 players). Server to player, original / ours: 10.4 / 10.1 datagrams a second, 569 / 549 bytes a second, 2.21 / 2.02 messages a datagram, mean 53 / 55 bytes, largest 506 / 512, busiest second median 762 / 750 and worst 3,318 / 3,178, five or more messages in 5.0 % / 1.4 % of datagrams. 2 January 2027, build 8856b4d8 against 81d884e1922c, scene netidle, three pairs, msg-rows15, rule rules/net-01.md. Connect: the same transport types, game messages and lengths in the same order in both directions, state updates aside (in one pair the original's client was slower and the shorter list is the start of the longer). Acknowledgements: all 13 of the client's reliable messages acknowledged on both in every run, ours after 2 ms, the original after 25 to 29 ms. The difference: the original repeats every acknowledgement in 9 packets (one run 9 or 10), ours sends it once and again only when the message is repeated. Still not measured: clock sync, and the quiet line: a player whose ship is lost goes on getting state updates 10 times a second on both, so no heartbeat was seen. What it costs on a bad line, from NET-06's duels at 1 and 3 % loss (build d93e8ea4, 34 runs a server, net06 and net06r): players' games send 4.0 to 4.2 % of their reliable messages again with ours against 2.4 % with the original; none stays unacknowledged on either; the longest resending 10 to 15 s against 6 to 10 s. The original's count is 9 in 33,167 of 33,189 under load, some 0.69 s apart. Named difference proposed: keep ours, awaiting the owner (question 52, DIFF-71). At 8 and 15 % loss (rule rules/net-01-loss.md before the runs, build 8856b4d8, six pairs a step, net01-loss8 and net01-loss15): no drop-out and no message left unacknowledged on either. Messages sent again: 16.5 % against 9.0 % at 8 %, 27.4 % against 17.8 % at 15 %. Longest wait for the first acknowledgement to arrive: 10.1 against 6.1 s, and 16.1 against 10.8 s (99 in 100 within 3.1 against 1.8 s, and 6.1 against 3.1 s). By the rule the advice to keep ours stands.

**Finding:** seen

**Test or tool:** tests/test_client_transport.c

**Fixed or seen in:** 8856b4d8
