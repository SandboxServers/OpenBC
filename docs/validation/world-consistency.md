# Does everybody see the same world, all the time?

The grader judges the end of each step. A run can end with the right score, damage and
places while one player saw a ship somewhere else for minutes. `tools/world_check.py`
holds what every game and the host said against each other for the whole run.

    python tools/world_check.py RUN... [--all] [--jobs N] [--json FILE] [--tsv FILE]

## What it judges

| Quantity | Held against | Allowed | Told of from |
|---|---|---|---|
| place | the game that flies the ship | 10 units | 2 s, or at once over 40 units |
| speed | the game that flies the ship | 3 units/s | 3 s |
| facing | the game that flies the ship | 30 degrees | 3 s |
| hull, shields, systems | the host | 3, 12, 12 points | 3 to 4 s |
| missing: a live ship a game never lists | the game that flies it | | 3 s |
| leftover: a ship listed live 5 s after it ended | the game that flies it | | 3 s |
| twice: two live ships of one player on one screen | | | 3 s |
| clash: one object number, two live ships | | | at once |

A sample is held against everything the other said from 2.0 s before to 0.7 s after it,
so delay and different sampling times are not differences. Wrecks are left out: every
machine burns and drifts them by itself. The report names what was never looked at; two
games that lack the same thing agree perfectly.

Its limits: the games write about once a second; a ship the game that flies it stops
listing (at the end of a round) cannot be judged in that time; our server's track has no
facing; bots are judged by their own track.

## What the recordings show (2,113 runs, 2026-12-28)

1,085 runs on the original server and 979 on ours, of every build and scene recorded by
then. Most of ours are of old builds: the counts are not a comparison of today's server.

| | Original | OpenBC |
|---|---|---|
| Runs with a ship more than 40 units wrong on a screen for 20 s or more | 8 | 8 |
| Longest such stretch | 220 s | 299 s |

- **A new ship thrown off (both).** Each starts with the new ship's first sample, most
  with the same player's wreck still on that screen at that place. It is the
  [defect of the original](original-defects.md) about a ship that appears on a wreck: the
  others' games throw their copy while the owner's ship stands still, and it stays
  thrown for the rest of its life. `u1-match-ours-client` (our server, 299 s and 270 s)
  is one of them; a fixture of it is in `tests/fixtures/world/`.
  Per respawn, in the scenes flown on both, a client's copy flew off 3 times in 2,448
  on the original and 10 in 2,714 on ours. That is too few to call a difference, and it
  is being flown again with today's server.
- **One number, two ships: starbase restart (original only).** In 5 of the original's 14
  runs of the scene `starbase`, after a restart the new starbase and the first player's
  new ship both have number 0x4000003F. The host lists only the starbase under it, the
  player's own game only its ship, so for the rest of the run nobody else sees that
  player and the player does not see the starbase. None of our 17.
- **A newcomer nobody sees (both).** A player who takes a seat gets that seat's numbers.
  While a game still has the last ship's wreck under a number, it never lists the
  newcomer's ship, also after the wreck is gone: see
  [original-defects.md](original-defects.md) and the scenes `takeover` and `takeoverlate`.

## Today's server (35068fb)

Scenes `deaths` (8 runs) and `match` (6) on each server, 2026-12-28, speed 2, not drawn.
A new ship was thrown after 1 of 170 respawns on ours and 0 of 168 on the original: the
original's defect, at the rarity seen before. Turning was shown late on both alike. No
run of either had a hull, shield, system or missing-ship disagreement.

## Under packet loss

40 to 90 ms late each way, 2026-12-28, after the inbox fix (ff119cc, 4491564).

- A new ship reaches the server within 2 s on both (3%: ours 59 of 60, original 62 of 62;
  10%: 42 of 42 and 45 of 45).
- At 10% a new ship was thrown on another player's screen after 5 of 219 respawns on ours
  and 1 of 218 on the original (56 `deaths` runs each). The gap is too small to call.
  The slow link used one seed in all of these, so the runs are less independent than
  their number says.
- What reaches the viewer was recorded for one thrown run of each server
  (`wire.tsv.delivered`): the creation, then a whole position, in the same order on both;
  no update of the new ship before it and none of the old one after it. The ship is placed
  right and then pushed: the original's wreck defect. No server difference was found.

## Why a thrown ship stays wrong

Updates do arrive: the owner reports the whole position every second.
`NetworkAI::PullTowardPosition` moves the ship toward it each frame by the gap times the
time passed, and leaves alone the velocity the collision gave it. The engine takes that
off at only 1.3 to 1.6 a second (x1: 725 to 650 in 58 s; x9: 1049 to 893 in 98 s). So the
ship rests where the pull balances the speed, distance about equal to speed, for minutes.
More or faster updates would not change that; a server cannot see that it happened.

It can only be prevented. Possible, not tried: before passing on the new ship's creation
to the others, send them DeleteObject (0x14) for their player's old wreck, which the
client removes from the set. The original does not, so it would be a wanted difference:
a wreck would vanish early when its player is back before it has burned out.

## A client that goes silent

Scene `silentflight`, three runs on each, 2026-12-28: Beta's game is ended while its ship
flies at 3.7. On both, the others see the ship fly on at that speed and it stays listed on
Alpha's screen for 51 to 56 s more (ours 51.7, 52.5, 56.0; original 50.9, 54.1, 56.0).

## The grader

`stock_controls.py --compare` runs this check on every run it is given. It can only take a
match away (INCONCLUSIVE): when a run has no records, when something judged on the
original was never looked at on ours (facing aside, our track has none), or when ours
disagreed for longer than 1.5 times the original's longest plus 3 s.

Every record the scene calls for has to be there and cover its time: the host's and that of
each player who was in. A host may say nothing while the games show no living ship.
Recordings from before the steps had times (26 December, M0b) can only be held against
each other, which does not find what all of them lack; the output says so. Regraded on
2026-12-28: none of the 44 runs of ours behind a Matched row changes.
- **Turning is shown late (both).** A turning ship's facing on another screen trails the
  owner's by several seconds, up to 100 degrees and more, for up to about 15 s.
