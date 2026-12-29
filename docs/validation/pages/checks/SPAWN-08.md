# SPAWN-08: A newcomer taking a just-vacated seat can be invisible to others; ours now avoids this on purpose by resting the seat and removing the wreck.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Join while a ship enters, dies or exits between snapshot and ordinary forwarding

**It passes when:** No lost or doubled object, consistent ordering of creation, state and deletion

## Proof

A newcomer who takes the seat of a player who just left, while that wreck is still on a screen, gets the same object number; that screen never lists the new ship, not even after the wreck is gone. Scene takeover: on the original 5 of 5 runs where the two overlapped (the original host does not list it either, and the newcomer's self-destruct then gives no new ship) and 4 of 4 visible where the wreck was gone first; ours 3 of 3 invisible with an overlap, and self-destruct gives a visible ship (differs, in the player's favour). takeoverlate (20 s later): visible 3 of 3 on both. The wreck stayed 5 to 16 s. Not tried: whether the unseen ship can hit others; a third watcher; a join while somebody dies or enters. Wanted difference, decided 2026-12-28: a seat rests 20 s after a player who had flown leaves it; a newcomer gets the lowest rested seat, else the one empty longest, so the seat is passed over while another is free and still given out, with the newcomer unseen, when none is (tests/test_server_door.c). One flight on ours: the newcomer, 4.8 s after the leaving, got another seat and was listed (fights-m1-seat/s1-ours). Can the unlisted ship hurt (scene takeoverfire, 8 runs each, it attacks Alpha): on ours yes, Alpha lost shields and hull in all 6 runs in which it was not listed; on the original no, Alpha was untouched in all 7 (fights-world/f*). Our server keeps the ship the original's host never takes. Not tried: whether it can kill and score, or a restart cures it On unless --keep-wrecks, a wanted difference (decided 2026-12-28): the wreck is removed once the newcomer passed the checks: seen 8 of 8 with no other free seat (fights-world/m*, without it 1 of 4). With M0's seat rule the newcomer gets another seat (16 of 16 seen, p*). See world-consistency.md

**Test or tool:** tests/test_ship_init_parity.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-world-t1-takeoverlate"></a>world-t1-takeoverlate<br><a id="run-world-t2-takeoverlate"></a>world-t2-takeoverlate<br><a id="run-world-t3-takeoverlate"></a>world-t3-takeoverlate | 2026-12-28 | takeoverlate | takeoverlate 1 ea0b09bd | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | In progress | both: listed |
| <a id="run-world-t1-takeover"></a>world-t1-takeover<br><a id="run-world-t3-takeover"></a>world-t3-takeover | 2026-12-28 | takeover | takeover 1 fa8424be | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | Inconclusive | ours: overlap, never listed; original: wreck gone first, listed. Not alike |
| <a id="run-world-t2-takeover"></a>world-t2-takeover | 2026-12-28 | takeover | takeover 1 fa8424be | original 1.1 dedicated server 81d884e1922c | 35068fb world (bin1) 0ee730a219bd | In progress | both: wreck still there when the newcomer's ship came, and it was never listed |
