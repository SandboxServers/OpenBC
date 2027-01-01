# BEAM-03: A held phaser does damage in lumps and pays the rest on release, as on the original; the lumps come a little more often on ours.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hold less than one damage step, exactly one, several and fractional remainder

**It passes when:** Compare first hit, periodic damage, residual on release, shield face and hull spill

## Proof

Flights bl1 and bl2, held volleys of 7.2 s, two a side: on both servers a bank pays at release what it owes since its last lump, the first meeting the shield and the rest getting past it. The original's lumps come every 0.507 s, ours every 0.500 s, so what gets past differs with the length of the hold, either way, by 2 to 3 steps of 0.39 % of hull. To do: holds shorter than one lump and exactly one, and the shield face. Open from REPAIR-07 (31 December): in pair rh-846a6f8-3 (scene repairs 9) system 22 took about 3.5 points less on ours than on the original from one phaser burst; read as the burst's length, which is not shown or tested.

**Note:** The remainder at release follows the frame rate. On both servers each bank, at release, pays what it owes since its own last lump, (release - last lump) x the lump rate; the first meets the shield, the rest go past it. The original's lumps come every 0.507 s (0.5 and a frame), ours every 0.500, so what gets past differs with the length of the hold, either way, and the hull can read 2 to 3 steps of 0.39 % apart: not a fault. Logged hits of held volleys, 7.2 s, two a side (flights bl1, bl2): release logged [61,33,27,21] v owed [63,31,25,16] and [74,61,33,21] v [75,66,34,22] ours; [49,25,9,3] v [52,28,12,6] and [99,46,34,6] v [102,50,38,10] original. At 8.1 s banks run dry and start again, so only single banks could be matched (46 v 44, 74 v 74 original).

**Test or tool:** tests/test_weapon_cadence.c
