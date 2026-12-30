# END-11: Restarting works alike with a burning wreck, a dead player or one just gone. Nobody new can join the original after a round. Held beams and torpedoes across a restart are untried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-11

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Run two restarts with slot one gone, survivors, held beam, repairs and torpedo in flight

**It passes when:** Compare restart authority, retained players, score and time reset, cleanup and next playable kill

## Proof

**Undrawn, not proven the same as drawn:** 5 of the 10 runs listed here (scene nextround) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Restart with a wreck burning and a bot in flight: three pairs alike (restartwreck 1), read from the logs. Scene nextround 5, five pairs on lab nodes (nr54, nr55, nr61 to nr63): a player dead at the restart, then one leaving 4 s after the next, all graded the same. On the original none of those who left got a ship on coming back (END-17). Not tried: held beam, repairs, a torpedo in flight across the restart. Mission5: thirty-four restarts in a row, two pairs (starbaserounds 1).

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-nr54-nextround"></a>life-nr54-nextround<br><a id="run-life-nr55-nextround"></a>life-nr55-nextround<br><a id="run-life-nr61-nextround"></a>life-nr61-nextround<br><a id="run-life-nr62-nextround"></a>life-nr62-nextround<br><a id="run-life-nr63-nextround"></a>life-nr63-nextround | 2026-12-29 | nextround-dead-leaver | nextround 5 5e0488c4 | original 1.1 dedicated server 81d884e1922c | f5ecb28a 5f3c990bd373 | Matched | Three restarts, one with a player dead and one with a player who left just after: same lists, scores and ships on both |
| <a id="run-zb-restart-wreck"></a>zb-restart-wreck<br><a id="run-zc-restart-wreck"></a>zc-restart-wreck<br><a id="run-zd-restart-wreck"></a>zd-restart-wreck | 2026-12-28 | restart-wreck | restartwreck 1 a7a93cb3 | 81d884e1922c | f37154e m2m5 1255162bc8ca | Inconclusive | Restart 1.7 s after the killing shot with a bot in flight: on both servers no old ship stayed on either screen and both players had the same new numbers |
| <a id="run-ra-thirty-four-rounds"></a>ra-thirty-four-rounds<br><a id="run-rb-thirty-four-rounds"></a>rb-thirty-four-rounds | 2026-12-28 | thirty-four-rounds | starbaserounds 1 5eeacf3d | 81d884e1922c | 354de6b starbase-cloak 781b2ebddcff | Inconclusive | Thirty-four restarts: on both the last starbase is on both screens and takes damage. Ours used a number again after 32 (32 different of 35), the original never; no client minded |
