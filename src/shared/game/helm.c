#include "openbc/helm.h"

#include <math.h>
#include <string.h>

#define LONGEST_STEP 1.0f
#define PLAN_OVER    1e-4f      /* less left of a turn's plan than this is none */

static const bc_vec3_t NONE = { 0.0f, 0.0f, 0.0f };

bc_helm_limits_t bc_helm_limits(const bc_ship_class_t *cls, f32 engine_power)
{
    return (bc_helm_limits_t){ cls->max_speed * engine_power, cls->max_accel * engine_power,
                               cls->max_angular_velocity * engine_power,
                               cls->max_angular_accel * engine_power };
}

void bc_helm_impulse(bc_helm_t *helm, f32 impulse, bc_vec3_t along, bool in_ship)
{
    helm->impulse = impulse < -1.0f ? -1.0f : impulse > 1.0f ? 1.0f : impulse;
    helm->along = along;
    helm->in_ship = in_ship;
}

void bc_helm_speed(bc_helm_t *helm, bc_helm_limits_t can, f32 speed, bc_vec3_t along, bool in_ship)
{
    bc_helm_impulse(helm, can.speed > 0.0f ? speed / can.speed : 0.0f, along, in_ship);
}

static bc_vec3_t at_most(bc_vec3_t v, f32 most)
{
    const f32 size = bc_vec3_len(v);
    return size > most ? bc_vec3_scale(v, most / size) : v;
}

/* What it needs at the start and the end of a turn that takes so long */
static void plan(bc_vec3_t turn, bc_vec3_t spin, f32 time, bc_vec3_t *from, bc_vec3_t *to)
{
    *from = bc_vec3_scale(bc_vec3_sub(bc_vec3_scale(turn, 6.0f / time), bc_vec3_scale(spin, 4.0f)),
                          1.0f / time);
    *to = bc_vec3_sub(bc_vec3_scale(spin, -2.0f / time), *from);
}

f32 bc_helm_turn(bc_helm_t *helm, bc_helm_limits_t can, bc_vec3_t spin_now, bc_vec3_t turn)
{
    f32 low = 0.0f, high = 30.0f, time = 5.0f;
    bc_vec3_t from, to;
    do {
        plan(turn, spin_now, time, &from, &to);
        if (bc_vec3_len(from) > can.spin_accel || bc_vec3_len(to) > can.spin_accel) low = time;
        else high = time;
        time = 0.5f * (low + high);
    } while (high - low > 0.0625f);
    plan(turn, spin_now, high, &from, &to);
    helm->spin_from = at_most(from, can.spin_accel);
    helm->spin_to = at_most(to, can.spin_accel);
    helm->spin_for = high;
    helm->steady = false;
    return high;
}

void bc_helm_spin(bc_helm_t *helm, bc_vec3_t spin)
{
    helm->spin = spin;
    helm->steady = true;
}

static f32 angle_of(f32 cosine)
{
    return acosf(cosine > 1.0f ? 1.0f : cosine < -1.0f ? -1.0f : cosine);
}

bc_vec3_t bc_turn_to(bc_vec3_t from, bc_vec3_t to, bc_vec3_t up)
{
    const bc_vec3_t axis = bc_vec3_normalize(bc_vec3_cross(from, to));
    return bc_vec3_scale(bc_vec3_len(axis) > 0.0f ? axis : up, angle_of(bc_vec3_dot(from, to)));
}

bc_vec3_t bc_turn_to_both(bc_vec3_t from, bc_vec3_t from_up, bc_vec3_t to, bc_vec3_t to_up,
                          bc_vec3_t up)
{
    const bc_vec3_t first = bc_turn_to(from, to, from_up);
    const bc_vec3_t second = bc_turn_to(bc_vec3_turned(from_up, first), to_up, to);
    /* The two in one, by their half angles */
    const f32 a = 0.5f * bc_vec3_len(first), b = 0.5f * bc_vec3_len(second);
    const bc_vec3_t p = bc_vec3_scale(bc_vec3_normalize(first), sinf(a));
    const bc_vec3_t q = bc_vec3_scale(bc_vec3_normalize(second), sinf(b));
    const f32 w = cosf(a) * cosf(b) - bc_vec3_dot(q, p);
    const bc_vec3_t axis = bc_vec3_normalize(bc_vec3_add(bc_vec3_add(
        bc_vec3_scale(p, cosf(b)), bc_vec3_scale(q, cosf(a))), bc_vec3_cross(q, p)));
    return bc_vec3_scale(bc_vec3_len(axis) > 0.0f ? axis : up, 2.0f * angle_of(w));
}

bc_vec3_t bc_predicted(bc_vec3_t pos, bc_vec3_t vel, bc_vec3_t accel, f32 seconds)
{
    return bc_vec3_add(pos, bc_vec3_add(bc_vec3_scale(vel, seconds),
                                        bc_vec3_scale(accel, 0.5f * seconds * seconds)));
}

