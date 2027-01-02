# Known issues and resolved incidents

These reports are history: each describes what was seen on its date. For what's wrong **now**, use the
[open issues](https://github.com/SandboxServers/OpenBC/issues), [where the checks stand](../validation/STATUS.md) and
[Troubleshooting](../host/troubleshooting.md).

A status line inside an old report was not kept up to date. The tables here were compared with the issue tracker and the
tests in `tests/` on 2026-12-29. A closed issue and a test show that the fault was dealt with, not that the behaviour
matches the original.

## Faults of openbc-server

| Report | What happened | Now | Fix and regression |
|---|---|---|---|
| [Shields flickered; no collision damage](bug-reports/20260220-shield-flicker-and-collision-damage.md) | First play session | Historical; followed by the two reports on collisions and state updates | [test_state_authority.c](../../tests/test_state_authority.c), [test_collision_damage.c](../../tests/test_collision_damage.c) |
| [Self-destruct sent the wrong messages](bug-reports/20260221-self-destruct-death-pipeline.md) | No explosion, unwanted respawn | Fixed in #34; #38 closed | [test_self_destruct.c](../../tests/test_self_destruct.c) |
| [Collision gaps against the original](bug-reports/20260222-collision-test-parity-gaps.md) | Six differences | Says open; the six weren't re-checked one by one | see the [check pages](../validation/pages/README.md) |
| [Power start-up and collision rate](bug-reports/20260222-per-species-power-and-collision-rate.md) | Some ships had no power; floods of reports | #91 closed | [test_power_collision.c](../../tests/test_power_collision.c) |
| [StateUpdate authority and cadence](bug-reports/20260226-stateupdate-authority-and-cadence-gap.md) | Flickering shields, drifting hull | #186 closed | [test_state_authority.c](../../tests/test_state_authority.c) |
| [Collision shields absorbed everything](fix-collision-shield-absorption.md) | Ships couldn't be hurt by ramming | The code now applies damage at each contact point (`bc_combat_apply_collision`) | [test_collision_damage.c](../../tests/test_collision_damage.c) |
| [Explosion sent too often](bug-reports/20260529-explosion-overemission.md) | Extra explosions | #191 closed | |
| [State not resent](bug-reports/20260529-force-resend-missing.md) | A lost update could stay lost | #194 closed | [test_state_authority.c](../../tests/test_state_authority.c) |
| [One message per datagram](bug-reports/20260529-packet-bundling-missing.md) | Unlike the original's packing | #195 **open**. The server now gathers messages in a per-player outbox; the original's four-pass order is what the issue asks for | |
| [Messages passed on that shouldn't be](bug-reports/20260529-per-handler-relay-cascade.md) | Events seen twice | #189 closed | |
| [Power and weapons ran too fast](bug-reports/20260529-per-system-tick-gates-missing.md) | Wrong step rates | #193 closed | [test_weapon_cadence.c](../../tests/test_weapon_cadence.c) |
| [Finished repairs not told](bug-reports/20260529-repair-completion-silent-drop.md) | Stuck engineering panel | #190 closed | [test_repair_completion_events.c](../../tests/test_repair_completion_events.c) |
| [No server-side scoring](bug-reports/20260529-server-side-scoring-improvement.md) | Empty scoreboard | #188 and #196 to #199 closed | [test_late_join.c](../../tests/test_late_join.c) |
| [No shield delay around cloaking](bug-reports/20260529-shield-delay-cloak-missing.md) | Shields switched at once | #192 closed; later measurements changed the behaviour further | [test_cloak_shield_delay.c](../../tests/test_cloak_shield_delay.c) |

## Studies of the original

These describe the stock game, not a fault of ours.

| Study | Subject |
|---|---|
| [Acknowledgement outbox deadlock](ack-outbox-deadlock.md) | Entries that pile up over long sessions |
| [Fragmented reliable messages](fragmented-reliable-ack-bug.md) | A stock game that keeps resending |
| [Collision damage event chain](collision-damage-event-chain.md) | Which messages a ram causes |
| [Unknown species in ObjCreate](objcreate-unknown-species.md) | What the original does with a ship it doesn't know |
| [Subsystem integrity hash](subsystem-integrity-hash.md) | A check that a host runs on every client's ship data |
| [Weapon kills without a score message](bug-reports/20260222-weapon-kill-score-anomaly.md) | Seen on the original server; ours sends one |

## Add a report

Record the date and builds, the first observation that differed, the fix or "unknown", the test and the check. Add a row
here. Follow [Handle evidence and contributed data](../contribute/clean-room.md).

*Applies to the main branch.*
