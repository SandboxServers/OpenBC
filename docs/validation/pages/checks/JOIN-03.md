# JOIN-03: Reconnecting from the same address and port behaves alike. Separate addresses, and two players behind one address, are not tried.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Use distinct IPs, two clients behind one address and reconnect on another port

**It passes when:** Record stock policy, address identity, rejection and deliberate improvements separately

## Proof

Original and ours, three pairs (t2 to t4): a connect with another key from a player's address and port drops that player even when it is then refused for its password; with the same key both keep the player (t1, and every lab client gives the same key). The original knows players by address alone, ours by address and port, so only the original would also drop for another port: read from its source, not measured. Not done: distinct addresses, two behind one address. The lab's games say one key because they start with -Client; a game joining through the menus says a new one each time (JOIN-12) 31 December, flight forensics, main 7d944151, drawn, scene oneaddress (oa1 to oa3): DIFFERENT, the same in all three: the original leaves a second game from one address at 'Connecting...', ours lets it in as a new player. For the owner to decide.

**Finding:** checked

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 31c0e1b

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-t2-takeover"></a>t2-takeover<br><a id="run-t3-takeover"></a>t3-takeover<br><a id="run-t4-takeover"></a>t4-takeover | 2026-12-28 | connect with another key and a wrong password from a player's own address and port |  | original 1.1 dedicated server 81d884e1922c | 31c0e1b | Matched | count 1 then 0 on both |
