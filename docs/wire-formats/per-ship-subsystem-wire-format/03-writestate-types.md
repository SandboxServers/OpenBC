# WriteState Types


Four serialization formats exist for subsystem health data:

| Format | Used By | Bytes (remote ship) | Layout |
|--------|---------|---------------------|--------|
| **Base** | Hull, Bridge | 1 + children | `[condition:u8][child_conditions...]` |
| **Powered** | Sensors, Impulse, Warp, Phasers, Torpedoes, Tractors, Pulse Weapons, Cloak, Repair | 1 + children + 1, and a bit | `[condition:u8][child_conditions...][hasData:bit=1][powerPct:u8]` |
| **Shield** | Shield Generator | 8, and a bit | `[condition:u8][hasData:bit=1][powerPct:u8][shield condition:u8 x6]` |
| **Reactor** | Power Subsystem (reactor/warp core) | 3 | `[condition:u8][mainBattery:u8][backupBattery:u8]` |

- **condition**: health percentage scaled to 0–255 (0xFF = 100%, 0x00 = destroyed)
- **powerPct**: the power setting in percent (0–125)
- **mainBattery/backupBattery**: battery charge level scaled to 0–255
- The `hasData` bits of one window share a byte, up to five to a byte, so a system does not cost a byte of its own for its bit
- The reactor always writes battery bytes regardless of ship ownership
- The shield layout is confirmed for the owner's own ship (`hasData` 0, no `powerPct`, 8 bytes) by a stock capture of 2026-12-26: read as one condition byte, 7 of its 15 distinct health windows do not add up. The form for remote ships follows the spawn message and still needs a capture with two clients. The order of the six shields is assumed to be front, rear, top, bottom, left, right; all six were always `FF`
- Powered subsystems only write power data for remote ships (not the local player's own ship)
- Child subsystems (individual weapons, engines) always use the 1-byte Base format

