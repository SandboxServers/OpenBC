# LAB-05: A difference in a recorded fight can be replayed from the start into both servers and compared.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-05

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code every game runs through has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: counted over many runs.

## What is checked

**Do:** Replay the first differing shot from a clean spawn

**It passes when:** Align clocks and object lifetimes, identify earliest differing input, simulation or delivery, use reactive pilots after divergence

## Proof

Shown by `statistics`: Three replays of one cut on each server, clean start, same inputs and object numbers: the earliest difference of ours is found and told apart from what replaying itself changes (fights-m0-lab05). Done on one recording; past the cut the lab goes on with its scenes, whose pilots react

compare_battles.py --cut writes the recording up to the first lasting difference: of the replayed team game, 3100 of 11043 messages, ending where Beta's system 25 parts at 30.9 s. Valentine battle cut at 39.5 s (compare_battles.py --cut) and flown from a fresh server three times on each, all 597 messages sent with no waiting: the shield facings that part from the recording at 32.0 and 34.4 s part the same way when the original replays it, so they are the replay's; ours destroys the Dauntless's Aft Tractor 1 at 36.2 s (31 percent left in the recording and in all three original replays), and at 34.5 s has 43 percent hull in all three where the original's replays have 26 to 36 and the recording 25, level again by 36.5 s. A replay is to be held against the original's replay, not against the recording alone

**Test or tool:** tools/stock_controls.py

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-lab05-c1-c3"></a>lab05-c1-c3 | 2026-12-28 | a cut of the recorded battle replayed on both |  | original 1.1 dedicated server 81d884e1922c | 31c0e1b | Different | Valentine battle cut at 39.5 s (compare_battles.py --cut) and flown from a fresh server three times on each, all 597 messages sent with no waiting: the shield facings that part from the recording at 32.0 and 34.4 s part the same way when the original replays it, so they are the replay's; ours destroys the Dauntless's Aft Tractor 1 at 36.2 s (31 percent left in the recording and in all three original replays), and at 34.5 s has 43 percent hull in all three where the original's replays have 26 to 36 and the recording 25, level again by 36.5 s. A replay is to be held against the original's replay, not against the recording alone |
| <a id="run-f-bots"></a>f-bots | 2026-12-27 | two bots replay controls and deaths |  | original 1.1 dedicated server | e4d2dc3 | Inconclusive | The original reported no ship, no death and no score |

## What changed since

- 15991ae Live telemetry, torpedoes that fly on, joining through the menus, and the grader's last rules
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- 4752018 Remove a wreck that keeps others from seeing the next ship right
- --keep-wrecks leaves it
