# POWER-05: Shields switched off, changed and switched on again behave alike, also for somebody who joins, and the regular power reports tell the same. The power demanded and the values in a newcomer's ship message are not compared.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch off at 75 percent, change allocation while off, then restore and join

**It passes when:** Compare switch state, demand, retained setting, signed spawn representation and periodic updates

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 12 runs listed here (scene recharge) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Shields switched off at 75 percent, set to 50 while off, somebody joins, switched on: switch state and settings the same on both screens, the newcomer's too; raising sets 100, in three pairs (scene recharge 4, rf1-recharge to rf3-recharge). To do: the power demanded and the periodic reports 31 December, main 846a6f8e: two tapped pairs (flown undrawn, not drawn as meant) (nbt846-2, 3) matched, and the periodic power reports of both viewers tell the same values at the same steps (tools/state_power.py); the third (nbt846-1) was inconclusive after a slow stretch of the original's server. To do still: three drawn pairs and the power demanded. 31 December, three drawn tapped pairs (ret846-1 to 3, drawn this time) matched; the regular power reports tell the same settings at the same steps (tools/state_power.py). To do still: the power demanded, and the signed values in the message that creates the ship for a newcomer.

**Test or tool:** tests/test_power_replication.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-nbt846-2"></a>nbt846-2<br><a id="run-nbt846-3"></a>nbt846-3<br><a id="run-ret846-1"></a>ret846-1<br><a id="run-ret846-2"></a>ret846-2<br><a id="run-ret846-3"></a>ret846-3 | 2026-12-31 | shields off at 75, set to 50 while off, drawn and tapped | recharge 5 aa3fcaf1 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-nbt846-1"></a>nbt846-1 | 2026-12-31 | shields off at 75, set to 50 while off, drawn and tapped | recharge 5 aa3fcaf1 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Inconclusive | newcomer shield reading seen only once on the original (a slow stretch of its server) |
| <a id="run-na846-re-1"></a>na846-re-1<br><a id="run-na846-re-2"></a>na846-re-2<br><a id="run-na846-re-3"></a>na846-re-3 | 2026-12-31 | shields off at 75, set to 50 while off | recharge 5 aa3fcaf1 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge<br><a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | shields switched off at 75 percent, set to 50 while off, somebody joins, switched on | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Switch state and settings the same on both screens, the newcomer's too; raising sets 100 |
