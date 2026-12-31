# Ship Object Body (class_id = 0x8008)


After the 8-byte object header, ship objects serialize the following fields:

```
Offset  Size  Type      Field               Description
------  ----  ----      -----               -----------
0       1     u8        species_type        Ship type index (see Species Tables below)
1       4     f32       position_x          World X coordinate
5       4     f32       position_y          World Y coordinate
9       4     f32       position_z          World Z coordinate
13      4     f32       orientation_w        Quaternion W component
17      4     f32       orientation_x        Quaternion X component
21      4     f32       orientation_y        Quaternion Y component
25      4     f32       orientation_z        Quaternion Z component
29      3     u8[3]     velocity_dir        Direction of the velocity, a compressed vector
32      4     f32       speed               Length of the velocity (0.0 at spawn)
36      1     u8        player_name_len     Length of player name string
37      var   ascii     player_name         Player display name (NOT null-terminated)
+0      1     u8        set_name_len        Length of star system name string
+1      var   ascii     set_name            Star system name (e.g. "Multi1")
+0      var   data      subsystem_state     Per-subsystem health data (ship-type dependent)
```

All multi-byte numeric fields are little-endian. Offsets after `player_name` are relative since the name is variable-length.

### Field Notes

**species_type**: Indexes into the `SpeciesToShip` table (see below). Determines which ship model, hardpoints, and subsystems are loaded. Values 1-15 are playable ships; 16-45 are NPCs, stations, and asteroids.

**position / orientation**: Spawn location. Orientation is a quaternion (W, X, Y, Z). All floats are IEEE 754 single-precision.

**velocity**: The direction comes first, then the length. A newly spawned ship is at rest, so all seven bytes are zero; a game told of a ship that is under way gets both.

**set_name**: The star system the object spawns into, NOT the ship class name. Maps to `SpeciesToSystem` entries (see below). The ship class is determined solely by `species_type`.

**subsystem_state**: The state of every system in the ship's serialization list, each in the format given in [WriteState formats](../../game-systems/ship-subsystems/03-3-writestate-serialization-formats.md), one byte of health per part (0xFF = whole). A new ship writes `FF` for each system and each of its children; the shield generator adds `64` and six `FF` for its facings, the reactor `FF FF` for its batteries, and a powered system `64`. The `64` is the power setting in percent, and negative while the system is off: a cloaking device writes `9C`, -100. After it a weapon system also writes a bit (is it firing), and a cloaking device too (is it cloaking), packed with those of the systems after it. Torpedoes then add their ammunition slot (`00`), phasers their power level (`01`) and tractor beams their mode (`01`); pulse weapons and cloaking devices add nothing. The length differs from ship to ship with the number of parts.

