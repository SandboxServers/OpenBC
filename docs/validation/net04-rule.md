# NET-04: one player's game stands still while things happen: the rule, written before the judged flights

Scene `netbacklog`, version 2: Alpha keeps its phasers on Beta, which has no shield generator and 600
points of hull. Beta's game is frozen for 20 s, under the 45 s either server waits. It dies about 5 s
into the freeze. After it wakes, both say something and Beta takes a new ship. Six runs a side, build
`d9db7bc3`, undrawn, with the packet record. Times are counted from the start of the freeze, as the
lab recorded it. The probe runs that built the scene (`net04-probe`, `net04-probe2`) do not count.

| Reading | Pass: ours, in every counting run |
|---|---|
| Both games are in the game at the end, none crashed or hung | yes |
| Reliable messages to Beta from the freeze's start to 2 s after waking, by kind (opcode, and the event's code), state updates left out | the same kinds, each in the same number, as in most of the original's runs |
| Beta's own game shows itself dead | within 1 s after waking |
| Alpha's game shows Beta dead | at most 1.5 s later than the original's median |
| Score tables on both screens after the death | the same kills and deaths as the original's; the third figure within 2 |
| The chat each says after waking | reaches the other |
| Beta's new ship on Alpha's screen, after Beta's game chose it | at most 1.5 s later than the original's median |

A run counts if Beta dies while frozen, on either server. State updates sent to the frozen game are
counted and reported, not judged: they are unreliable and read late or lost.

## Result: six readings pass, the score figure does not (1 January 2027)

`B:/openbc/farm/net04`, 12 runs, all counting, none crashed.

| Reading | Original | Ours | |
|---|---|---|---|
| In the game at the end | 6 of 6 | 6 of 6 | pass |
| Reliable messages to the frozen game | one explosion, one `0x36`, five subsystem events, one of code `0x00800075` | the same, all 6 runs | pass |
| Beta shows itself dead, after waking | 0.0 to 0.1 s | 0.0 to 0.1 s | pass |
| Alpha shows Beta dead, into the freeze | 5.1 to 5.4 s (median 5.25) | 5.2 to 6.3 s (median 5.7) | pass |
| Score tables: kills and deaths | 1 and 1 | 1 and 1 | pass |
| Score tables: third figure for Alpha | 114, 115, 116, 116, 118, 119 | 105, 113, 115, 116, 117, 117 | **fail**: 105 is more than 2 below every original run |
| Chat after waking, both ways | 6 of 6 | 6 of 6 | pass |
| New ship seen after chosen (median) | 0.6 s | 0.5 s | pass |

The third figure is the credit for damage done. Nothing measured here ties the difference to the
freeze: our server logged more hull damage in the 105 run (1935) than in two others (1813, 1834).
Why it credited less is not known. State updates sent into the freeze: 218 to 396, counted only.

## The score figure without the freeze: rule, set before flying

Three more pairs on the same build, scene `netbacklogfree` (the same, with no freeze), undrawn.
The difference is **real** if either holds, and then goes to combat damage with the run's shots:

- in any of the three, ours is more than 2 below the lowest of the three original runs, or
- over all nine runs a side (frozen and not), ours' median is more than 2 below the original's.

Otherwise it stands as one low value in nine that is not explained. Three pairs cannot rule out a
rare cause.

### The control: the difference is real, and not the freeze's

`B:/openbc/farm/net04-free`: original 114, 115, 115; ours 116, 116, **105**. By the rule above it is
real. Ours' figure is the sum of the phaser hull damage up to the kill, over ten: fifteen hits in
each run, and the fifteenth is about 130 to 140 in the usual runs (1166 to 1179 in all) and about
80 in the low ones (1059). Why is not known; handed to combat damage.
