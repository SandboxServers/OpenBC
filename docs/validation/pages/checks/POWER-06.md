# POWER-06: Players only have the sliders. In a shortage batteries run dry at the same second on both; how power is shared just after repair differs a little, not explained.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Use available presets, priorities and emergency transfers under insufficient capacity

**It passes when:** Match displaced systems, charges, kill thresholds and restoration after repair

## Proof

31 December, scene powerstarve on main 1c337a4a: six sliders at 125, core at 3000, both batteries emptied, later core back to 7000; drawn pairs issd2 to issd4 and undrawn issq9. No presets, priorities or transfers exist for a player. In every pair the batteries were empty at the same second on both and nothing was received during the shortage; the split before it was the same wherever the core gave the same power (the core differs where the repair-off switch reached only one host, which is chance). Not explained: after the core was whole again, samples show the original's ship with a little more in its battery and now and then every system served, ours only shields and disruptor cannons, on average about twice as much; each game works out its own ship's power. No rows in runs.csv: another pilot than the references'.

**Test or tool:** tests/test_power_replication.c
