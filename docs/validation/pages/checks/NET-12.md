# NET-12: The four repair and explosion messages have the same shape and receivers; how many copies go out is not settled.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-12

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Provoke each of the four events in 0x06 once: system added, repaired, not repairable, ship exploding

**It passes when:** Match class, event number, source, destination, extra fields, receivers and number of copies

## Proof

Packet taps of earlier flights, 49 pairs from 47 scenes: same class, source, destination, length and reliability.

**Note:** Found by the source audit of 2026-12-27
