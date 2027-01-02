# Pilot proofs

A run counts only if the pilot that flew it has been shown to leave the original as it was (`tools/pilot_proof.py`).
What lets a run count is the pilot's digest, not the `--new-pilot` flag. A new reference pilot gets its proof here.

| Pilot | Proven against | When | Runs |
|---|---|---|---|
| fd340aaedc77 | 2c7f5ce82c46 | 30 December | repairs 12 + 12, controls and beam 3 + 3 |
| 08a52318d478 | fd340aaedc77 | 2 January | controls and beam, 12 + 12 each, undrawn (tags qn, qf) |
| c27bac03724a | fd340aaedc77 | 2 January | the same (qo) |
| 8b4b18e401a9 | fd340aaedc77 | 2 January | the same (qm) |
| 347f5f79d2a5 | fd340aaedc77 | 2 January | the same (ra) |
| 2422efa5d481 | fd340aaedc77 | 2 January | the same (rb) |
| 734562615f8c | fd340aaedc77 | 2 January | the same (rc) |
| 2c7f5ce82c46 | fd340aaedc77 | 2 January | the same (qg as the old side) |

Second reading of the three of 2 January (evidence engineering): output read, and the pilot digest of all 96 runs
checked against the tags.

## What a proof of this size cannot see

In the tool's words: a value's share going from 0% to 50%, from 10% to 69% or from 50% to 100% is found four times in
five; **a smaller change passes unseen**. The new pilots also showed shield figures a few points off the old side's
values after `fire primary 1` and `fire secondary 1`, which the rule counts by shares. Only the scenes controls and beam
were flown, on one machine.

## The tool's output, 2 January

```
== qn vs qf, controls
counts: 12 12
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 85.88 (2), 87.97, 89.8 (2) in 5 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 15 'fire primary 1', beta sees Beta's shield 1: 87.84, 89.93 in 2 of 12 new; old: 83.92, 85.88 (9), 86.0, 87.97
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.37 (2), 32.16 (3) in 5 of 12 new; old: 31.49 (3), 31.76 (3), 31.89 (4), 32.28 (2)
never on the old side: step 18 'fire secondary 1', beta sees Beta's shield 1: 31.49, 31.89 in 2 of 12 new; old: 31.37, 31.76 (9), 32.16 (2)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 0.9732, 4 readings with a value the old side never showed
MATCHED: pilot proof by shares
== qn vs qf, beam
counts: 12 12
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
== qo vs qf, controls
counts: 12 12
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 85.88 (5), 86.4 in 6 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 15 'fire primary 1', beta sees Beta's shield 1: 87.84, 87.9 in 2 of 12 new; old: 83.92, 85.88 (9), 86.0, 87.97
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.37 (2), 32.16 (4) in 6 of 12 new; old: 31.49 (3), 31.76 (3), 31.89 (4), 32.28 (2)
never on the old side: step 18 'fire secondary 1', beta sees Beta's shield 1: 31.49 (2), 31.89 in 3 of 12 new; old: 31.37, 31.76 (9), 32.16 (2)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 4 readings with a value the old side never showed
MATCHED: pilot proof by shares
== qo vs qf, beam
counts: 12 12
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
== qm vs qf, controls
counts: 12 12
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 83.53 (2), 89.8 (2) in 4 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 15 'fire primary 1', beta sees Beta's shield 1: 83.53, 85.61 in 2 of 12 new; old: 83.92, 85.88 (9), 86.0, 87.97
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.37 (3), 32.16 in 4 of 12 new; old: 31.49 (3), 31.76 (3), 31.89 (4), 32.28 (2)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 3 readings with a value the old side never showed
MATCHED: pilot proof by shares
== qm vs qf, beam
counts: 12 12
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
```

## The four of 2 January, later

Second reading (evidence engineering): all eight comparisons run again from the recordings, the pilot of all runs
checked against the tags; each MATCHED. The values the old side never showed, by name, are below. My judgement: harmless.
They are shield readings of the ship under fire a few points from the old side's own spread (83.5 to 89.8 where it ran
83.9 to 88.0), and with 2c7f a hull or system at 99.61 percent where the old side read 99.22, one step of 1/255. That
timing of the shield's recharge at the moment of reading explains them is inferred, not shown.

```
== 347f5f79d2a5, controls (ra against qf)
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 89.8 in 1 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.37 in 1 of 12 new; old: 31.49 (3), 31.76 (3), 31.89 (4), 32.28 (2)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 2 readings with a value the old side never showed
MATCHED: pilot proof by shares
== 347f5f79d2a5, beam (ra against qf)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
== 2422efa5d481, controls (rb against qf)
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 85.61, 87.57, 89.8 in 3 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 15 'fire primary 1', beta sees Beta's shield 1: 85.49, 86.27 in 2 of 12 new; old: 83.92, 85.88 (9), 86.0, 87.97
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 2 readings with a value the old side never showed
MATCHED: pilot proof by shares
== 2422efa5d481, beam (rb against qf)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
== 734562615f8c, controls (rc against qf)
never on the old side: step 15 'fire primary 1', alpha sees Beta's shield 1: 83.53 in 1 of 12 new; old: 83.92 (2), 86.0 (9), 87.84
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.37 in 1 of 12 new; old: 31.49 (3), 31.76 (3), 31.89 (4), 32.28 (2)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 2 readings with a value the old side never showed
MATCHED: pilot proof by shares
== 734562615f8c, beam (rc against qf)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
== fd340aaedc77-vs-2c7f5ce82c46, controls (qf against qg)
never on the old side: step 15 'fire primary 1', beta sees Beta's shield 1: 87.97 in 1 of 12 new; old: 83.92, 85.88 (9), 86.0 (2)
never on the old side: step 18 'fire secondary 1', alpha sees Beta's shield 1: 31.49 (3), 32.28 (2) in 5 of 12 new; old: 31.76 (5), 31.89 (5), 32.16 (2)
never on the old side: step 18 'fire secondary 1', beta sees Beta's hull: 99.61 in 1 of 12 new; old: 99.22 (12)
never on the old side: step 18 'fire secondary 1', beta sees Beta's shield 1: 31.37 in 1 of 12 new; old: 31.76 (10), 32.16 (2)
never on the old side: step 18 'fire secondary 1', beta sees Beta's system 0: 99.61 in 1 of 12 new; old: 99.22 (12)
never on the old side: step 18 'fire secondary 1', beta sees Beta's system 1: 99.61 (2) in 2 of 12 new; old: 99.22 (12)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 6 readings with a value the old side never showed
MATCHED: pilot proof by shares
== fd340aaedc77-vs-2c7f5ce82c46, beam (qf against qg)
what these numbers find four times in five, a value's share going from 0% to 50%, from 10% to 69%, from 50% to 100%; a smaller change passes unseen
12 new runs against 12, family p 1.0000, 0 readings with a value the old side never showed
MATCHED: pilot proof by shares
```
