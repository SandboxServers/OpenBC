# CONTACT-07: A player who joins midway hits a fixed asteroid as on the original; drifting fields and spawning near a boundary are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Traverse field, spawn near boundary, join midway and hit asteroid

**It passes when:** Compare active obstacles, blocking, collision, object ownership and cleanup

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene rockjoin) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 RB1-3 (rockjoin, d9c16759), undrawn: three matched.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rockjoin-VG1-CONTACT-07"></a>rockjoin-VG1-CONTACT-07<br><a id="run-rockjoin-VG2-CONTACT-07"></a>rockjoin-VG2-CONTACT-07<br><a id="run-rockjoin-VG3-CONTACT-07"></a>rockjoin-VG3-CONTACT-07 | 2027-01-02 | asteroid on joining, screening | rockjoin 1 4835e56b | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-rockjoin-RB1-CONTACT-07"></a>rockjoin-RB1-CONTACT-07<br><a id="run-rockjoin-RB2-CONTACT-07"></a>rockjoin-RB2-CONTACT-07<br><a id="run-rockjoin-RB3-CONTACT-07"></a>rockjoin-RB3-CONTACT-07 | 2027-01-01 | join midway and hit a fixed asteroid | rockjoin 1 4835e56b | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | the newcomer's ship is destroyed against the asteroid with the same death on the score list, all three matched |
