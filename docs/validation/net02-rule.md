# NET-02: duplicates and reordering on the reliable layer: the rule, written before the first flight

Loss only has been flown (see the row). Scene `netduel` (12 forced deaths and respawns, one 5 s outage), build d93e8ea4,
undrawn. The line, the same for both servers: one way late by 20 to 180 ms, so that packets overtake each other, 3 %
lost and 5 % sent twice. 5 runs per server, and 2 per server with no bad line. A run counts only if its wire record
shows the delay, the loss and the doubled packets.

Measured:
1. Delivered once: the final score of both games counts 6 kills and 6 deaths each; no death or new ship unseen.
2. Progress: seconds from a death and from a new ship to the other game seeing it (outage and 10 s after apart).
3. Retry cadence: seconds between the first and second sending of the same reliable message by each server.
4. Drop, hang, crash.

Ours fails on a drop, hang, crash, unseen event or wrong score the original does not have, or a median lag more than
0.5 s above the original's (worst: 2 s). Item 3 is reported, not judged. Sequence wrap is not reached by this scene.
