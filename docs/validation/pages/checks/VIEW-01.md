# VIEW-01: Ships are reported as often as by the original at every distance and each edge, out and back. Ours is less even in its timing than the original, most on Windows.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross 170, 228 and 343 in both directions at just below, equal and above

**It passes when:** For ordinary broadband compare nominal 100, 200, 500 and 1000 ms intervals and actual jitter

## Proof

Ours sent ten updates a second at every distance until 6b8203d. Now held against the original over 175 games recorded with --tap (tools/update_rates.py): median time between updates about a ship under 170, 170 to 228, 228 to 343 and over 343 units, original 99, 200, 499, 996 ms; ours 94, 201, 498, 990 ms. Edges (scene viewedges 1, build 846a6f8e, drawn, 3 pairs): a ship put at 169, 170, 171, 227, 228, 229, 342, 343, 344 and back gives the same interval on both at every step, the value at an edge depending on the side it came from. Jitter: intervals at 100 ms run 90 to 110 ms on the original, at about 360 pictures a second (r411, r421, r431) and held at 60 (s41, s42: all 1018 intervals, median 100), and 53 to 149 on ours on Windows (j41 to j43: median 95, 24% more than 17 ms off); means alike. Ours on Linux (main 25e69927, 4 test-client ships, 3 x 100 s): median 101, 5th percentile 91, 95th 102 to 107, 99th 133, 4 to 5% more than 20 ms off. Ours steps every 33 ms and Windows counts time in 15.6 ms steps. To do: decide whether ours should be as even Jitter rule, written 31 December before any run on the mended clock (world consistency; recorded as given): pool every interval between successive updates about the other ship, both viewers, 3 runs per server, times from the taps, 1.5 s settle after each step, sorted into the nominal 100, 200, 500 and 1000 ms. Ours is as even as the original when at every nominal (a) at least 99% of ours lie within the nominal +-10 ms, or +-2% where that is larger (one outlier always allowed), and (b) our median is within 2% of nominal of the originals' median. The originals measured when it was written (r4*, s4*) pass it; ours of that day (j4*) fail it.

**Finding:** fixed

**Note:** Prior c483f14 flat rate

**Test or tool:** tests/test_state_authority.c

**Issue:** 210

**Fixed or seen in:** 6b8203d

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-vw1-viewedges"></a>vw1-viewedges<br><a id="run-vw2-viewedges"></a>vw2-viewedges<br><a id="run-vw3-viewedges"></a>vw3-viewedges | 2026-12-31 | each edge from just below, at and above, out and back | viewedges 1 bbc172ab | original 1.1 dedicated server 81d884e1922c | 846a6f8e 6c9a9e88218e | Matched | update intervals per step alike (tools/update_rates.py --steps): 100, 200, 500, 1000 ms, changing at the same distance out and back; ours jitters about 35 ms either way, the original at about 360 pictures a second 3 ms |
