# Player Disconnect Flow

Observed and inferred behavior of the Bridge Commander 1.1 player disconnect protocol, documented from black-box packet captures and readable Python mission scripts. Wire format details are derived from observable data; the disconnect lifecycle is reconstructed from protocol structure and script-level behavior.

**Date**: 2026-02-17
**Method**: Packet capture with decryption (AlbyRules stream cipher), Python mission script analysis
**Trace corpus**: 2,648,271 lines / 136MB combat session (3 players, 34 minutes), plus 4,343-line loopback session
**Update 2026-02-19**: A graceful disconnect has been captured in a stock-dedi loopback trace. The transport disconnect type is **0x05** (DisconnectMessage), verified on the wire. See Section 7 for the complete verified disconnect sequence.
**Update 2026-12-27**: What the other players are told is now measured: two stock clients on a stock server, one leaves and comes back, three runs with the same result (scene `late`). Sections 2, 4 and 5 were guesses before and have been rewritten. Neither 0x14 nor 0x17 is sent for a leaver.

---

## Overview

Player disconnects in Bridge Commander follow a detect-cleanup-notify pattern:

1. **Detection**: The server detects that a peer is no longer reachable (timeout, graceful quit, or kick)
2. **Cleanup**: The server removes the player's game objects and internal state
3. **Notification**: The server sends cleanup messages to all remaining clients so they can update their UI and game world

The remaining clients are told in this order:
- **transport 0x05**, the leaver's own goodbye passed on (or **0x04**, a boot, after a timeout): takes the player off the list
- **0x18** (DeletePlayerAnim): shows the "Player X has left" text
- **0x06** (ObjectExploding), **0x36** (score) and the events of any lost ship: the ship explodes and counts as a death without a killer

---

## 1. Disconnect Detection

### 1.1 Peer Timeout (~45 seconds)

From the protocol specification in [protocol-reference.md](../protocol/protocol-reference.md):

> Clients that stop sending packets are disconnected after approximately 45 seconds.

The server tracks when each peer last sent data. If no packets (including keepalives) are received within the timeout window, the server considers the peer lost and initiates disconnect cleanup. This is the most common disconnect path — it covers network failures, client crashes, and ungraceful process termination.

Keepalive messages (transport type 0x00) are sent approximately every **5 seconds** (whenever no other data has been sent to the peer within 5 seconds). With a 45-second timeout, this means 9 missed keepalive cycles before the timeout fires. See [timing-constants.md](../protocol/timing-constants.md) for the complete timing reference.

### 1.2 Graceful Disconnect (Transport Message 0x05)

The transport layer includes a dedicated Disconnect message type (0x05, as documented in [transport-layer.md](../protocol/transport-layer.md)). When a client cleanly exits (menu quit, ALT+F4 with clean shutdown), it sends a transport-level 0x05 DisconnectMessage. This allows the server to immediately begin cleanup rather than waiting for the timeout.

**Wire format** (verified from captured disconnect, 2026-02-19):
```
[0x05][payload: 9 bytes]
```

The disconnect message is multiplexed with other transport messages (typically stale ACKs from the ACK-outbox bug) in a single UDP packet. See Section 7 for the full captured packet.

The graceful disconnect reaches the same cleanup path as the timeout, but without the ~45-second delay.

### 1.3 Boot/Kick (Host-Initiated)

