# SHIELD-01, 03, 06, 08 and 09: what is still open, and when it passes

Written before the judged flights. Three pairs of each scene with the screens drawn (SHIELD-09 apart, see below), the
original and ours flown one after the other. A run counts if every step answered, no game crashed or hung and the server
ran on. `shprobe` runs are trials, undrawn, and count for nothing. Readings are the six facings, in percent, as each
player's game has them. "Medians" are of the runs on each server.

| Check | Scene | Reading | Passes when |
|---|---|---|---|
| 01 | seamlow, seamside, seamtall, seambank | The facing that falls in each volley, phasers and torpedoes | The same one on both, in every run, and no other falls by more than 1 point |
| 01 | the same | What the facing loses to phasers, and to each torpedo that hits | Medians 3 points apart or less, for a torpedo 1.5 |
| 03 | shieldhold | Both facings after a minute under weak phasers, and after a minute without | Medians 3 points apart or less; the four others lose nothing |
| 06 | shieldtwojoin | Both facings at the newcomer's first reading, against the owner's at that moment | 3 points apart or less, in every run on both servers |
| 06 | shieldtwojoin | What each facing gains from the cease-fire to the end | Medians 2 points apart or less |
| 08 | shielddead | The drained facing before and after the shields are raised with nothing to feed them, on both screens | The screens 3 points apart or less in every run; the gain in each step, medians 2 apart or less |
| 09 | shieldburst | The aft tube's lowest health in the first 20 s after the first damage | See below |

A reading in which the original's own runs differ by more than the limit is not judged, and the result says so.

**SHIELD-09** asks whether the difference found on 30 December (ours 95.3, the original 95.9 on average) is still there
now that shots meet the hull where the model has it. First 20 pairs undrawn, each run one value, compared once by a
two-sided Mann-Whitney test. Under 0.01 the difference stands. Otherwise it is no longer shown, which is not the same as
shown to be gone: then the means and their spread are given, and drawn pairs decide whether the check can close. No more
pairs are added because of what the first 20 say.

Not flown here: SHIELD-02, 05, 07 and 10.

Trigger time: the trials held it for 2.0 s, and a ship's fourth torpedo leaves after 1.9 to 2.0 s, so that three or four
went by chance. The scenes now hold it for 3 s.
