# NET-02: With lost, doubled and reordered packets ours does as the original. A wrap of the message numbers has not been reached.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Delay, lose, duplicate and reorder reliable sends and acknowledgements

**It passes when:** Compare retry cadence, delivery once, sequence wrap and independent client progress

## Proof

Loss only, 40 to 90 ms late each way. Our server refused what was more than 64 behind a lost message, and at 3% new ships reached it up to 16 s late (fights-world/v*; 4 of 39 over 2 s, original 0 of 42). With 512 held (ff119cc, 4491564): at 3% 1 of 60 at 2.5 s, original 0 of 62 (w*); at 10% 0 of 42, original 0 of 45 (x*). Duplicates and reordering (net02-result.md, d93e8ea4, 5 runs a server, 3 to 4 % lost, 5 % doubled, overtaking): 60 deaths none unseen on either, scores exact in 10 of 10 games each, new ship to the other game median 0.40 s against 0.36, first resend median 0.50 s against 0.52. Not done: sequence wrap Wrap: passes, waits for the pilot's proof. Each of two games sent 71,960 numbered chat lines (10 a second, 2 h) and heard all 143,920, none twice or late, on ours and original alike; nobody dropped, new ships seen afterwards. The number was not set or brought near the wrap: both servers started at a fresh connection and the traffic itself carried it past 65535, once from each game and twice towards each. One run a server, build d93e8ea4, line 20-180 ms, 3% lost, 5% twice; pilot 5a9e3b0c (chat-stream order, draft PR #585, to be proven with #545 and #548). Rule, result, grader: branch headless/net02-wrap d0919875.

**Test or tool:** tests/test_client_transport.c