The server can forcibly disconnect a player. This is triggered by:
- **Anti-cheat**: Subsystem hash mismatch (the hash field in StateUpdate position data, see [protocol-reference.md Section 8](../protocol/protocol-reference.md#8-stateupdate-deep-dive-opcode-0x1c))
- **Host action**: Manual kick from the lobby UI

The server sends a boot message to the target peer, then performs the same cleanup as the other disconnect paths.

---

## 2. Messages to the Remaining Clients

### 2.1 The Goodbye (Transport 0x05) or Boot (Transport 0x04)

The host passes the goodbye on to every other player, numbered and repeated until acknowledged like the introductions: `[player number][ip:4]`. After a timeout there is no goodbye to pass on, and it sends everybody a boot instead: `[reason 1 = timed out][player number]`.

A client whose own number is in it, or the host's (1) in a goodbye, leaves the game. For any other number it takes that player off its list, and deletes the entry 15 seconds later **by number**. A player who comes back sooner must therefore have a different number.

### 2.2 The Ship

If the leaver has a ship, the host destroys its hull. Everything after that is as in any death without a killer: ObjectExploding (0x06), the score message (0x36) with one more death for the leaver, and the events of the systems that were on the repair list. The wreck burns for its usual 5 to 15 seconds. There is no DestroyObject (0x14).

A player without a ship just goes: neither 0x18 nor a death.

### 2.3 DeletePlayerAnim (Opcode 0x18)

Displays a floating "Player X has left" text notification on all remaining clients.

```
Offset  Size  Type    Field
------  ----  ----    -----
0       1     u8      opcode = 0x18
1       var   stream  player_name + animation_data
```

The client receiving this message creates a temporary floating text element displaying the player's name with a departure message. The text template is loaded from the `data/TGL/Multiplayer.tgl` resource file under the key `"Delete Player"`, and the animation displays for approximately 5 seconds.

**Client crash risk**: The stock client performs **no validation** on the TGL resource lookup result before passing it to a string conversion function. If `data/TGL/Multiplayer.tgl` is missing, corrupt, or does not contain the `"Delete Player"` entry, the client will crash with an access violation. The same vulnerability exists in the "New Player" join notification handler, which uses the same TGL file but looks up the `"New Player"` entry. An OpenBC reimplementation must validate TGL lookup results in both paths. See [../wire-formats/delete-player-anim-wire-format.md](../wire-formats/delete-player-anim-wire-format.md) for details.

Sent before the explosion, and only if the leaver had a ship (or its wreck still burns).

---

## 3. Python Layer Cleanup

All four multiplayer mission scripts (`Mission1.py` through `Mission5.py`, excluding `Mission4.py` which doesn't exist) contain identical `DeletePlayerHandler` functions. These are readable Python source files in `scripts/Multiplayer/Episode/`:

```python
def DeletePlayerHandler(TGObject, pEvent):
    import Mission1Menus

    # We only handle this event if we're still connected.
    # If we've been disconnected, then we don't handle this
    # event since we want to preserve the score list to
    # display as the end game dialog.
    pNetwork = App.g_kUtopiaModule.GetNetwork()
    if (pNetwork):
        if (pNetwork.GetConnectStatus() == App.TGNETWORK_CONNECTED
            or pNetwork.GetConnectStatus() == App.TGNETWORK_CONNECT_IN_PROGRESS):
            # We do not remove the player from the dictionary.
            # This way, if the player rejoins, his score will
            # be preserved.

            # Rebuild the player list since a player was removed.
            Mission1Menus.RebuildPlayerList()
    return
```

### Design Decisions Visible in the Code

1. **Score preservation**: The handler intentionally does NOT remove the disconnected player from score dictionaries. The original developer comments explain this is so "if the player rejoins, his score will be preserved." A reimplementation should preserve scores on disconnect to maintain behavioral compatibility.

2. **Connection guard**: The handler only runs if the network is still connected. During game-end scenarios where the network is being torn down, it skips cleanup to preserve the final scoreboard for the end-game dialog. This prevents a race condition where the score display is corrupted during shutdown.

3. **Minimal cleanup**: Only `RebuildPlayerList()` is called. The Python layer does not need to remove game objects (the host does that by destroying the ship).

---

## 4. Complete Disconnect Sequence

Reconstructed from protocol structure, script behavior, and transport layer observations:

### 4.1 Timeout Disconnect (Most Common)

```
Time 0s:     Player stops sending packets (network failure, crash, etc.)
             Server continues sending StateUpdates and keepalives

Time ~45s:   Server detects the timeout and tells the remaining clients (all reliable):

             1. Transport 0x04: boot, reason 1, with the player's number
             2. 0x18: "Player X has left"
             3. 0x06: the ship explodes
             4. 0x36: one more death for the leaver
             5. 0x06: events of systems that were on the repair list

             The clients call RebuildPlayerList(); the leaver is off the list.
             The seat is free at once, the number not for 15 seconds.
```

### 4.2 Graceful Disconnect

Same as timeout, but at once, and with the goodbye (0x05) passed on in place of the boot. See Section 7 for the verified wire sequence.

### 4.3 Boot/Kick

Same as timeout, but triggered by the host sending a boot message to the target peer. The target peer also receives notification that it was kicked.

---

## 5. Implementation Notes

### 5.1 Player Numbers and Seats

A player's number (`GetNetID()`, in chat, scores, the ship's create message and the first byte of each packet) is not the seat. The original gives out 2 to 126, always the next free one, and frees a number 15 seconds after its player left. In the recorded runs the second player was 3, left, and came back as 4. The ship's object ID follows the **seat** and was the same as before.

OpenBC does the same with 2 to 110; those refused at the door get 111 to 126.

### 5.2 Score on Rejoin

The scripts keep the score of a player who leaves, "if the player rejoins, his score will be preserved". They keep it by number, though, and a returning player has a new one, so on the original the score starts at zero again.

OpenBC does what was meant and gives a returning player the old score back, by name. This differs from the original on purpose (decided 2026-12-27).

### 5.3 DeletePlayerUI (0x17)

Sent when a player joins, with the event code for a new player, to everybody. It has never been seen at a leave.

### 5.4 Timeout Value

The 45-second timeout is verified from protocol analysis. The keepalive send interval is **5.0 seconds** (sent when no other data has been sent to a peer within 5s), giving 9 missed keepalive cycles before the timeout fires. An implementation must use this timeout value to maintain compatibility with stock clients. See [timing-constants.md](../protocol/timing-constants.md) for the complete timing reference.

---

## 6. What's NOT on the Wire

Some aspects of the disconnect flow are handled entirely within the engine and leave no wire-observable evidence:

- **Peer array management**: The server's internal tracking of connected peers is invisible on the wire
- **Event dispatch**: The internal event system that triggers cleanup handlers is engine-internal
- **Memory cleanup**: Freeing per-player allocations, network buffers, etc.
- **GameSpy update**: The server updates its `numplayers` and `player_N` fields in the GameSpy response (observable via `\status\` queries, but no trace captures this)

---

## 7. Verified Graceful Disconnect Sequence (2026-02-19)

A graceful disconnect was captured in a stock dedicated server loopback trace on 2026-02-19. Session duration: ~91 seconds (connect at 11:37:53, disconnect at 11:39:24).

### 7.1 Disconnect Packet (Client → Server)

```
UDP payload (20 bytes, decrypted):
  0000: 02 03 05 0A C0 02 00 02 0A 0A 0A EF 01 27 00 00  |.............'..|
  0010: 01 28 00 00                                      |.(..|

Decoded:
  peer_id = 0x02 (client)
  msg_count = 3

  [msg 0] type=0x05 DisconnectMessage, payload=9 bytes
  [msg 1] type=0x01 ACK seq=39 (stale, from ACK-outbox accumulation bug)
  [msg 2] type=0x01 ACK seq=40 (stale)
```

**Key observations**:
- Transport type is **0x05**, not 0x06 (corrected from earlier documentation)
- The disconnect is multiplexed with stale ACK entries in a single UDP packet
- The disconnect payload is 9 bytes: `[0A C0 02 00 02 0A 0A 0A EF]` (content meaning TBD)

### 7.2 Server Response

The server responds with an ACK for the disconnect message:

```
UDP payload (6 bytes):
  01 01 01 02 00 02

Decoded:
  peer_id = 0x01 (server)
  msg_count = 1
  [msg 0] type=0x01 ACK seq=2 (low-type, for the disconnect message)
```

The server retransmits this ACK **7 times** at ~0.67-second intervals over 4 seconds. This is the ACK-outbox accumulation bug — the server's ACK for the disconnect is never removed from its outbox, so it retransmits until the peer cleanup removes the peer entry entirely.

### 7.3 GameSpy Notification

After ACK retransmission stops:
```
\heartbeat\0\gamename\bcommander\statechanged\1
```

Sent to the master server at 81.205.81.173:27900. This is the message the original sends once when the host closes its game. It is not sent when a player leaves.

### 7.4 Complete Timeline

```
11:39:21.416  Last game data from server (PythonEvent seq=39, seq=40)
11:39:21.419  Client ACKs for seq=39, seq=40 (first send)
11:39:22.085  Client retransmits stale ACKs (ACK-outbox bug)
11:39:22.753  Client retransmits again
11:39:24.851  Client sends DISCONNECT (type 0x05) + 2 stale ACKs
11:39:24.854  Server ACKs disconnect (seq=2)
11:39:25.519  Server retransmits ACK (×1)
    ... 5 more retransmits at ~0.67s intervals ...
11:39:28.855  Last ACK retransmit (×7)
11:39:29.016  GameSpy heartbeat with statechanged=1
```

**Total time**: ~4.2 seconds from disconnect to GameSpy notification. The ~3.4-second gap between last game data and the disconnect message is the client's shutdown sequence.

### 7.5 Implementation Notes

- A reimplementation should handle the disconnect message arriving **multiplexed** with other transport messages in the same packet. Process all messages in the packet normally — ACKs, data messages, then the disconnect.
- The server should ACK the disconnect (it's a reliable low-type message) but does NOT need to retransmit the ACK 7 times. The stock behavior of endless retransmission is the ACK-outbox bug, not intentional protocol design.
- After processing the disconnect, trigger the same cleanup path as a timeout disconnect (pass the goodbye on, tell of the leaver, lose the ship).
- Send no GameSpy heartbeat when a player leaves. `statechanged=1` belongs to closing the server.

---

## Summary

| Property | Value |
|----------|-------|
| Disconnect detection | Timeout (~45s), graceful (transport 0x05), or kick |
| Messages to the others | transport 0x05 (or 0x04 after a timeout), 0x18, then the ship's end: 0x06, 0x36 |
| Delivery | All reliable (ACK required from each remaining client) |
| Python behavior | RebuildPlayerList() only; scores preserved for rejoin |
| Score persistence | Meant to survive, but kept under the old number: a returning player starts at zero. OpenBC gives it back |
| DeletePlayerUI (0x17) | Only at a join |
| Trace evidence | **Graceful disconnect captured** (2026-02-19, stock-dedi loopback, transport 0x05) |
| Primary source | Wire trace verification + readable Python mission scripts |
