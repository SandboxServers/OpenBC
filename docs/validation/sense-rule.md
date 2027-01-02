# SENSE-01, 02, 04, 06 and 07: what is still open, and when it passes

Written before the judged flights. Three pairs of each scene with the screens drawn, the original and ours flown one
after the other; the scenes are new, and a check closes undrawn only for a scene proven to read the same so. A run
counts if every step answered, no game crashed or hung and the server ran on. `seprobe` runs are trials and count for
nothing. Every reading comes from the players' own games; "seen", "near" and "known" are what a game's sensors say.

| Check | Scene | Reading | Passes when |
|---|---|---|---|
| 01 | senseagain | Distance at which a ship never identified is lost, seen again, near, and the delay until it is known | Lost and seen again: medians 15 units or less apart. Near: 15. Delay: 0.5 s |
| 02 | sensecut | Sensors off 2 s into an identification: what is known then, and when the ship is known after they are back | The same order of changes; medians 0.5 s or less apart |
| 02 | sensecut | Array at 55, 25, 75 and 60 percent: range, whether an identified ship and one only seen are visible, whether the target holds | Visible and target the same after every step on both; ranges 2 percent or less apart |
| 04 | targetkeys2 | The own target after every key, and after the target dies or leaves | The same name after every step in every run |
| 04 | targetkeys2 | The target dies under fire, or leaves: the moment the lock ends, against the last moment the ship is in the own game | 1 s apart or less, in every run on both |
| 06 | alertover | Shields, weapons and alert level after every step, on both screens | The same after every step in every run; shield facings 5 points or less apart |
| 07 | handback, orbithand | Whether an order is left after each key | The same in every run, and none left after the first key |
| 07 | handback, orbithand | Speed at the end of each step | Medians 0.5 or less apart where the player flies by hand. Where an order flies, both move or both stand |

A reading that differs between two originals by more than its limit is not judged, and the result says so.

Not flown here: SENSE-03, and SENSE-05, which waits for the finer hull survey. Changed on 1 January 2027, before any
judged flight: the judged flights are drawn, and the scene for SENSE-05 was taken out, as it would have closed nothing.
Changed on the same day for targetkeys2, after its trials and before its judged flights: the rule first compared how long
it takes until the target is gone. That is chance on both servers, as a lost ship burns for a random 5 to 14.9 s.
