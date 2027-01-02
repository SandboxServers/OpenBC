# NET-05: two deaths and a join while one player's game stands still: the rule, before the judged flights

Scene `netfulljoin`: Alpha, Beta and five bots (seats 8). Beta's game is frozen for 20 s. About 5 s in
it dies to Alpha's phasers; about 7 s in an eighth player, Eno, joins; about 9 s in Alpha destroys
itself. Three pairs, build `d9db7bc3`, undrawn, with the packet record. The probe does not count.

A run counts if, on that run's own record, Beta dies and Eno joins while Beta is frozen.

| Reading | Pass: ours, in every counting run |
|---|---|
| Nobody drops and nothing crashes: the player list at the end, on Alpha's and Beta's screens | the same names as in the original's runs |
| Score tables at the end, both screens: kills and deaths per player | the same as the original's (the damage figure is NET-04's open difference and only reported) |
| Reliable messages to Beta from the freeze's start to 2 s after waking, by kind (opcode, event code) | the same kinds and numbers as in most of the original's runs |
| Beta shows itself dead | within 1 s after waking |
| Ships on Beta's screen 5 s after waking, by name | the same names as on the original's |

Reported, not judged: state updates sent into the freeze, and reliable messages sent to Beta more than
once (retries).
