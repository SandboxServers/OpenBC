# NET-02: With lost packets ours now delivers new ships as fast as the original. Duplicates and reordering are not tried.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Delay, lose, duplicate and reorder reliable sends and acknowledgements

**It passes when:** Compare retry cadence, delivery once, sequence wrap and independent client progress

## Proof

Loss only, 40 to 90 ms late each way. Our server refused what was more than 64 behind a lost message, and at 3% new ships reached it up to 16 s late (fights-world/v*; 4 of 39 over 2 s, original 0 of 42). With 512 held (ff119cc, 4491564): at 3% 1 of 60 at 2.5 s, original 0 of 62 (w*); at 10% 0 of 42, original 0 of 45 (x*). Not done: duplicates, reordering, retry cadence, sequence wrap

**Test or tool:** tests/test_client_transport.c
