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

It can only be prevented.

## Removing a wreck before it does harm (on unless --keep-wrecks; wanted difference, decided 2026-12-28)

The flights flew it behind a trial switch (OPENBC_CLEAR_WRECK). The server sends the others DeleteObject (0x14) for a wreck in two cases, neither of
which the original has. Flights in fights-world, on ours unless said.

- **A newcomer counting its ships afresh takes a wreck's number.** The removal must not
  come with the creation: the client only takes the object off the map at once and
  destroys it on a later event, so the number is still taken (every such run failed,
  c*). Sent once the newcomer has passed the file checks: seen in 8 of 8 takeovers on a
  server with no other free seat (m*), where 3 of 4 without it were not (n*). With the
  seat rule of M0 the newcomer normally gets another seat and nothing is removed (p*,
  16 of 16 seen). The wreck goes up to 9 s early.
- **The new ship appears where the wreck is.** Its number is its own, so no delay is
  needed. Forced, by freezing the viewer's game over a death: without the removal thrown
  in 8 of 8 (still 103 to 175 units off after 30 s), with it in 0 of 8 (k*). The wreck
  goes 0.7 s after it had burned out on the server, so only a screen that lags loses
  anything.

At 10 % loss without forcing (h*, 18 flights each, the same link seeds) a new ship was
thrown in 1 of 143 respawns without the removal, 0 of 128 with it and 2 of 145 on the
original, and stayed wrong for 69 to 75 s: too rare to show the difference by itself.

As shipped, against --keep-wrecks (bin11; fights-world, 4 each): on a full server the
newcomer was seen 4 of 4 with the removal and 1 of 4 without (uon*, uoff*); with the
viewer frozen over a death the new ship was in place 4 of 4 with it, and 73 to 120 units
off after 30 s in 4 of 4 without (von2-4 and won1; voff2-4 and woff1. von1 and voff1
started unfrozen and are left out).

One case is left. A viewer so far behind that the removal cannot be queued (4,096
messages or 512 KB unacknowledged) when the newcomer's ship comes under the wreck's
number never sees that ship: the owed removal is dropped, since sent later it would
delete the living ship. In 443 recorded runs a viewer was sent at most 540 reliable
messages (15.7 KB) in any 45 s, so it takes a client that talks but acknowledges
nothing for over five minutes. Closing it would mean holding that viewer's creation
back until the removal had taken effect, and is not done.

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

## A number given again while its wreck is on a screen crashes the watcher

A ship that takes the number of a wreck still on a viewer's screen is ignored by that
viewer, and its parts then have the old wreck's numbers. A torpedo launch names the tube
by number, and the client takes whatever has it for a tube without looking
(MultiplayerGame::ReceiveCreateTorpMessage): an access violation while
it makes the torpedo. Seen first in a
long run with stock watcher and bots (B:/openbc/fights-headless/long/w2).

Forced with tools/wreck_rejoin.py (work/headless-lab): two seats, a captain who leaves and
is back 1 to 8 s later as another class and fires at once, a stock client watching.

| Server | Watcher's game ended |
|---|---|
| original | 0 of 34 |
| ours, --keep-wrecks | 2 of 4; 6 of 10 (B:/openbc/fights-world/rj2-keep) |
| ours, newcomer waits | 0 of 10, the server made a captain wait 12 times (rj2-clear) |

Why the original is spared is not known; all its captains had the same number too. Its
watcher shows the left ship dying with hull 0 at once, ours with most of its hull.

The cure (on unless --keep-wrecks; wanted difference, decided 2026-12-28): a seat whose
wreck still burns is given only when no other is free, and whoever gets it passes the
file checks and is sent the settings once the wreck is gone, at most about 18 s. Early
removal stays for a viewer whose game lags. With stock clients on a full server (scene takeoverfull, fights-world/w11-w14, 4 runs) the
held newcomer got in 4 of 4 after waiting 1.7 to 5.4 s, and the watcher saw the new ship.
A wait near the 18 s maximum has not been flown with a stock client.

