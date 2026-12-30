# NET-12: Not tested: the four kinds of repair event, each with its own sender and timing.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-12

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Provoke each of the four events in 0x06 once: system added, repaired, not repairable, ship exploding

**It passes when:** Match class, event number, source, destination, extra fields, receivers and number of copies

## Proof

One row covers four layouts with different senders and moments

**Note:** Found by the source audit of 2026-12-27
