# Reference dispatcher

[All checks](../README.md) > Reference dispatcher

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Reference dispatcher |  | 4 | 21 | 2 |  | 5 |  | 32 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [RX-ADD_TO_REPAIR_LIST](../checks/RX-ADD_TO_REPAIR_LIST.md) | Prefinal | Recorded notes, no paired runs | A normal game never sends this message, so there is nothing to compare. |
| [RX-CLIENT_EVENT](../checks/RX-CLIENT_EVENT.md) | Prefinal | Recorded notes, no paired runs | A normal game never sends this message, so there is nothing to compare. |
| [RX-START_CLOAKING](../checks/RX-START_CLOAKING.md) | Prefinal | Recorded notes, no paired runs | A normal game never sends this message, so there is nothing to compare. |
| [RX-STOP_CLOAKING](../checks/RX-STOP_CLOAKING.md) | Prefinal | Recorded notes, no paired runs | A normal game never sends this message, so there is nothing to compare. |
| [RX-CHANGED_TARGET](../checks/RX-CHANGED_TARGET.md) | To renew | Measured: the messages of both servers compared | A target change has no effect on a dedicated host: kept by both, nothing new sent after it, and a later joiner is told the same. |
| [RX-CLIENT_READY](../checks/RX-CLIENT_READY.md) | To renew | Measured: the messages of both servers compared | Both servers keep the ready message and answer it with the same mission settings. |
| [RX-CREATE_OBJECT](../checks/RX-CREATE_OBJECT.md) | To renew | Measured: counted over many runs | Shots in flight and the starbase are sent as by the original, since the pulse bolt's orientation was mended. |
| [RX-CREATE_PULSE](../checks/RX-CREATE_PULSE.md) | To renew | Measured: the messages of both servers compared | Passed on to the other players exactly as by the original. |
| [RX-CREATE_TORP](../checks/RX-CREATE_TORP.md) | To renew | Measured: the messages of both servers compared | Passed on to the other players exactly as by the original. |
| [RX-DELETE_OBJECT_FROM_GAME](../checks/RX-DELETE_OBJECT_FROM_GAME.md) | To renew | Recorded notes, no paired runs | Both remove the starbase alike at a restart; ours also takes a wreck off the other screens before the seat's new ship, on purpose (DIFF-13). |
| [RX-DELETE_PLAYER_FROM_GAME](../checks/RX-DELETE_PLAYER_FROM_GAME.md) | To renew | Measured: the messages of both servers compared | Players leaving are announced as by the original, after a fix to how ours wrote the name. |
| [RX-GAME_INITIALIZE](../checks/RX-GAME_INITIALIZE.md) | To renew | Measured: the messages of both servers compared | Sent by our server at the same moments and in the same form as by the original. |
| [RX-GAME_INITIALIZE_DONE](../checks/RX-GAME_INITIALIZE_DONE.md) | To renew | Measured: the messages of both servers compared | Sent by our server at the same moments and in the same form as by the original. |
| [RX-NEW_PLAYER_IN_GAME](../checks/RX-NEW_PLAYER_IN_GAME.md) | To renew | Measured: the messages of both servers compared | A newcomer's word that they are in the game is passed to nobody, as by the original. |
| [RX-REPAIR_LIST_PRIORITY](../checks/RX-REPAIR_LIST_PRIORITY.md) | To renew | Measured: the messages of both servers compared | Passed on to the other player exactly as by the original. What a third player receives from the original is not compared. |
| [RX-SELF_DESTRUCT_REQUEST](../checks/RX-SELF_DESTRUCT_REQUEST.md) | To renew | Measured: the messages of both servers compared | A self-destruct request is kept by both servers, and the sender's ship dies once: one death, no kill for anybody, on every screen. |
| [RX-SEND_OBJECT](../checks/RX-SEND_OBJECT.md) | To renew | Recorded notes, no paired runs | Asked for a ship that has just warped, ours sends it at the place it arrived; the original sends it still flying in, and the asker's screen stays wrong (DIFF-31). |
| [RX-SET_PHASER_LEVEL](../checks/RX-SET_PHASER_LEVEL.md) | To renew | Measured: the messages of both servers compared | Passed on to the other player exactly as by the original. What a third player receives from the original is not compared. |
| [RX-START_FIRING](../checks/RX-START_FIRING.md) | To renew | Measured: the messages of both servers compared | Passed on to the other players exactly as by the original. |
| [RX-START_WARP](../checks/RX-START_WARP.md) | To renew | Measured: the messages of both servers compared | Both servers pass a player's warp to the other player, and take it: the ship arrives in the other place. |
| [RX-STOP_FIRING](../checks/RX-STOP_FIRING.md) | To renew | Measured: the messages of both servers compared | Passed on to the other players exactly as by the original. |
| [RX-SUBSYSTEM_STATE_CHANGED](../checks/RX-SUBSYSTEM_STATE_CHANGED.md) | To renew | Measured: the messages of both servers compared | A player's system switch is passed to the same players by both servers, and both hosts take it: a later joiner is told the system is off. |
| [RX-TORPEDO_TYPE_CHANGED](../checks/RX-TORPEDO_TYPE_CHANGED.md) | To renew | Measured: the messages of both servers compared | Passed on to the other player exactly as by the original. What a third player receives from the original is not compared. |
| [RX-VERIFY_ENTER_SET](../checks/RX-VERIFY_ENTER_SET.md) | To renew | Measured: the messages of both servers compared | Sent by our server at the same moments and in the same form as by the original. |
| [RX-VERIFY_EXITED_WARP](../checks/RX-VERIFY_EXITED_WARP.md) | To renew | Measured: the messages of both servers compared | Both servers tell everybody when a ship comes out of warp, the same way. |
| [RX-CREATE_PLAYER_OBJECT](../checks/RX-CREATE_PLAYER_OBJECT.md) | Different | Recorded notes, no paired runs | A newcomer can be told a damaged system's amount one step off on ours. A client's ship creation is passed on alike. |
| [RX-HOST_EVENT](../checks/RX-HOST_EVENT.md) | Different | Recorded notes, no paired runs | The original still reports a part as beyond repair a few seconds after its ship has died; ours does not. |
| [RX-CLIENT_COLLISION](../checks/RX-CLIENT_COLLISION.md) | In progress | Recorded notes, no paired runs | Both servers keep collision reports to themselves. Their effect is checked separately. |
| [RX-COLLISION_ENABLED](../checks/RX-COLLISION_ENABLED.md) | In progress | Recorded notes, no paired runs | The original tells players when its host switches collisions during a game; our server has no such switch. |
| [RX-DAMAGE_VOLUME](../checks/RX-DAMAGE_VOLUME.md) | In progress | Recorded notes, no paired runs | Both send hull holes to newcomers alike. The hole values are not compared one by one. |
| [RX-SHIP_UPDATE](../checks/RX-SHIP_UPDATE.md) | In progress | Recorded notes, no paired runs | Not compared here; ship movement and power updates are covered by other checks. |
| [RX-STOP_FIRING_AT_TARGET](../checks/RX-STOP_FIRING_AT_TARGET.md) | In progress | Recorded notes, no paired runs | Docking, one cause of this message, is not possible in multiplayer. A second cause, a tractor beam that cannot move its target, is not tried. |