**Older leftovers.** The wait is not enough: in hour runs a stock watcher still crashed
after an ordinary respawn (headless testing's w3, w4; also with wrecks cleared). It still
listed a ship of that seat from many minutes before, under the number the newcomer's
numbering came to again (w4: 0x400C007F, listed from 05:14 to the crash at 17:38; the
creation at 17:35 was ignored). The original's watcher carries such leftovers too (o3,
same ghost, gone at the next round restart); where they come from is not known. So when a
seat is given out, the others are told to delete every ship number it has used (0x14; an
unknown number does nothing). Not yet proven with a stock client in a forced scene, and
whether the original crashes the same way is not known. On the build with the deletes
(004b8b7) the two earlier scenes still hold: rejoin 0 crashes of 10 with 11 waits
(rj3-clear), takeoverfull with stock clients 4 of 4 (w21-w24).

In headless testing's w6-fix-r3 and w5-fix (that build, stock watcher) each leftover under
a seat's number left the watcher's list within seconds of the seat being given out. The
leftovers are born at round restarts: a ship of the old round stays listed, on the
original's server too (o3: 0x400C007F, listed from the restart at 608 s to the next).
Why: the client's restart (MultiplayerGame::DeletePlayerShipsAndTorps) walks the set's
list of ships by index while each delete takes one out of that very list
(SetObjectTable::GetObjects returns the list, not a copy), so the ship after each deleted
one is passed over (the list's old tail is read again, so with two ships none stays). With three or four ships listed exactly the second stays: so it was at
each of 20 restarts compared in the hour runs, original (o2, o3) and ours. With five or
more, every other one of the first stays. A fault of the stock client; any server's
restart meets it.
On f7a1955, 15 minutes with a stock watcher and four restarts (long-restart): no ship
alive on the server left the watcher's list while a round ran, no ship was listed twice
under a name, and nothing the server did not have was listed for more than 13 s (a wreck
burning). The same run of the build before had phantoms for up to half an hour.

So the deletes run at a restart as well, after the restart message, to whoever was given
the ship and is in the game. A deviation from the original, under the same setting
(decided 2026-12-28): its phantom ship stays on the screen, ours is taken away. 64 numbers
a seat are kept, the lowest ones, which a new connection comes to first.

**The captain's own seat too, at a restart.** A captain's own old ship stays on their own
screen when it is second in their list, so the restart deletes go to them as well (not at
a seat's give-out). Scene ownsurvivor 1, stock clients, five restarts, each followed by
flying, firing, dying and coming back, two with the ship choice open over the restart:
without the change the first ship stayed on the captain's screen to the end; with it none
stayed and the game lived (n11); also with the deletes held back 12 s by a trial build
(n21).

**Forced (scene ghostrejoin 2, stock clients, a third ship, restart, Beta leaves and is
back as another class and fires):**

| Server | Ghost stays on Alpha | Rejoined ship listed | Alpha's game ended |
|---|---|---|---|
| ours (g21-g23) | 0 of 3 | 3 of 3 | 0 of 3 |
| ours, --keep-wrecks (g11, g31, g32) | 3 of 3 | 0 of 3 | 3 of 3 |
| original (g41, one run) | 1 of 1 | 1 of 1 | 0 of 1 |

The original's host is a game with the same fault: it keeps the ghost too and sends it to
whoever joins (beta2.log lists it), whose numbering moves past it, so the newcomer's ship
gets another number (0x40040018, not 0x4003FFFF). It escapes by that, with the phantom on
every screen. Headless testing's long runs on 004b8b7: three-minute rounds for an hour, 18
restarts, 230 flights, no crash (w6-fix-r3); w5-fix no crash in the 21 minutes its watcher
stayed. The original's one crash in an hour run (o4) is at another address.

Not cured: a viewer stalled so long that the
removal, the new ship and its first torpedo reach it in one batch (not reproduced).

## When updates are sent, and how the server's copy moves (read in the source, 2026-12-28)

Grade: Source. No flight was made for this.

- **Who is told what, and how often** is the original's: every update interval by distance
  (170, 228, 343), a slower base rate only for a modem client with more than four players,
  nothing to a player without a ship, the dedicated host taking no player's place in the
  count. The original has further rates for a host that is itself on a modem; ours has no
  such setting.
- **The copy between a client's updates** (`bc_ship_follow_tick`) does what the original's
  `NetworkAI` does: the reported position carried along, the engines toward the reported
  speed, a pull that closes the gap in a second, the helm toward a point five seconds
  ahead. One difference was in the steps: the original advances way and heading exactly for
  an acceleration that holds through the step. Ours does so now
  (`a_follow_step_is_exact_for_a_held_acceleration`). The effect is below 0.2 units a
  second and no player would see it.

## A late joiner and a damaged, cloaked ship (VIEW-05, 2026-12-28)

Scene latehealth 1: Alpha, a Bird of Prey, takes hull and system damage and cloaks; Beta
leaves and joins again; Alpha decloaks. Three runs on each server, original clients.

- Every run of both: the rejoined game shows Alpha's hull (83.5 to 84.3 across runs) and
  the two damaged systems as Alpha's own game does.
- Scene version 1 compares nothing by step, so its MATCHED only said that every screen saw
  the same over the whole run. The same flights were judged by version 2, which compares
  hull, shields, systems and settings after the damage, the cloak and the return, and
  demands the damage and the cloak: each of ours MATCHED the three of the original. A
  newcomer's screen altered to another hull, or to no cloak, is reported.
- Version 2 was changed once after a first judging: a reading 2 s after the torpedoes left
  showed one hit or two on a screen, on either server, so values are compared only from
  the end of the firing on.
- The grader read a returner's systems from the game that had left, not from the one that
  joined. Fixed in `stock_controls.py`.
- Not covered: an observer far away, a join while the damage is still coming in, how old
  the oldest part of the health cycle is.

## Lost packets in bursts, damage and cloak (VIEW-06, 2026-12-28)

Scene cloakdamage, 2 to 10 ms late, 10% lost in bursts of about 8, three runs a server
(fights-world x1*, x2*).

| Alpha's front shield after the torpedo volley | Original | Ours |
|---|---|---|
| on Alpha's screen | 58.8, 58.9, 86.3 | 72.7, 72.6, 72.6 |
| on Beta's screen | 72.6, 58.9, 72.6 | 72.7, 100, 58.9 |

- That volley is the one step graded as different: it counts the torpedoes whose launch
  arrived, and ours lie inside the original's own range. Every run used the same seed of
  the loss, so the three runs of a server are not independent draws.
- Every other step, and what every screen saw over the whole run, matched: hull, systems,
  cloak and position came right again after each loss.
- Not flown: loss of one kind of update only, a silence of seconds, the recovery time.

## Ships in wrong places over an hour (2026-12-28)

`long_run_check.py` and `world_check.py` on two hour-long captain runs: ours w6-fix-r3
(004b8b7, three-minute rounds) and the original o4 (no restarts). Episodes longer than 6 s
that do not merely run into the record's end:

| Seen | Ours | Original |
|---|---|---|
| position off, watcher against captain | 4 | 13 |
| speed off, watcher against captain | 0 | 44 |
| hull, shields, systems off, watcher against server | 0 | 14 |
| two live ships of one player on the watcher | 18 | 0 |

- The last row is the ship the stock restart leaves on a screen: each begins at a round
  boundary (every 190 s), and 004b8b7 did not yet send the restart deletes. A 15-minute run
  on f7a1955 with 4 restarts has none (long-restart).
- The runs differ in restarts and captains' luck, so the other rows are not a measured
  comparison; they show no kind of error ours has and the original lacks.

## How often health is told to others (2026-12-28)

- The original's host sets the health flag on every state update it sends
  (`ShipClass::CreateUpdateMessage`), so health has the pace of the update itself
  (`IsUpdateDue`): distance, the target of the viewer's ship, and over modems the number
  of players. Ours does the same but for the target, and that is no difference: the
  original's host does not learn a client's target either (only a client reports a change,
  `MultiplayerGame::ChangedTargetHandler`, and names the one it had before; in a recorded
  battle ships under fire from afar came as rarely as all others).
- Tapped runs, per second and by distance apart (below 170, 228, 343 units, beyond): the
  original told a viewer of another ship 10, 5.1, 2.0 and about 1.1 times (turns, bt1 and
  bt2), of the own ship always 10, health on every one. Ramming runs, close all along: 10 on
  both servers, own and other alike. A rate counted over a whole run is lower for a ship
  that was not there all of it.
- `a_server_keeps_these_rates` holds every update about another ship to carry health.
- In close ramming the original sends a position offset with 65 % of its updates about
  another ship and the speed with 79 %, ours 18 % and 22 %. A watcher's copy is no worse
  for it: in contact (centres under 9 apart on the owners' screens) and the second after,
  its distance from the owner's own place was, original (6 runs) and ours (18 runs, build
  ce1ba55): median 0.95 and 0.92, nine in ten within 1.36 and 1.33, worst 2.60 and 2.53
  (fights-combat fh*-rammed; rows ten a second, the owner's place taken between two rows).
  Each run has one contact of about 10 s; harder or longer contact was not flown.
- Hull after shield on the Kessok Heavy owner's screen (roster4, six tapped runs a server,
  r4t): health goes out alike, the hull every 0.30 s on both. On the wire the hull was first
  told 0.39 to 0.70 s after the facing shield's value reached half on the original, 0.40 to
  0.43 s on ours (once 0.50 s before): at most one turn of the hull apart. The owner's screen
  is sampled once a second there, so a lag read from it moves in whole seconds. Ours told the
  first hull loss with the facing at 128 of 255, the original after the next step to 125;
  whether that is when the damage is dealt is a question of damage, not of updates.

## How far off a ship is told and seen (MOTION-04, 2026-12-29)

`tools/motion_gap.py`, over recordings, no new flights. Two measures, each against the rows
of the game that flies the ship, on the PC's clock, the same way for both servers:

- **Told:** the position in each update the server sent a player about another ship, at the
  moment it passed the tap. 81 runs of the original and 169 of ours with a moving ship.
- **Seen:** where the watching player's game had the ship. 2,502 and 2,040 runs.

The method itself is good to about 0.005 units: an owner's own reports lie on their rows
to 0.003 (median), and the curve through rows a second apart misses rows ten times finer
by 0.01 (95 of 100 under 0.21). No slowed line or clock is counted, nor the 6 s after a
ship appears or the lab's pilot puts it somewhere else (both servers are still gliding
there about 3 s later, which no game does).

**The verdict** (added 2026-12-29 after review): both tables are MATCHED, every motion. The
tool draws the original's runs again with replacement, 200 times, and ours may not be farther
off than the figure that 97.5 of 100 such drawings of the original stay under, median and 95
of 100. A run is only drawn in place of one with the same scene and ship types, so no drawing
loses a part of the comparison. The worst is not graded. Ours being closer than the original counts as matched. The
limit is wide where the original has few runs: told turning, 95 of 100, allows 4.21 against
its own 3.01.

Units, median / 95 of 100 / worst (the "matched" table the tool prints), only scene and ship types that both servers flew, each
weighted alike:

| Told | Original | OpenBC |
|---|---|---|
| straight | 0.47 / 1.11 / 5 | 0.31 / 1.05 / 3 |
| turning | 1.40 / 3.01 / 5 | 1.25 / 2.68 / 4 |
| changing speed | 0.83 / 1.45 / 4 | 0.78 / 1.34 / 4 |
| just stopped | 0.62 / 1.22 / 2 | 0.50 / 0.93 / 1 |
| in contact | 0.50 / 0.88 / 2 | 0.49 / 0.84 / 1 |

| Seen | Original | OpenBC |
|---|---|---|
| straight | 0.89 / 2.53 / 600 | 0.79 / 2.45 / 286 |
| turning | 1.65 / 2.86 / 51 | 1.65 / 2.63 / 49 |
| changing speed | 1.25 / 3.36 / 32 | 1.25 / 3.34 / 32 |
| just stopped | 1.94 / 3.65 / 21 | 1.88 / 3.72 / 1359 |
| in contact | 0.82 / 2.58 / 11 | 0.77 / 2.46 / 1364 |

Told while turning, by ship (median / 95):

| Ship | Original | OpenBC |
|---|---|---|
| Galaxy | 1.94 / 4.50 | 1.80 / 2.66 |
| Sovereign | 1.48 / 3.29 | 1.35 / 3.05 |
| Vor'cha | 1.22 / 1.96 | 0.96 / 1.84 |
| Cardassian freighter | 0.51 / 0.61 | 0.48 / 0.57 |

- A position is told 0.09 s behind the ship on the original and 0.07 s on ours (median,
  moving; 95 of 100 within 0.36 and 0.35), and seen 0.24 s behind on both.
- The largest "seen" numbers, ours hundreds of units (looked through by the evidence
  session, 2026-12-29): of 2,029 runs of ours at speed 1 on a clean line, three have a ship
  at rest or in contact that far off, all of builds of 2026-12-27: u1-match (1,384; the
  documented thrown new ship, above), d3-match (476) and m3-evening (698), where the watcher
  keeps the ship far off while its owner sits at its start. No newer run shows it. The cause
  in the last two was not looked into. Five more runs have one straight sample of 140 to 180.
- Circles and full-rate turns are the scene `turns`, stops and reversals `helm`; neither was
  tapped, so they are in "seen" only. In `turns` the ship is damaged by a collision before the
  turns meant for full speed, which are flown at half speed (MOTION-02). Alone, three runs a server, turning: original 1.50 /
  2.29, ours 1.21 / 1.54.
- The runs of ours are of many builds. Not covered by these two tables: a slow line.

### Where a shot lands on a turning ship

Scene turnhits: a Galaxy flies full-rate circles (16 degrees a second), one way and then
the other, while a standing Sovereign holds low phasers and then torpedoes on it.
`tools/turn_hits.py` holds where on the hull the server counted each hit against where the
shooter lay from the ship by the ship's own pose. The difference in the direction of the
turn, in seconds of the turn:

| 3 runs a server | Drawn, no delay: original | OpenBC | Not drawn, 40 to 90 ms late each way: original | OpenBC |
|---|---|---|---|---|
| Phaser hits | 273 | 259 | 277 | 260 |
| Lands on the nose of so long ago (median) | 3.9 s | 4.0 s | 4.1 s | 4.1 s |
| On the face the ship's own pose gives | 33% | 32% | 31% | 29% |
| Torpedo hits, and the same | 15, 4.0 s | 16, 4.3 s | 15, 4.1 s | 17, 4.2 s |

A shot at a hard-turning ship lands about 65 degrees round the hull from where the ship
itself has it, on both servers alike: the host's copy turns that late. On still ships the
same measure gives 2.8 degrees on both.

The check is matched by the three pairs not drawn (worst halt 221 ms) and by nothing else: the
drawn pairs were also flown on a PC not trusted for measuring. The drawn pairs agree
in the result but do not count until flown again on a quieter PC: five of their six runs
halted for 575 to 909 ms, and what goes over 500 ms in a scene without a limit of its own
is left out, at any speed.

Our log counts from its start, so its hits are put on the PC's clock by the moment the
shooter pressed fire and the server logged the StartFiring. The first ship's row in the
track, used at first, is up to 0.2 s late and made ours look that much later.

**Corrected 2026-12-29 after review:** on the slowed line that offset held the way from the
shooter's game to the server, 65 ms on average, so our hits there were placed that much
early. With it taken off, the figures above are the same to the tenth of a second except one
pair's (4.0 to 4.1 s) and one share (30 to 29%).

**The verdict:** the phaser hits' seconds are MATCHED, on the pairs not drawn: ours within the
range of the original's three runs widened by that range or 0.1 s, whichever is more (ours
4.08 s, limit 3.99 to 4.26). Torpedo hits, about five a run, are not graded.
