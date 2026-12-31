# VIEW-02: Own ship, other ships and a chosen target are reported as often on both servers. A player without a ship, and one in another system, are not compared.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Compare self, target, uninvolved distant third party, shipless and separate system

**It passes when:** Measure each stream independently, base rate for self and target, slower shipless, correct exclusions

## Proof

Over the same recordings the own ship is told of at the full rate on both (original 99 ms, ours 94 ms median), and others by distance as in VIEW-01. A viewer without a ship is told nothing on ours until the next spawn, and a player's target is left out on purpose. Target measured (scene viewtarget 1, build 846a6f8e, drawn, 3 pairs): chosen and cleared twice, never fired at, 600 off: one update a second on both throughout. The shipless viewer is not measured against the original. To do: paired runs with a third player, a shipless one and another system

**Finding:** fixed

**Test or tool:** tests/test_state_authority.c

**Issue:** 210

**Fixed or seen in:** 6b8203d

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-vw1-viewtarget"></a>vw1-viewtarget<br><a id="run-vw2-viewtarget"></a>vw2-viewtarget<br><a id="run-vw3-viewtarget"></a>vw3-viewtarget | 2026-12-31 | a chosen target 600 off, never fired at | viewtarget 1 c14b4184 | original 1.1 dedicated server 81d884e1922c | 846a6f8e 6c9a9e88218e | Matched | the target stays at one update a second on both, chosen or cleared, both directions (tools/update_rates.py --steps) |
