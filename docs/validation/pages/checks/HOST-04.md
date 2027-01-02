# HOST-04: Start, retry and play without a master server are alike. Ours says goodbye and keeps trying after a stranger asks; both await the owner.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-04

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Start with master unavailable, restore it, shut down normally and abruptly

**It passes when:** Measure registration, heartbeat, expiry, retry and uninterrupted local play

## Proof

The original (lab copy, master 127.0.0.1): heartbeat at start and every 300 s, with port 0; it answers the browser without a master. Ours (tools/host_master.py in unshare -rn, a stand-in master away for the first 101 s): listed by the next retry 30 s after the master came, then every 300 s, 'statechanged' on a normal end, nothing after a kill, registered again at once on a restart, browser answered 140 of 140. Read in the source (GameSpy::~GameSpy), not seen on the wire: a host that ends its game normally sends the master one heartbeat with statechanged 1 (heartbeat, port 0, gamename bcommander), the same form as ours, which names its game port, and then closes its query socket 2 January: the original dedicated server quit from its options menu with a stand-in master, three of three (farm/host04b, host04c): only the start heartbeat arrived, no goodbye in the 20 s after, though its source has one. Only that way out was tried. Ours says goodbye. 2 January, flight forensics: master 45 s late, the original and ours (9fa86504) report with the same shape (by its own clock ours every 30.6 s; the 32.6 s first read was a fast wall clock). Ours sends the goodbye on SIGINT and SIGTERM (DIFF-68). A stranger's query ends the original's early reports (farm/host04f, 3 of 3) but not ours (DIFF-70). The mend, PR #566, is held for the owner.

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 9fa86504

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
- 995634e The review's 22 points: settings files that can't be opened, beams of a player put out, and tools
