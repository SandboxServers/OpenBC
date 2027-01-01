# SPAWN-05: A late joiner sees holes shot into hulls. Joining after a self-destruct gives the same list of ships and scores; looks and deaths by weapons are not compared, nor holes one by one.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join after repeated hull hits and during death

**It passes when:** Compare object before damage history, geometry, visible state and cleanup without duplicate damage

## Proof

Ours did not tell a late joiner of holes in a hull; it does now. In a game the original tells 36 holes in three runs of the scene holes, ours 32 to 35 in four counting runs; the difference is in how many shots landed before the join, not in what is kept. Not compared hole by hole. To do: that, a third smaller radius the original sent once,. Join during death, 2026-12-29, scenes joindying20 and 23, 3 pairs each on b9986ada: a ship destroys itself and a second game is listed about 4 s or 1 s later, while the wreck is still on the owner screen. On both servers the joiner never lists the wreck, lists the respawned ship and holds the same scores; tools/world_check.py finds no disagreement in 12 runs. Not tried: death by weapons, what is drawn (explosion, debris), a join that lands before the death. 31 December, build dc22653c, scene holes 3 on the Server 2022 machine (farm out-holes4, --tap), the runs in which the client reported the shields' switch: to the returning player the original sends 55 holes in 3 of 3 runs, 5 of them with no damage; ours 51 or 52 in 5 of 5, all with damage. So the 3 to 4 fewer of ours are the original's 5 holes of no damage, which ours does not send, less 1 or 2 damaging holes that ours has over the original's 50; why the original has the empty ones is not read. Both: radius 26.0 eight times, 30.0 for most (ours sends 29.98), one smaller one; median damage 38.5 and 37.5, largest 275. The drawing itself was never compared. The scene forms no hole when the shields' switch is kept back (original-defects.md), which depends on the machine: none formed on Windows 10

**Finding:** fixed

**Test or tool:** tests/test_ship_init_parity.c

**Issue:** 212

**Fixed or seen in:** 4d49f99

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-world-jg1-joindying23"></a>world-jg1-joindying23<br><a id="run-world-jg2-joindying23"></a>world-jg2-joindying23<br><a id="run-world-jg3-joindying23"></a>world-jg3-joindying23 | 2026-12-29 | joindying23 | joindying23 1 cbb65ca8 | original 1.1 dedicated server 81d884e1922c | b9986ada 8f8781d8 47aa8cd79f9d | Matched | both: the joiner is listed while the wreck is still on the owner screen, never lists the wreck, lists the new ship; same scores |
| <a id="run-world-jg1-joindying20"></a>world-jg1-joindying20<br><a id="run-world-jg2-joindying20"></a>world-jg2-joindying20<br><a id="run-world-jg3-joindying20"></a>world-jg3-joindying20 | 2026-12-29 | joindying20 | joindying20 1 7344d0b5 | original 1.1 dedicated server 81d884e1922c | b9986ada 8f8781d8 47aa8cd79f9d | Matched | both: the joiner is listed while the wreck is still on the owner screen, never lists the wreck, lists the new ship; same scores |
| <a id="run-h1-holes"></a>h1-holes<br><a id="run-h2-holes"></a>h2-holes<br><a id="run-h3-holes"></a>h3-holes | 2026-12-27 | holes | holes 1 60ac68ff | original 1.1 dedicated server 81d884e1922c | 25b408d (lifecycle) fa08adda0a88 | Inconclusive | Holes told to the joiner: original 36; ours 33 in h3, none counted in h1 and h2 |
