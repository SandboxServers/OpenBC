# BEAM-05: A third ship in a held beam's way takes the damage, as on the original. Turning out of the arc is not tried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross a third ship or terrain through a live beam, rotate target out of arc

**It passes when:** Compare first obstructing hit, damage recipient, aim, break and visible stop

## Proof

A beam held on a Sovereign with a third one on the line (scene between 1, three pairs, next2 322a169): both servers give the damage to the ship in the way, all matched. To do: the target turned or moved out of arc during the beam

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | between 1 | between 1 31d2449e | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
| 2026-12-28 | between 1 | between 1 31d2449e | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
| 2026-12-28 | between 1 | between 1 31d2449e | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
