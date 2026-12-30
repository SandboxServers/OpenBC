# NET-13: Not searched yet: two message types that nothing appears to send or read.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-13

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Search all captures for 0x24, 0x26 and transport 6

**It passes when:** Absent in every capture, or name the sender

## Proof

Constants without sender or handler; close as absent, like TX-0x05

**Note:** Found by the source audit of 2026-12-27
