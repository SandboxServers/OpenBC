# When a test setup changes the fight

Our first sieges of the starbase started captains inside its hull. Many of their deaths came from the setup, on both
servers.

**Scope:** long lab sessions of Defenders vs Attackers with computer captains, 29 December 2026. Numbers and order checked against ed287389. Session logs are in
the lab, **not in the repository**. The corrected runner is [`long_run.py`](../../../tools/long_run.py) at `b1a00877`.

## What happened

| Setup | What was seen |
|---|---|
| Captains placed 30 to 75 units from the starbase's centre | most lives ended by hitting the station, in the first half second; some seats died again and again until they left |
| Captains placed 150 units away | on ours, some still died within 3 s (13 of 37 lives in one session, 63 of 88 in another); none in the original's two |
| Captains placed beyond the whole hull | the runner now uses 260 units |

The hull reaches 242.3 units from where the starbase stands, and the starbase can be turned any way. Our station stood
at a different random roll in each session; the original's stood alike in the three compared, which is one draw, not a
property. Why more of ours stuck is not proven.

The bad starts also raised how often ships died and reappeared. That inflated a second measurement, of stock games
freezing, on both servers.

## Other setup effects

- **Armed actors:** a bot without its own mind fires no pulse weapons unless told, and some ships have little else. A
  siege needs `--weapons full` ([`captain_flying`](../../../tools/long_run.py)).
- **Completed rounds:** in about 1.5 hours of short trial sessions with stock watchers the starbase never fell below
  95 %, so they said nothing about how the round ends.
- **Sieges that did end:** with seven attackers against the starbase alone, three rounds ended by its destruction, one
  on ours and two on the original ([MODE-07](../../validation/pages/checks/MODE-07.md)). Scores and times of the sieges
  with bad starts say little.

## How to qualify a control

Before comparing two servers, check on each:

1. Where did every actor start, and is that clear of every hull, however turned?
2. Did each actor fire the weapons the scene assumes?
3. Did the round reach the end you want to compare?
4. Are deaths in the first seconds counted apart?
5. Did both sides run the same runner revision?

## Still unknown and next experiment

A full siege between stock games, and whether deaths by collision differ between the servers with clear starts. Fly
the current runner on both servers in turns and report deaths by cause.

## Maintenance

Reopen on changes to the runner's starting places or the starbase's placement. Related:
[defending the station](../matches/station.md).
