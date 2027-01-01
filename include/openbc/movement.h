#ifndef OPENBC_MOVEMENT_H
#define OPENBC_MOVEMENT_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* StateUpdate dirty flags */
#define BC_DIRTY_POS_ABS     0x01
#define BC_DIRTY_POS_DELTA   0x02
#define BC_DIRTY_FWD         0x04
#define BC_DIRTY_UP          0x08
#define BC_DIRTY_SPEED       0x10
#define BC_DIRTY_SUBSYS      0x20
#define BC_DIRTY_CLOAK       0x40

/* Advance ship position: pos += fwd * speed * engine_efficiency * dt */
void bc_ship_move_tick(bc_ship_state_t *ship, f32 engine_efficiency, f32 dt);

/* Fly the server's copy of a player's ship after the one that player reported
 * (ship->told). engine_power, from bc_ship_engine_power(), scales the limits of
 * the class. The original host does the same, so that its copy trails a turning
 * ship by several units and tens of degrees. */
/* How fast a living ship without engines slows, units a second squared. */
#define BC_DRIFT_SLOWING 0.1f

/* Far beyond any map, stock or mod: a reported place past this is refused before it is
 * stored, because the gap between two near-float-max places overflows to infinity and
 * the follow step then makes the position NaN. Ordinary play is within tens of thousands
 * of units, so nothing real is turned away. */
#define BC_POS_LIMIT 1.0e9f

void bc_ship_follow_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         f32 engine_power, f32 dt);

/* Rotate ship forward vector toward a target position.
 * Turn rate clamped by cls->max_angular_velocity. */
void bc_ship_turn_toward(bc_ship_state_t *ship,
                         const bc_ship_class_t *cls,
                         bc_vec3_t target, f32 dt);

/* Set ship speed, clamped to [0, cls->max_speed] */
void bc_ship_set_speed(bc_ship_state_t *ship,
                       const bc_ship_class_t *cls,
                       f32 speed);

/* Build a StateUpdate packet by comparing current vs prev state.
 * Returns bytes written, or -1 on error. */
int bc_ship_build_state_update(const bc_ship_state_t *cur,
                               const bc_ship_state_t *prev,
                               f32 game_time,
                               u8 *buf, int buf_size);

/* --- Vec3 math helpers --- */
f32       bc_vec3_dot(bc_vec3_t a, bc_vec3_t b);
f32       bc_vec3_len(bc_vec3_t v);
bc_vec3_t bc_vec3_normalize(bc_vec3_t v);
bc_vec3_t bc_vec3_cross(bc_vec3_t a, bc_vec3_t b);
/* v turned about `by`'s direction through its length, in radians */
bc_vec3_t bc_vec3_turned(bc_vec3_t v, bc_vec3_t by);

/* Rotation (w, x, y, z) taking a ship's own axes, forward +Y and up +Z, to these. */
void bc_axes_to_quat(bc_vec3_t fwd, bc_vec3_t up, f32 q[4]);

/* The original's RandomOrientation for a new object, from what it draws: three numbers
 * of 0 to 1999 and an angle. It takes 1000 from each and converts the result as
 * unsigned, so a part below zero comes out near 2^32 and outweighs the others. */
void bc_random_orientation(const u32 drawn[3], f32 angle, bc_vec3_t *fwd, bc_vec3_t *up);
bc_vec3_t bc_vec3_sub(bc_vec3_t a, bc_vec3_t b);
bc_vec3_t bc_vec3_add(bc_vec3_t a, bc_vec3_t b);
bc_vec3_t bc_vec3_scale(bc_vec3_t v, f32 s);
/* True when every component is a real number (not NaN or infinity). Both ship
 * integrators check a step's result with this, so a bad number is never stored or
 * sent on to the players. */
bool      bc_vec3_finite(bc_vec3_t v);
f32       bc_vec3_dist(bc_vec3_t a, bc_vec3_t b);

#endif /* OPENBC_MOVEMENT_H */
