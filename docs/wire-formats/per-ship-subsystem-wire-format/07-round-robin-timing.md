# Round-Robin Timing


Each state update carries the next few systems, up to a budget of 10 bytes, and goes on from there in the next one. A ship's [list](05-per-ship-subsystem-lists.md) takes several updates to go round.

How often a viewer gets an update depends on the distance between the two ships: every 0.1 s when near (0.125 s for some modem viewers), and no more than once a second when far. A viewer in another part of the map gets none. So a full round takes about half a second nearby and several seconds far away. The intervals are in [rates](../../protocol/state.md#rates).
