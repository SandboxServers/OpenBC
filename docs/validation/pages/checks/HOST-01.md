# HOST-01: With nothing to do and set to the same map, both servers advertise the same and stay up; ours uses far less processor, and names the mode and map in two extra fields, on purpose.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-01

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Boot stock dedicated and OpenBC with defaults, no clients and no operator input

**It passes when:** Compare advertised mission, system, clock, capacity, no phantom human, CPU and continuing service

## Proof

31 December: three pairs with no client and no operator (tools/stock_host.py --scene defaults; one of 11 min, two of 90 s), ours 7d944151 with its map set to the original's Multi3, read by flight forensics and evidence engineering: every browser field the original sends is the same at start and end (mission, map, capacity 8, no player but the host, no time or score limit, open playing) but the server's name, a setting. Ours also sends gametype and maptitle (DIFF-29, approved). Processor: the original 9 to 26 percent of one core, ours under 1. The original has no default map: its Start button stays off until the host picks one (MissionMenusShared g_iSystem 0), so the map is a setting there. Not compared: what is told to a master server (the lab runs ours without one). The pairs of 28 December, where ours advertised Multi1, are not pairs for the map.

**Test or tool:** tests/test_gamespy.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-defaults-m3-1"></a>defaults-m3-1<br><a id="run-defaults-m3-2"></a>defaults-m3-2<br><a id="run-defaults-m3-3"></a>defaults-m3-3 | 2026-12-31 | nothing set, no clients |  | original 1.1 dedicated server 81d884e1922c | 7d944151 | Matched | every browser field the original sends is the same on ours at start and end (map Multi3) but the server's name, a setting; ours adds gametype and maptitle (DIFF-29); no player but the host; processor 0.5 to 0.8 percent of a core, the original 9 to 26 |
| <a id="run-defaults1"></a>defaults1<br><a id="run-defaults2"></a>defaults2<br><a id="run-defaults3"></a>defaults3 | 2026-12-28 | nothing set, no clients |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 880e766 | Inconclusive | not a pair for the map: the original's server advertised Multi3 (the host must pick one), ours Multi1; everything else the same but the server's name |