/* A direction as seen from the ship: right, ahead, up */
static bc_vec3_t in_world(const bc_ship_state_t *ship, bc_vec3_t v)
{
    const bc_vec3_t right = bc_vec3_cross(ship->fwd, ship->up);
    return bc_vec3_add(bc_vec3_scale(right, v.x),
                       bc_vec3_add(bc_vec3_scale(ship->fwd, v.y), bc_vec3_scale(ship->up, v.z)));
}

/* Turning, with the angular acceleration going evenly from one to the other */
static void spin_step(bc_ship_state_t *ship, bc_helm_t *helm, f32 dt)
{
    const bc_vec3_t from = helm->spin_from;
    bc_vec3_t to = from;
    if (helm->spin_for > 0.0f)
        to = bc_vec3_add(from, bc_vec3_scale(bc_vec3_sub(helm->spin_to, from), dt / helm->spin_for));
    const bc_vec3_t change = bc_vec3_sub(to, from);
    const bc_vec3_t by = bc_vec3_add(bc_vec3_scale(ship->spin, dt), bc_vec3_add(
        bc_vec3_scale(from, 0.5f * dt * dt), bc_vec3_scale(change, dt * dt / 6.0f)));
    ship->spin = bc_vec3_add(ship->spin, bc_vec3_scale(bc_vec3_add(from, to), 0.5f * dt));
    helm->spin_from = to;
    helm->spin_for -= dt;
    if (helm->spin_for < PLAN_OVER) {
        helm->spin_from = helm->spin_to = NONE;
        helm->spin_for = 0.0f;
    }
    ship->fwd = bc_vec3_normalize(bc_vec3_turned(ship->fwd, by));
    ship->up = bc_vec3_turned(ship->up, by);
    ship->up = bc_vec3_normalize(bc_vec3_sub(
        ship->up, bc_vec3_scale(ship->fwd, bc_vec3_dot(ship->up, ship->fwd))));
}

void bc_helm_step(bc_ship_state_t *ship, bc_helm_t *helm, bc_helm_limits_t can,
                  bc_helm_state_t state, f32 dt)
{
    if (dt <= 0.0f) return;
    if (dt > LONGEST_STEP) dt = LONGEST_STEP;
    const bc_vec3_t along = helm->in_ship ? in_world(ship, helm->along) : helm->along;
    if (state == BC_HELM_DYING) {
        ship->accel = helm->spin_from = helm->spin_to = NONE;
        helm->spin_for = 0.0f;
    } else if (state == BC_HELM_NO_ENGINES) {
        ship->accel = at_most(bc_vec3_scale(ship->vel, -1.0f), BC_DRIFT_SLOWING);
    } else {
        ship->accel = at_most(bc_vec3_sub(bc_vec3_scale(along, can.speed * helm->impulse), ship->vel),
                              can.accel);
        if (helm->steady) {
            helm->spin_from = helm->spin_to =
                at_most(bc_vec3_sub(helm->spin, ship->spin), can.spin_accel);
            helm->spin_for = 0.0f;
        }
    }
    ship->pos = bc_predicted(ship->pos, ship->vel, ship->accel, dt);
    ship->vel = bc_vec3_add(ship->vel, bc_vec3_scale(ship->accel, dt));
    const f32 first = helm->spin_for;
    if (first > 0.0f && first < dt) {               /* the turn is over in the middle of it */
        spin_step(ship, helm, first);
        spin_step(ship, helm, dt - first);
    } else spin_step(ship, helm, dt);
    ship->speed = bc_vec3_len(ship->vel);
    if (bc_vec3_dot(ship->fwd, along) < 0.0f) ship->speed = -ship->speed;
    /* Never let a NaN or infinity survive a step: it would be stored and sent to every
     * player, and poison the server's own distance and facing tests. A script can hand
     * the helm a way or a spin that is not a real number (a point that overflowed a Scale,
     * then a Subtract), and the turn and thrust math has no bound of its own. If a step
     * turns one out, hold the ship at the last place and heading the player was told of and
     * stop it, as the follow tick does. Ordinary play never trips this. */
    if (!bc_vec3_finite(ship->pos) || !bc_vec3_finite(ship->vel) || !bc_vec3_finite(ship->spin) ||
        !bc_vec3_finite(ship->fwd) || !bc_vec3_finite(ship->up) || !isfinite(ship->speed)) {
        ship->pos = ship->told.pos;
        ship->fwd = ship->told.fwd;
        ship->up = ship->told.up;
        ship->vel = ship->accel = ship->spin = NONE;
        ship->speed = 0.0f;
        helm->along = helm->spin = helm->spin_from = helm->spin_to = NONE;
        helm->spin_for = 0.0f;
    }
}
