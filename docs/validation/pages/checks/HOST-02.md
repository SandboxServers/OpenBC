# HOST-02: Ports behave alike until the port is taken: ours then stops with an error, the original runs on serving nobody.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Bind default and custom port, restart immediately, repeat with port occupied

**It passes when:** Verify address, listing and clean failure without a phantom second server

## Proof

tools/stock_host.py --scene ports, three pairs (ports4 to ports6), and the default port 22101 in the defaults runs: both answer on the port they are given, not after being ended, and again when started at once (ours in 1 s, the original in 8 to 10). With the port held by another program ours ends with exit code 1; the original stays running, holds some other port and answers nothing on the one asked for. Proposed, not set: different on purpose (a fault of the original is not copied)

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 880e766

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | custom port, restart at once, port taken |  | work/m1-host, 880e766 | Different | ours exits 1 with the port taken, the original runs on unheard |
| 2026-12-28 | custom port, restart at once, port taken |  | work/m1-host, 880e766 | Different | ours exits 1 with the port taken, the original runs on unheard |
| 2026-12-28 | custom port, restart at once, port taken |  | work/m1-host, 880e766 | Different | ours exits 1 with the port taken, the original runs on unheard |
