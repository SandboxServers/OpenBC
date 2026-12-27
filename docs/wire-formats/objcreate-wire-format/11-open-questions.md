# Open Questions


- **Reserved bytes**: The 3 bytes after speed are always observed as zero. They may encode initial state flags (cloak, warp, shield status) but this has not been confirmed.
- **Orientation encoding**: Four consecutive floats after position are consistent with a quaternion (W, X, Y, Z), but Euler angles (with one unused float) have not been ruled out.
