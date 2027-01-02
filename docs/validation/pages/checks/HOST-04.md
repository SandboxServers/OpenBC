# HOST-04: Both tell the master server every five minutes; ours also retries while unanswered and says goodbye. Play goes on without a master.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Start with master unavailable, restore it, shut down normally and abruptly

**It passes when:** Measure registration, heartbeat, expiry, retry and uninterrupted local play

## Proof

The original (lab copy, master 127.0.0.1): heartbeat at start and every 300 s, with port 0; it answers the browser without a master. Ours (tools/host_master.py in unshare -rn, a stand-in master away for the first 101 s): listed by the next retry 30 s after the master came, then every 300 s, 'statechanged' on a normal end, nothing after a kill, registered again at once on a restart, browser answered 140 of 140. Read in the source (GameSpy::~GameSpy), not seen on the wire: a host that ends its game normally sends the master one heartbeat with statechanged 1 (heartbeat, port 0, gamename bcommander), the same form as ours, which names its game port, and then closes its query socket 2 January: the original dedicated server quit from its options menu with a stand-in master, three of three (farm/host04b, host04c): only the start heartbeat arrived, no goodbye in the 20 s after, though its source has one. Only that way out was tried. Ours says goodbye.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 880e766
