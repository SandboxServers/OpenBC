# EnterSet Wire Format (Opcode 0x1F)

Only the host sends this message: it tells the other players that a ship has come out of warp, and where.

A stock client never sends it. The original calls it `VERIFY_EXITED_WARP_MESSAGE`; its `VERIFY_ENTER_SET_MESSAGE` is
a different one, [0x1D](objnotfound-requestobj-wire-format.md). This page keeps OpenBC's name, EnterSet.

| | |
|---|---|
| Direction | Host to everybody else (the group `NoMe`) |
| Delivery | Reliable |
| Trigger | A ship enters a set while it is warping, and the set is not the warp itself |

## Wire Format

```
Offset  Size  Type    Field
------  ----  ----    -----
0       1     u8      opcode          0x1F
1       4     i32     objectID        Network object ID of the ship (LE)
5       4     i32     nameLength      Length of the set name, its terminating null counted (LE)
9       var   ascii   setName         nameLength bytes, the last of them 0x00
```

Total size: 9 + nameLength bytes. `Multi1` is 16 bytes with a nameLength of 7.

A sender with no name at all writes a nameLength of 0 and nothing after it.

## Recorded

2026-12-31, scene `places8` (two Sovereigns warping between the places of Albirea), one tapped run on each server:
each sent 6, one to each of the two players for each of the three arrivals, the warping ship's own player among them,
and no client sent one. The bytes were the same on both, for example `1f ffffff3f 09000000 "Albirea1\0"`.

## Who sends it

The one place in the original that writes it is `MultiplayerGame::EnterSetHandler` (`MultiplayerGame.cpp`), which
runs on every "a ship entered a set" event and returns at once on anything but the host. It sends:

- **0x1F** with the set's name, when the ship's warp engine is warping and the set is not `warp`
- **0x1D** (object ID only) when the ship is not warping, which is what every spawn does
- nothing while the ship is in the warp itself

Ships that are not networked are left out.

## What a receiver does

`MultiplayerGame::ReceiveVerifyExitedWarpMessage`, in the same file:

1. Looks the ship up by `objectID`. An unknown one is asked for with [0x1E](objnotfound-requestobj-wire-format.md).
2. A known ship that has a warp engine, is not warping itself and is in another set is moved into the named set.

So the player whose ship it is does nothing with it: that game is still warping the ship itself.

## A client that sends it

No stock client does. The original's receiver does not check that it came from the host, or that the sender owns the
ship: by its source, a host given one would move any named ship that is not warping, and with a set name it does not
know it would take the ship out of its set and go on to use a set that is not there. This is read from the source and
not tried.

OpenBC drops it with a warning and passes nothing on.

## In OpenBC

The server sends it when a ship comes out of warp (`tell_arrival` in `server_dispatch.c`, built by
`bc_build_enter_set`). A stock map's system can have several places to warp between (the scene `places8` does so on Albirea).

## Related Documents

- **[objnotfound-requestobj-wire-format.md](objnotfound-requestobj-wire-format.md)** — Opcodes 0x1D and 0x1E: how a client gets a ship it missed
- **[objcreate-wire-format/](objcreate-wire-format/)** — Object creation wire format (response to 0x1E)
- **[../protocol/protocol-reference.md](../protocol/protocol-reference.md)** — Complete opcode table
