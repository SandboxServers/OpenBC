# SHIELD-02, SHIELD-05 and SHIELD-10: what is still open, and when it passes

Written on 2 January 2027 after one trial pair of each scene (`sfprobe1`, which does not count) and before any flight
that does. Our server at `2dca57e9`. The original's host writes shields and health of every system ten times a second
(`often` in the scene's limits); ours writes every hit. Undrawn flights come first and only support; a check closes on
three pairs with the screens drawn.

| Check | Scene | Reading | Passes when |
|---|---|---|---|
| 02 | shieldfine | What a phaser hit of 75 points lets through, with the rear facing at 50 to 60, 40 to 50, 30 to 40 and 10 to 20 percent | The medians 3 points of damage or less apart in each range that both servers reach with five hits or more |
| 02 | shieldfine | Hits with the facing above 60 percent | Nothing passes, on both |
| 02 | shieldfine | Hits after the facing has fallen below 10 percent | The whole hit passes and the facing takes none of it, on both |
| 02 | shieldfine | The five other facings, over the whole flight | They lose half a point or less, on both |
| 05 | shieldswitch | Hits while the generator alone is switched off, and while the alert level is 0, when the host was told of the switch | All of them reach the hull; the facing takes none, on both |
| 05 | shieldswitch | The same when the host was not told | All of them stay on the shield, on both |
| 05 | shieldswitch | Hits after the generator is back on | All of them stay on the shield, on both |

**Told or not.** A player's game may keep a switch to itself; which ones it keeps changes from one start of the game to
the next, and no server can know of it. In the trial the original's host got no message for the generator and ours
did. Every flight is therefore sorted first, by whether the host has the generator switched off (or on again) before the
next burst, read from the original host's own record of it and from our server's log, and compared only with flights of its kind. Ten pairs are flown, and up to twenty if one server has fewer than three
flights in which its host was told. A kind that only one server shows is reported and not judged.

**Changed on 2 January, before any flight that counts:** 20 seconds between the bursts instead of 3, as the attacker's
phasers were empty at the third burst of the trial on both servers and nothing was hit; and a flight is sorted by the
generator's own state, as the original's host also gets messages for other systems at a change of the alert level. A
burst without at least three hits does not count.

**Area damage** is left out of SHIELD-02: no blast reaches a player in multiplayer (DAMAGE-06).

**SHIELD-09, the cause.** In `shieldburst` the aft tube was left without a repair crew more often on ours, and on ours
that went with a second phaser leak larger than the first. `shieldfine` begins the same way, so twenty pairs answer two
questions, each with one two-sided Fisher test, a difference only under 0.01:

- In how many flights is the second leak of a phaser more than 1.5 points?
- In how many flights does the tube get less than half a point back in the 20 s after its first damage?

The tube is read from the host's record on the original and from the player's screen on ours. SHIELD-09's own result
stays as it was judged.

## Undrawn flights of 2 January 2027

**SHIELD-02, twenty pairs, all count: not passed yet, because of one range.** "Original / ours".

| Reading | Original | Ours | |
|---|---|---|---|
| Through at 50 to 60 percent, median | 4.2 | 4.1 | within 3 |
| Through at 40 to 50 percent | 12.1 | 13.1 | within 3 |
| Through at 30 to 40 percent (9 and 11 hits) | 27.8 | 16.5 | **11.3 apart** |
| Through at 10 to 20 percent | 40.5 | 41.3 | within 3 |
| Above 60 percent: most that passes | 0 | 0 | as the rule says |
| Below 10 percent: most the facing takes | 0 | 0 | as the rule says |
| The five other facings lose | 0 | 0 | as the rule says |

The range was looked into afterwards. The reader took 75 less the facing's loss for what passes, but the hits there are
the ends of a burst, smaller than 75 points, which the rule does not mean. The hull lost 7 to 20 points at them. With
hits of 68 to 82 points alone, and the hull's loss as what passes, the other ranges read 5.4 / 4.1, 12.6 / 13.1 and
41.4 / 41.3, and this one has no such hit on the original. The drawn flights are read that way; this was settled before
them and after the undrawn ones.

**SHIELD-05, ten pairs, all count: as the rule says, but only for hosts that were not told.** In none of the twenty
flights was the host told, so every hit had to stay on the shield, and did. Ten more pairs follow on other machines, as
the machine seems to matter.

The ten more pairs, all count, no exception: in 5 flights on the original and 4 on ours the host was told. There every
hit reached the hull while the generator was off, and again at alert level 0, and the facing lost nothing. In the other
5 and 6 flights every hit stayed on the shield. With the generator back on every hit stayed on the shield in all
twenty. Over both sets, 40 flights: undrawn, SHIELD-05 reads as the rule asks.

**SHIELD-05 with the screens drawn, settled before its flights:** twelve pairs, not three, as nobody can choose whether
a host is told. All twelve count and none is dropped, but for a run that crashed, stopped or answered a step with
anything else, which is flown again. The check closes if every burst reads as the table asks and both cases, told and
not told, show on both servers. If a case never shows on one of them, the check stays open and its row says so; no
more pairs are added for it. The undrawn flights support and do not close.

**SHIELD-09, the cause: no difference in either test.** Second leak over 1.5 points: 15 of 20 on the original, 10 of 20
on ours (p = 0.19). Tube gets under half a point back: none on either (the limit was badly chosen: the tube gets a
little back later even where it waited). Not asked beforehand: the tube's lowest health on the player's screen, read as
for SHIELD-09, is 95.63 on the original and 95.49 on ours (p = 0.61), and it falls to 94.9 or lower in 5 and 6 of 20
flights. The difference judged in `shieldburst` did not come back.

### SHIELD-09, the last set: the rule, before its flights

The check stays "Different" meanwhile: a rule written beforehand found the difference, and a comparison nobody had
planned does not undo it.

- Sixty pairs of scene shieldburst, undrawn, our server at `af0b9d44`, as in the first set. A run that crashed, stopped
  or answered a step with anything else does not count, and its pair is flown again until there are sixty of each.
- The reading is the same: the aft tube's lowest health on the player's own screen in the 20 s after the ship's first
  damage. One two-sided Mann-Whitney test, with the correction for ties, as for the first set.
- The set is judged alone, once, when all sixty pairs are in. It is not pooled with the earlier ones.
- **Under 0.01 "Different" stands; at 0.01 or more it comes off.** Either way this result stands, and the check's row
  shows the two earlier ones beside it.
- No set is flown after this one.

This replaces a version of a few minutes earlier (twenty pairs, judged alone and pooled with the earlier sets). Its
twenty pairs had been handed in by then, and nobody had read any of them: they are the first twenty of the sixty.

**Result, judged once on 2 January 2027 with all sixty pairs in: p = 0.0113, so "Different" comes off.**

| Set | Pairs | Original, mean | Ours, mean | Falls to 94.9 or lower | p |
|---|---|---|---|---|---|
| First, shieldburst | 20 | 96.08 | 95.41 | 1 and 8 | 0.0076 |
| Second, shieldfine, a comparison nobody had planned | 20 | 95.63 | 95.49 | 5 and 6 | 0.61 |
| **Last, shieldburst, the one that counts** | 60 | 95.79 | 95.46 | 11 and 23 | **0.0113** |

All sixty pairs count; none crashed or stopped. The result lies close to the limit, and ours is the lower one in all three
sets. So this does not show that the two are the same: a difference of about a third of a point of the tube's health
may be there. It is 7 points of 2200, and no set follows.

The reading and the test are in [aft_tube.py](../../tools/aft_tube.py): `python tools/aft_tube.py FLIGHTS TAG --pairs 60`.

**With the screens drawn, settled before any such flight:** three pairs of shieldburst, our server at `af0b9d44`, graded
like the other drawn scenes: no crash, no stop, every step answered as expected. They pass when

- the tube's lowest health lies between 94.1 and 96.5 percent in every run on both servers, which is the span of all 100
  undrawn flights on either of them, and
- what is left of the rear shield 20 s after the first damage is 3 points or less apart between the medians.

Three pairs can't show a difference of a third of a point, and no test is made of them: that question is answered by the
sixty. They show that the scene runs the same with the screens drawn.

## SHIELD-10

Written after one trial pair (`sfprobe3`) and before any flight that counts. Scene shieldpoint: a Vor'cha, whose box
sits 1.04 units ahead of its centre, is hit from behind; turned right round and hit from ahead and from the side; turned
by a quarter and hit from ahead and from above. Each player's game writes the point and the direction of every hit in
the ship's own frame. Three pairs.

| Reading | Passes when |
|---|---|
| The median point of each phaser burst, on both screens | 0.1 units or less apart between the two servers |
| The same for torpedoes | 0.3 units or less |
| The direction of each, which places the flash of the shield | 0.1 or less apart in each part |
| Shooter's screen against target's, phasers | 0.1 units or less apart in every flight |

What the source leads to expect, and the trial showed on both servers: the point is right on the unturned ship, 2.07
units off on the one turned right round and 1.47 after a quarter turn; the direction is right throughout. That is the
player's own game. A server has no part in it, and none is asked to mend it.

**Undrawn flights of 2 January 2027, three pairs, all count: as the rule asks.** The medians of every burst are 0.01
units or less apart between the two servers, phasers and torpedoes, and the directions 0.01. Shooter's and target's
screens agree on every phaser burst. On both servers the point is 2.07 units off on the ship turned right round.
