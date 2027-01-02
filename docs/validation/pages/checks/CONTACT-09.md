# CONTACT-09: Flying into the starbase at full speed does it no damage on either server; slow speed is not tried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Ram the starbase of Mission5 with collisions on, at low and high speed

**It passes when:** The player's ship is hurt and credited to nobody, the starbase loses nothing

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene baseram) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 KB1-3 (baseram) on d9c16759, undrawn: starbase unchanged, same score.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-baseram-VJ1-CONTACT-09"></a>baseram-VJ1-CONTACT-09<br><a id="run-baseram-VJ2-CONTACT-09"></a>baseram-VJ2-CONTACT-09<br><a id="run-baseram-VJ3-CONTACT-09"></a>baseram-VJ3-CONTACT-09 | 2027-01-02 | ram the Starbase, screening | baseram 2 16303da7 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | shield lost 17, 14 and 18 points ours, 12, 24 and 19 original, on whichever face the Starbase's place of that launch turns to the ship |
| <a id="run-baseram-KB1-CONTACT-09"></a>baseram-KB1-CONTACT-09<br><a id="run-baseram-KB2-CONTACT-09"></a>baseram-KB2-CONTACT-09<br><a id="run-baseram-KB3-CONTACT-09"></a>baseram-KB3-CONTACT-09 | 2027-01-01 | full speed | baseram 2 16303da7 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | the starbase takes no damage and does not move on either; the rammer dies with the same score on both; where it ends up differs with the starbase's place, which is the game's chance |
