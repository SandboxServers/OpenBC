# Defects of the original that touch online play (AUDIT-03)

The reference marks 63 defects in the files of the [source index](source-index.csv). Most
are memory that is never freed or work done twice. These could show in a match. The rule
is to do what the original does; whatever is decided otherwise is a deviation.

| Defect | Where | Ours |
|---|---|---|
| The last of the backup conduit is taken without charging the backup battery | PowerSubsystem.cpp#L503 | The same (`ship_power.c`, `use_power`) |
| The point where a shield is hit is off on a turned ship whose box is not centred on it | ShipClass.cpp#L2084 | Open: it moves the point of the hit, not which shield it is |
| A phaser gives the hit point as the direction of the hit too | PhaserBank.cpp#L966 | Open: only seen in effects so far |
| Pulse weapons and tractors aim along the minimum plus half the maximum of their arc | PulseWeapon.cpp#L720, TractorBeamProjector.cpp#L1202 | Does not matter for arcs that are the same on both sides |
| Where a player's packets go is kept by IP address alone, and any datagram from it changes the port, a browser's question too: a second program at a player's address takes their packets until they next send, and a join from it can time out | TGWinsockNetwork.cpp#L293 | Deviation: ours keeps address and port. Seen on the original in fights-m1-query/q1-stock |
| A torpedo tube works out where its target will be, then does not use it for its arc | TorpedoTube.cpp#L977 | Client or computer player: they decide whether they fire |
| The sound and skew flags of a torpedo from the network are swapped | MultiplayerGame.cpp#L806 | Client: we pass both on as they came |
| Aiming at the same subsystem again counts as a new target | ShipClass.cpp#L1854 | Client |
| A chat line from a player the host does not know reads nothing's name | ChatObjectClass.cpp#L369 | Must never be sent by us |
| A leaving player is not tested before its name is taken | MultiplayerGame.cpp#L1569 | Open, with issue #216 |
| A member that is dropped can leave the network's walk over the players on a wrong place | TGNetwork.cpp#L851 | Not copied: it could crash |
| A damaging nebula hurts only ships that were inside when it was made, once | Nebula.cpp, `DamageObjectsInside`; reported to the reference, not tried by anyone | Open, CONTACT-06 |
| After a restart the script fails at every hit on a ship that was already hit in the last round: `RestartGame` puts 0 where `DamageHandler` expects a table (`'int' object has no attribute 'has_key'`). In a window the host then stands still; on a full screen it should print the error and go on, without counting the damage | Mission1.py line 515, seen three times; Mission2, 3 and 5 clear the list the same way | Not copied: we start with an empty list. Needs a ship that outlives the restart, which players' ships normally do not |
| A new ship's client may keep the first switch of a system to itself: the flag that says "tell the others" is never set when the shields, the tractor beam, the tubes, the pulse weapons, the sensors or the cloak are made, and holds whatever was in memory. Seen with the tractor beam (the player sees a beam, the server is never told, nothing is towed) and, by the same rule, with lowered shields. It does not mend until the host itself switches that system | PoweredSubsystem.cpp#L228 (no first value) and L421, TractorBeamSystem.cpp#L436; only PhaserSystem.cpp#L214 sets it | Client. The same on both servers: the tractor beam was kept back in 6 of 21 runs on the original, and in 5 of 18 on ours, where the packets show that nothing was sent or lost. Shields lowered by the alert level (scenes evening, holes): kept back in 0 of 6 runs on the original and 4 of 7 on ours, taken as chance; a run counts for hull damage only if the 0x0A for the shields came. Compare only runs of the same kind |
| A ship that is updated twice in a frame counts a millisecond for the second time, although no time has passed. Its systems then run fast by a millisecond a frame: on the original's host a Marauder at rest used 667 a second and a Galaxy 1101, where the data say 651 and 1051 | ShipClass.cpp#L1557 | Not copied: it depends on the host's frames per second. After a battery ran out, ours fills it at 49 a second and the original at 33, of 140,000 |
| A new ship that appears on a wreck a machine has not yet removed (each machine burns it on its own clock) collides with it on that machine and is thrown, at 700 to 1400 units a second. The updates for another player's ship do not take the speed away: `NetworkAI` moves it each frame by its distance from the reported place times the frame's time, so it comes to rest that far out as its speed in units (measured: distance and speed within 3) until the engines have slowed it, which takes minutes | NetworkAI.cpp, `PullTowardPosition`; MultiplayerGame.cpp#L700 | Client. Seen once in 27 fast runs on the original (there the host threw its copy too and told the others of it) and once on ours, on one client only. Our server passes on the owner's own updates, so it does not move the ship. Self-destruct respawns at the same spot bring it out: scenes place the next ship apart |
| In Mission5 the starbase of a new round can get the number that a player's new ship gets (seen: 0x4000003F). Nobody else then sees that ship, and its player sees no starbase | Seen in play: `fights-life/k1-starbase-stock-client`; in 5 of 14 such runs by the world comparison | Not copied: each new starbase takes a number block of its own |
| A computer player may use a ship that was deleted, and crash | scripts | Mission5 only |

About 380 functions of the reference are not proven to be the original's to the byte; its
authors compared 314 of them with the original by running both.
