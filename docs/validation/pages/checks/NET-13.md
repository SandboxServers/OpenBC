# NET-13: The two unused message types never appear in any recorded game traffic.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-13

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** Search all captures for 0x24, 0x26 and transport 6

**It passes when:** Absent in every capture, or name the sender

## Proof

Shown by `packets`: 2442 packet taps of lab flights on both servers (about 19 million packets, every message of both directions read): message types 0x24 and 0x26 and transport type 6 never appear. Text packet logs and telemetry not searched

2442 packet taps, about 19 million packets, both servers, both directions: 0x24, 0x26 and transport type 6 never.

**Note:** Found by the source audit of 2026-12-27
