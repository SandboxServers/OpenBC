# REPAIR-02: With more damaged parts than repair crews, the same parts are repaired in the same order and at the same speed.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Damage more parts than crews, vary severity and complexity

**It passes when:** Measure concurrent slots, repair rate, first gain, order, completion and reassignment

## Proof

A Vor'cha with two repair crews, its hull, aft torpedo tube and aft tractor hurt (scene repairs 2, rh1 to rh3, tools/repair_rates.py): the same one waits and starts when a crew is free, the same two are healed, at 32 points a second shared by the two and divided by each one's complexity (2.29, 5.33 and 8 hit points a second), in three pairs. Seen on the damaged player's screen. Not tried: more than three hurt, a damaged repair system. Back from Matched on 2026-12-29: the grader of today, which reads systems from the newest recording, wants its three pairs confirmed by further runs; the measured order and rates stand 31 December, main 846a6f8e: the confirming runs do not confirm it. Scene repairs 5 destroys both aft parts, so only the hull heals on either server and nothing waits (nb846-rp-1 to 3); the scene needs damage that leaves the parts repairable.

**Test or tool:** tests/test_repair_completion_events.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-nb846-rp-1"></a>nb846-rp-1<br><a id="run-nb846-rp-2"></a>nb846-rp-2<br><a id="run-nb846-rp-3"></a>nb846-rp-3 | 2026-12-31 | two parts destroyed, one healing | repairs 5 283c5596 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | same on both, but the shots destroyed both aft parts so only the hull healed: nothing waited for a crew |
| <a id="run-na846-rp-2"></a>na846-rp-2<br><a id="run-na846-rp-3"></a>na846-rp-3 | 2026-12-31 | laptop repairs pair | repairs 5 283c5596 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | one repair pair could not be compared: the alert order was kept back on ours, and in none of three originals |
| <a id="run-na846-rp-1"></a>na846-rp-1 | 2026-12-31 | laptop repairs pair | repairs 5 283c5596 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | same on both, one hull reading seen only once on the original |
| <a id="run-rh1-repairs"></a>rh1-repairs<br><a id="run-rh2-repairs"></a>rh2-repairs<br><a id="run-rh3-repairs"></a>rh3-repairs | 2026-12-28 | repairs 2 | repairs 2 8b0397a4 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Three things hurt, two crews: the same one waits, the same two are healed, every rate 32 / 2 / complexity |
