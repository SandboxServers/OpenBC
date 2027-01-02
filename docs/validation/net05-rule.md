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

## Result: fails as written, on two readings (2 January 2027 UTC)

`B:/openbc/farm/net05`, 6 runs, all counting, none crashed. Nobody dropped, the names, kills and
deaths are the same on every screen, and Beta shows itself dead within 0.1 s of waking.

| Reading that failed | What differs | Why |
|---|---|---|
| Reliable messages to Beta | ours also sends one `0x14` (the destroyed ship taken off) and "mission started" twice | DIFF-13 and DIFF-17, decided differences. The rule should have left them out and did not |
| | ours also sends one `0x41` team message | the scene's own doing: it gave the late bot a team in a game without teams. The original passes it on to nobody, ours to everybody. A real player's game does not send it there |
| | in one run of three ours sends no StopFiring at Alpha's death | the original's host sends one itself; ours passes on the dying player's, which came in 2 of 3 runs |
| Ships on Beta's screen after waking | the original still shows "Alpha - D1", ours does not | DIFF-13 |

Reliable messages sent to Beta more than once: 1 in each of ours, 0 in the original's.

## Version 2, written before its flights

Version 1 stands as failed. Version 2: scene `netfulljoin` version 2 (the late bot has no team),
a server build with the stop-firing mend (#521, f18ad5a3), three new pairs. The readings of
version 1, with these left out of the comparison by name, as decided differences:

- DIFF-13: the `0x14` that takes the destroyed ship off the screens, and on the original's
  screens the wreck "Alpha - D1".
- DIFF-17: the "mission started" events (`06`, event `0x00800015`) that follow a new ship.

StopFiring (`0x08`) is judged: to Beta, as many in each of ours as in most of the original's runs.
Reported: whether the original's host also passes on a dying player's own StopFiring.

## Version 2 result: passes (2 January 2027 UTC)

`B:/openbc/farm/net05-v2`, 6 runs on `f18ad5a3`, all counting, none crashed. Names, kills, deaths
and the ships on Beta's screen match in every run (but the DIFF-13 wreck); Beta shows itself dead
within 0.1 s; one StopFiring reaches Beta in each of the six runs. Reliable messages to Beta, the
two named differences left out: each of ours equals two of the original's three (the third has one
new ship and two phaser repairs fewer in the window).

No dying game sent its own StopFiring in any of the six runs, so whether the original's host passes
it on besides its own was not seen. The tractor case was not flown.

## The queue's peak: the rule, before the flights

The row also asks for the queue's peak. Three new pairs of `netfulljoin` version 2, **drawn**, with
the packet record, on main. `python tools/wire_queue.py RUN` reads each run: from the freeze's start
to 10 s after waking, the most reliable messages to a player still waiting for its acknowledgement,
those never acknowledged, those sent again, and the most object creations waiting at once. `0x14`
(DIFF-13) and "mission started" (DIFF-17) are left out by name.

| Reading | Pass: ours, in every counting run |
|---|---|
| The frozen player (Beta): peak waiting | no more than the original's largest of three, plus 5 |
| The healthy player (Alpha): peak waiting | no more than the original's largest of three, plus 5 |
| Never acknowledged, either player | none |
| Version 1's readings of names, scores and ships, as in version 2 | as there |

Reported, not judged: messages sent again and object creations waiting at once.
