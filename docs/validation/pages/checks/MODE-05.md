# MODE-05: The starbase mission now works on ours and matches in the situations flown. A whole match by itself is not done, and one mission's data is gone.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Confirm Mission4, Mission5 and any other shipped selections by menu and launch

**It passes when:** Record exclusion proof or add full playable runs for each available mission. Never infer availability from a JSON file

## Proof

Mission5 is a team mode with a starbase. Ours had none; it has one now, made, told, fired on and firing as the original's, held against it in pairs (starbase, starbasefalls, starbaseshared, starbasefires). To do: a whole match to its end without a script's help, and Mission4, whose data is gone Restart: 0x39 then 0x14 for the starbase, living or burning, three pairs each (starbaseliving 1, starbaseburning 1), read from the logs; fixed in 49478e9. A cloaked attacker: start firing repeated every 3 s as on the original (starbasecloak 1, three pairs, read from the logs). Two attackers: start firing once per new target, three pairs (starbasetwo 1); the original's extra one at itself is not sent by us. While the starbase burns no kill is scored and the clock cannot end the round (starbasedyingkill 3, starbasetimeup 3, read from the logs; fixed on work/starbase-cloak). Sensors out (starbaseblind 2, original only, 3 runs): it sends one stop firing at once, and start firing again within 1 s of the sensors coming back; ours stops too (test the_starbase_fires_on_attackers) and fires again at its next look, up to 3 s later. The frag limit during the burn follows from the same rule and is not flown. All eight seats with a restart, a leaver and a rejoin, three pairs (starbasefull 2); our longest server tick 17.6, 5.4 and 5.3 ms of 33. Ours in the starbase scenes with a lowered hull before 91559b6 flew with the starbase's maximum hull lowered: those runs do not count for its health, repair or points.

**Finding:** checked

**Test or tool:** docs/planning/gamemode-system.md

**Issue:** 215

**Fixed or seen in:** ab43789

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | eight-seats | starbasefull 2 d23fc17e | 0aaced3 starbase-cloak c73f692363da | Inconclusive | All eight seats, bots on both teams, one player leaving, a restart, joining again: everybody stayed and answered on both; no freeze |
| 2026-12-28 | eight-seats | starbasefull 2 d23fc17e | 0aaced3 starbase-cloak c73f692363da | Inconclusive | All eight seats, bots on both teams, one player leaving, a restart, joining again: everybody stayed and answered on both; no freeze |
| 2026-12-28 | eight-seats | starbasefull 2 d23fc17e | 0aaced3 starbase-cloak c73f692363da | Inconclusive | All eight seats, bots on both teams, one player leaving, a restart, joining again: everybody stayed and answered on both; no freeze |
| 2026-12-28 | lost-while-starbase-burns | starbasedyingkill 3 f3ed0b78 | 5b97277 starbase-cloak 00f24cfa80d0 | Inconclusive | An attacker destroys itself while the starbase burns: neither server tells a score for it; the round ends as starbase dead |
| 2026-12-28 | lost-while-starbase-burns | starbasedyingkill 3 f3ed0b78 | 5b97277 starbase-cloak 00f24cfa80d0 | Inconclusive | An attacker destroys itself while the starbase burns: neither server tells a score for it; the round ends as starbase dead |
| 2026-12-28 | lost-while-starbase-burns | starbasedyingkill 3 f3ed0b78 | 5b97277 starbase-cloak 00f24cfa80d0 | Inconclusive | An attacker destroys itself while the starbase burns: neither server tells a score for it; the round ends as starbase dead |
| 2026-12-28 | time-out-while-starbase-burns | starbasetimeup 3 49f9a741 | 5b97277 starbase-cloak 00f24cfa80d0 | Inconclusive | The time runs out while the starbase burns: both end the round as starbase dead once it has burned out, not as time up |
| 2026-12-28 | time-out-while-starbase-burns | starbasetimeup 3 49f9a741 | 5b97277 starbase-cloak 00f24cfa80d0 | Inconclusive | The time runs out while the starbase burns: both end the round as starbase dead once it has burned out, not as time up |
| 2026-12-28 | two-attackers | starbasetwo 1 a32ef4a4 | 354de6b starbase-cloak 781b2ebddcff | Inconclusive | Two attackers on opposite sides, then one leaves: start firing once for each new target on both, no stop firing on either; the original also sends one at itself first, ours does not |
| 2026-12-28 | two-attackers | starbasetwo 1 a32ef4a4 | 354de6b starbase-cloak 781b2ebddcff | Inconclusive | Two attackers on opposite sides, then one leaves: start firing once for each new target on both, no stop firing on either; the original also sends one at itself first, ours does not |
| 2026-12-28 | two-attackers | starbasetwo 1 a32ef4a4 | 354de6b starbase-cloak 781b2ebddcff | Inconclusive | Two attackers on opposite sides, then one leaves: start firing once for each new target on both, no stop firing on either; the original also sends one at itself first, ours does not |
| 2026-12-28 | cloaked-attacker | starbasecloak 1 5e3dcfd8 | 41edf90+cloak 47f7c53d9706 | Inconclusive | While the attacker is cloaked, start firing again every 3 s and never stop firing, on both; its shields only recharge on both screens of both servers |
| 2026-12-28 | cloaked-attacker | starbasecloak 1 5e3dcfd8 | 41edf90+cloak 47f7c53d9706 | Inconclusive | While the attacker is cloaked, start firing again every 3 s and never stop firing, on both; its shields only recharge on both screens of both servers |
| 2026-12-28 | cloaked-attacker | starbasecloak 1 5e3dcfd8 | 41edf90+cloak 47f7c53d9706 | Inconclusive | While the attacker is cloaked, start firing again every 3 s and never stop firing, on both; its shields only recharge on both screens of both servers |
| 2026-12-28 | restart-living | starbaseliving 1 edf38efb | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart with the starbase unharmed: 0x39 then 0x14 for it on both, one new starbase |
| 2026-12-28 | restart-burning | starbaseburning 1 8730b8de | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart while the starbase burns: 0x39 then 0x14 for it on both, gone from both screens at once, one new starbase |
| 2026-12-28 | restart-living | starbaseliving 1 edf38efb | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart with the starbase unharmed: 0x39 then 0x14 for it on both, one new starbase; in the original run the new starbase and Alpha got one number (0x40000030) |
| 2026-12-28 | restart-burning | starbaseburning 1 8730b8de | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart while the starbase burns: 0x39 then 0x14 for it on both, gone from both screens at once, one new starbase |
| 2026-12-28 | restart-living | starbaseliving 1 edf38efb | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart with the starbase unharmed: 0x39 then 0x14 for it on both, one new starbase |
| 2026-12-28 | restart-burning | starbaseburning 1 8730b8de | 49478e9 m2m5 e5e9d26cbb11 | Inconclusive | Restart while the starbase burns: 0x39 then 0x14 for it on both, gone from both screens at once, one new starbase |
