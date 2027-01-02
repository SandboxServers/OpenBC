# SHIELD-02 and SHIELD-05: what is still open, and when it passes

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
