#include "openbc/movement.h"
#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include <math.h>
#include <string.h>

bool bc_vec3_finite(bc_vec3_t v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

/* --- Vec3 helpers --- */

f32 bc_vec3_dot(bc_vec3_t a, bc_vec3_t b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

f32 bc_vec3_len(bc_vec3_t v)
{
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

bc_vec3_t bc_vec3_normalize(bc_vec3_t v)
{
    f32 len = bc_vec3_len(v);
    if (len < 1e-8f) return (bc_vec3_t){0, 0, 0};
    return (bc_vec3_t){v.x / len, v.y / len, v.z / len};
}

bc_vec3_t bc_vec3_cross(bc_vec3_t a, bc_vec3_t b)
{
    return (bc_vec3_t){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

bc_vec3_t bc_vec3_sub(bc_vec3_t a, bc_vec3_t b)
{
    return (bc_vec3_t){a.x - b.x, a.y - b.y, a.z - b.z};
}

bc_vec3_t bc_vec3_add(bc_vec3_t a, bc_vec3_t b)
{
    return (bc_vec3_t){a.x + b.x, a.y + b.y, a.z + b.z};
}

bc_vec3_t bc_vec3_scale(bc_vec3_t v, f32 s)
{
    return (bc_vec3_t){v.x * s, v.y * s, v.z * s};
}

f32 bc_vec3_dist(bc_vec3_t a, bc_vec3_t b)
{
    return bc_vec3_len(bc_vec3_sub(a, b));
}

/* --- Movement --- */

void bc_ship_move_tick(bc_ship_state_t *ship, f32 engine_efficiency, f32 dt)
{
    if (!ship->alive || dt <= 0.0f) return;
    ship->pos = bc_vec3_add(ship->pos, bc_vec3_scale(ship->fwd, ship->speed * engine_efficiency * dt));
}

/* v turned about the direction of `by`, through as many radians as it is long */
bc_vec3_t bc_vec3_turned(bc_vec3_t v, bc_vec3_t by)
{
    f32 angle = bc_vec3_len(by);
    if (angle < 1e-7f) return v;
    bc_vec3_t axis = bc_vec3_scale(by, 1.0f / angle);
    bc_vec3_t out = bc_vec3_scale(v, cosf(angle));
    out = bc_vec3_add(out, bc_vec3_scale(bc_vec3_cross(axis, v), sinf(angle)));
    return bc_vec3_add(out, bc_vec3_scale(axis, bc_vec3_dot(axis, v) *
                                                    (1.0f - cosf(angle))));
}

/* The turn that takes one pair of axes to another, as an axis times an angle */
static bc_vec3_t turn_between(bc_vec3_t fwd, bc_vec3_t up,
                              bc_vec3_t to_fwd, bc_vec3_t to_up)
{
    bc_vec3_t from[3] = { bc_vec3_cross(fwd, up), fwd, up };
    bc_vec3_t to[3] = { bc_vec3_cross(to_fwd, to_up), to_fwd, to_up };
    bc_vec3_t axis = { 0.0f, 0.0f, 0.0f };
    f32 trace = 0.0f;
    for (int i = 0; i < 3; i++) {
        axis = bc_vec3_add(axis, bc_vec3_cross(from[i], to[i]));
        trace += bc_vec3_dot(from[i], to[i]);
    }
    f32 angle = atan2f(bc_vec3_len(axis), trace - 1.0f);
    /* Half a turn: any axis across the nose will do. */
    if (bc_vec3_len(axis) < 1e-5f) axis = angle > 1.0f ? up : axis;
    return bc_vec3_scale(bc_vec3_normalize(axis), angle);
}

/* The angular acceleration to make `turn` and come to rest at its end, in the
 * shortest time (to 1/16 second, at most 30) that keeps within `limit`. */
static bc_vec3_t turn_accel(bc_vec3_t turn, bc_vec3_t spin, f32 limit)
{
    f32 low = 0.0f, high = 30.0f, time = 5.0f;
    while (high - low > 0.0625f) {
        bc_vec3_t start = bc_vec3_scale(
            bc_vec3_sub(bc_vec3_scale(turn, 6.0f / time), bc_vec3_scale(spin, 4.0f)),
            1.0f / time);
        bc_vec3_t end = bc_vec3_sub(bc_vec3_scale(spin, -2.0f / time), start);
        if (bc_vec3_len(start) > limit || bc_vec3_len(end) > limit) low = time;
        else high = time;
        time = 0.5f * (low + high);
    }
    bc_vec3_t accel = bc_vec3_scale(
        bc_vec3_sub(bc_vec3_scale(turn, 6.0f / high), bc_vec3_scale(spin, 4.0f)),
        1.0f / high);
    f32 size = bc_vec3_len(accel);
    return size > limit ? bc_vec3_scale(accel, limit / size) : accel;
}

#define FOLLOW_STEP    0.05f   /* longest step, seconds */
#define FOLLOW_AHEAD   5.0f    /* steers for where the ship will be, seconds */
#define FOLLOW_STILL   0.5f    /* slower than this it just takes the attitude */
#define FOLLOW_CLOSE   0.5f    /* no pull within this distance, unless it has stopped */

static void follow_step(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                        f32 engine_power, f32 dt)
{
    f32 told_speed = ship->told.speed;
    ship->told.pos = bc_vec3_add(ship->told.pos,
                                 bc_vec3_scale(ship->told.fwd, told_speed * dt));
    if (told_speed <= FOLLOW_STILL) {
        ship->fwd = ship->told.fwd;
        ship->up = ship->told.up;
        ship->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    }

    /* The engines */
    f32 top = cls->max_speed * engine_power;
    f32 want = told_speed > top ? top : told_speed < -top ? -top : told_speed;
    f32 most = engine_power > 0.0f ? cls->max_accel * engine_power
             : ship->alive ? BC_DRIFT_SLOWING : 0.0f;      /* a burning ship drifts on */
    bc_vec3_t accel = bc_vec3_sub(bc_vec3_scale(ship->fwd, want), ship->vel);
    f32 size = bc_vec3_len(accel);
    if (size > most) accel = bc_vec3_scale(accel, most / size);
    ship->accel = accel;

    /* The pull: a second's worth closes the gap. The step itself is exact for an
     * acceleration that holds through it, as the original's. */
    ship->pos = bc_vec3_add(ship->pos, bc_vec3_add(bc_vec3_scale(ship->vel, dt),
                                                   bc_vec3_scale(accel, 0.5f * dt * dt)));
    ship->vel = bc_vec3_add(ship->vel, bc_vec3_scale(accel, dt));
    bc_vec3_t gap = bc_vec3_sub(ship->told.pos, ship->pos);
    if (bc_vec3_len(gap) >= FOLLOW_CLOSE || told_speed == 0.0f)
        ship->pos = bc_vec3_add(ship->pos, bc_vec3_scale(gap, dt));

    /* The helm */
    if (told_speed <= FOLLOW_STILL) return;
    bc_vec3_t ahead = bc_vec3_scale(ship->told.fwd, told_speed * FOLLOW_AHEAD);
    bc_vec3_t fwd = bc_vec3_normalize(
        bc_vec3_sub(bc_vec3_add(ship->told.pos, ahead), ship->pos));
    bc_vec3_t right = bc_vec3_normalize(bc_vec3_cross(fwd, ship->told.up));
    bc_vec3_t spin_accel = { 0.0f, 0.0f, 0.0f };
    if (bc_vec3_len(right) > 0.5f) {
        bc_vec3_t turn = turn_between(ship->fwd, ship->up, fwd,
                                      bc_vec3_cross(right, fwd));
        spin_accel = turn_accel(turn, ship->spin, cls->max_angular_accel * engine_power);
    }
    bc_vec3_t by = bc_vec3_add(bc_vec3_scale(ship->spin, dt),
                               bc_vec3_scale(spin_accel, 0.5f * dt * dt));
    ship->spin = bc_vec3_add(ship->spin, bc_vec3_scale(spin_accel, dt));
    ship->fwd = bc_vec3_normalize(bc_vec3_turned(ship->fwd, by));
    ship->up = bc_vec3_turned(ship->up, by);
    ship->up = bc_vec3_normalize(bc_vec3_sub(
        ship->up, bc_vec3_scale(ship->fwd, bc_vec3_dot(ship->up, ship->fwd))));
}

void bc_ship_follow_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         f32 engine_power, f32 dt)
{
    if (dt <= 0.0f || (!ship->alive && ship->dying_time <= 0.0f)) return;
    if (!ship->alive) engine_power = 0.0f;
    if (dt > 1.0f) dt = 1.0f;
    int steps = (int)ceilf(dt / FOLLOW_STEP);
    for (int i = 0; i < steps; i++)
        follow_step(ship, cls, engine_power, dt / (f32)steps);
    /* Never let a NaN or infinity survive a tick: it would be stored and sent to every
     * player in the system, and poison the server's own distance tests. If the step
     * overflowed, hold the ship at the last place it was told and stop it. The input
     * guards keep told.pos within BC_POS_LIMIT, so this is only a last resort. */
    if (!bc_vec3_finite(ship->pos)) {
        ship->pos = ship->told.pos;
        ship->vel = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        ship->speed = 0.0f;
        return;
    }
    ship->speed = bc_vec3_len(ship->vel);
    if (ship->told.speed < 0.0f) ship->speed = -ship->speed;
}

void bc_ship_turn_toward(bc_ship_state_t *ship,
                         const bc_ship_class_t *cls,
                         bc_vec3_t target, f32 dt)
{
    if (!ship->alive) return;

    bc_vec3_t to_target = bc_vec3_sub(target, ship->pos);
    f32 dist = bc_vec3_len(to_target);
    if (dist < 1e-4f) return;

    bc_vec3_t desired = bc_vec3_normalize(to_target);

    /* Angle between current forward and desired */
    f32 dot = bc_vec3_dot(ship->fwd, desired);
    if (dot > 1.0f) dot = 1.0f;
    if (dot < -1.0f) dot = -1.0f;
    f32 angle = acosf(dot);

    if (angle < 1e-5f) return; /* already facing target */

    /* Max turn this tick */
    f32 max_turn = cls->max_angular_velocity * dt;
    if (max_turn <= 0.0f) return;

    f32 t = (angle <= max_turn) ? 1.0f : (max_turn / angle);

    /* Rotation axis */
    bc_vec3_t axis = bc_vec3_cross(ship->fwd, desired);
    f32 axis_len = bc_vec3_len(axis);

    if (axis_len < 1e-8f) {
        /* Vectors are parallel (same or opposite). If opposite, pick arbitrary axis. */
        if (dot < 0.0f) {
            /* 180 degree turn: use up vector as axis */
            axis = ship->up;
        } else {
            return; /* Same direction */
        }
    }
    axis = bc_vec3_normalize(axis);

    /* Slerp-like rotation: rotate fwd by t * angle around axis */
    f32 rot_angle = t * angle;
    f32 c = cosf(rot_angle);
    f32 s = sinf(rot_angle);

    /* Rodrigues' rotation formula: v' = v*cos(a) + (k x v)*sin(a) + k*(k.v)*(1-cos(a)) */
    bc_vec3_t kxv = bc_vec3_cross(axis, ship->fwd);
    f32 kdv = bc_vec3_dot(axis, ship->fwd);

    ship->fwd = bc_vec3_normalize((bc_vec3_t){
        ship->fwd.x * c + kxv.x * s + axis.x * kdv * (1.0f - c),
        ship->fwd.y * c + kxv.y * s + axis.y * kdv * (1.0f - c),
        ship->fwd.z * c + kxv.z * s + axis.z * kdv * (1.0f - c),
    });

    /* Also rotate up vector */
    bc_vec3_t kxu = bc_vec3_cross(axis, ship->up);
    f32 kdu = bc_vec3_dot(axis, ship->up);
    ship->up = bc_vec3_normalize((bc_vec3_t){
        ship->up.x * c + kxu.x * s + axis.x * kdu * (1.0f - c),
        ship->up.y * c + kxu.y * s + axis.y * kdu * (1.0f - c),
        ship->up.z * c + kxu.z * s + axis.z * kdu * (1.0f - c),
    });
}

void bc_ship_set_speed(bc_ship_state_t *ship,
                       const bc_ship_class_t *cls,
                       f32 speed)
{
    if (speed < 0.0f) speed = 0.0f;
    if (speed > cls->max_speed) speed = cls->max_speed;
    ship->speed = speed;
}

/* --- StateUpdate --- */

int bc_ship_build_state_update(const bc_ship_state_t *cur,
                               const bc_ship_state_t *prev,
                               f32 game_time,
                               u8 *buf, int buf_size)
{
    u8 dirty = 0;

    /* Compare fields to determine dirty flags */
    if (fabsf(cur->pos.x - prev->pos.x) > 0.01f ||
        fabsf(cur->pos.y - prev->pos.y) > 0.01f ||
        fabsf(cur->pos.z - prev->pos.z) > 0.01f) {
        dirty |= BC_DIRTY_POS_ABS;
    }
    if (fabsf(cur->fwd.x - prev->fwd.x) > 0.001f ||
        fabsf(cur->fwd.y - prev->fwd.y) > 0.001f ||
        fabsf(cur->fwd.z - prev->fwd.z) > 0.001f) {
        dirty |= BC_DIRTY_FWD;
    }
    if (fabsf(cur->up.x - prev->up.x) > 0.001f ||
        fabsf(cur->up.y - prev->up.y) > 0.001f ||
        fabsf(cur->up.z - prev->up.z) > 0.001f) {
        dirty |= BC_DIRTY_UP;
    }
    if (fabsf(cur->speed - prev->speed) > 0.01f) {
        dirty |= BC_DIRTY_SPEED;
    }
    if (cur->cloak_state != prev->cloak_state) {
        dirty |= BC_DIRTY_CLOAK;
    }

    if (dirty == 0) return 0; /* nothing changed */

    /* Build field data */
    u8 field_data[128];
    bc_buffer_t fb;
    bc_buf_init(&fb, field_data, sizeof(field_data));

    if (dirty & BC_DIRTY_POS_ABS) {
        bc_buf_write_f32(&fb, cur->pos.x);
        bc_buf_write_f32(&fb, cur->pos.y);
        bc_buf_write_f32(&fb, cur->pos.z);
        /* No hash bit for now */
        bc_buf_write_bit(&fb, false);
    }
    if (dirty & BC_DIRTY_FWD) {
        bc_buf_write_cv3(&fb, cur->fwd.x, cur->fwd.y, cur->fwd.z);
    }
    if (dirty & BC_DIRTY_UP) {
        bc_buf_write_cv3(&fb, cur->up.x, cur->up.y, cur->up.z);
    }
    if (dirty & BC_DIRTY_SPEED) {
        bc_buf_write_cf16(&fb, cur->speed);
    }
    if (dirty & BC_DIRTY_CLOAK) {
        /* Wire format: WriteBit boolean (1 = shields on/decloaked, 0 = shields off) */
        bc_buf_write_bit(&fb, cur->cloak_state == BC_CLOAK_DECLOAKED);
    }

    return bc_build_state_update(buf, buf_size,
                                  cur->object_id, game_time, dirty,
                                  field_data, (int)fb.pos);
}

void bc_axes_to_quat(bc_vec3_t fwd, bc_vec3_t up, f32 q[4])
{
    bc_vec3_t r = bc_vec3_cross(fwd, up);
    /* Matrix columns: right, forward, up */
    f32 m00 = r.x, m01 = fwd.x, m02 = up.x;
    f32 m10 = r.y, m11 = fwd.y, m12 = up.y;
    f32 m20 = r.z, m21 = fwd.z, m22 = up.z;
    f32 trace = m00 + m11 + m22;
    if (trace > 0.0f) {
        f32 s = sqrtf(trace + 1.0f) * 2.0f;
        q[0] = 0.25f * s;
        q[1] = (m21 - m12) / s;
        q[2] = (m02 - m20) / s;
        q[3] = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        f32 s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        q[0] = (m21 - m12) / s;
        q[1] = 0.25f * s;
        q[2] = (m01 + m10) / s;
        q[3] = (m02 + m20) / s;
    } else if (m11 > m22) {
        f32 s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        q[0] = (m02 - m20) / s;
        q[1] = (m01 + m10) / s;
        q[2] = 0.25f * s;
        q[3] = (m12 + m21) / s;
    } else {
        f32 s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        q[0] = (m10 - m01) / s;
        q[1] = (m02 + m20) / s;
        q[2] = (m12 + m21) / s;
        q[3] = 0.25f * s;
    }
}

static bc_vec3_t turned(bc_vec3_t v, bc_vec3_t axis, f32 angle)
{
    const f32 c = cosf(angle), s = sinf(angle);
    return bc_vec3_add(bc_vec3_add(bc_vec3_scale(v, c),
                                   bc_vec3_scale(bc_vec3_cross(axis, v), s)),
                       bc_vec3_scale(axis, bc_vec3_dot(axis, v) * (1.0f - c)));
}

void bc_random_orientation(const u32 drawn[3], f32 angle, bc_vec3_t *fwd, bc_vec3_t *up)
{
    bc_vec3_t axis = { (f32)(u32)((i32)drawn[0] - 1000), (f32)(u32)((i32)drawn[1] - 1000),
                       (f32)(u32)((i32)drawn[2] - 1000) };
    if (axis.x + axis.y + axis.z <= 0.0f) axis.z = 1.0f;     /* no part is below zero */
    axis = bc_vec3_normalize(axis);
    *fwd = turned((bc_vec3_t){ 0.0f, 1.0f, 0.0f }, axis, angle);
    *up = turned((bc_vec3_t){ 0.0f, 0.0f, 1.0f }, axis, angle);
}
