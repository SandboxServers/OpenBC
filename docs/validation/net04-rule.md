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
