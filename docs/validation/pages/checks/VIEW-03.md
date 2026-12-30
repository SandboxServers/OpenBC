# VIEW-03: A player on a modem is updated a little less often when more than four play. Our server does this; it has not yet been measured against the original.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat host and client modem combinations with 1 through 5 players

**It passes when:** Compare upstream and downstream separately, thresholds 114 and 170 where applicable, crowded behavior

## Proof

Read from the source (PhysicsObjectClass::IsUpdateDue) and tested on ours, not yet measured on the original. A wired dedicated host paces a modem player at 0.125 s instead of 0.1 s with more than four playing; test_viewer_rates starts a server with five clients, one saying it is on a modem, and fails if the server ignores it. The original takes that from the player's own game, which asks Windows for connected dial-up (RAS) connections without looking at their kind (GetRasConnectionStatus), so a built-in VPN likely counts too (not tried). To do, later and with JOIN-07's modem bit: a lab stub that makes one client's RAS calls report a connection, five players, count its updates on both servers from a packet tap. Excluded: a dedicated host that is itself on a dial-up line (its slower rates, the 114 threshold and the withheld subsystem state have no counterpart in ours; ours paces as a wired host)

**Test or tool:** tests/test_state_authority.c
