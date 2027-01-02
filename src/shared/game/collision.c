#include "openbc/collision.h"
#include "openbc/hull.h"
#include "openbc/movement.h"

#define RESTING 1e-7f   /* squared speed */

static bool resting(const bc_ship_state_t *s)
{
    return bc_vec3_dot(s->vel, s->vel) <= RESTING && bc_vec3_dot(s->spin, s->spin) <= RESTING;
}

/* How the speed of the first ship changes. at is the point they meet, from its middle. */
static bc_vec3_t push(const bc_ship_state_t *s, const bc_ship_class_t *cls,
                      const bc_ship_state_t *other, const bc_ship_class_t *other_cls,
                      bc_vec3_t at, bool touching, f32 dt)
{
    f32 total = cls->mass + other_cls->mass;
    f32 share = total > 0.0f ? 2.0f * other_cls->mass / total : 1.0f;
    if (touching) {
        bc_vec3_t away = bc_vec3_sub(s->pos, other->pos);
        f32 dist = bc_vec3_len(away);
        if (dist < 0.01f) return (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        return bc_vec3_scale(away, (cls->radius + other_cls->radius) * dt * 0.25f * share /
                                       (dist * dist));
    }
    /* The original takes both turns about the middle of this ship. */
    bc_vec3_t own = bc_vec3_add(s->vel, bc_vec3_cross(s->spin, at));
    bc_vec3_t its = bc_vec3_add(other->vel, bc_vec3_cross(other->spin, at));
    return bc_vec3_scale(bc_vec3_sub(its, own), share);
}

static void take(bc_ship_state_t *s, const bc_ship_class_t *cls, bc_vec3_t at,
                 bc_vec3_t change)
{
    s->vel = bc_vec3_add(s->vel, change);
    if (cls->rotational_inertia > 0.0f)
        s->spin = bc_vec3_add(s->spin, bc_vec3_scale(
            bc_vec3_cross(at, change), cls->mass / cls->rotational_inertia));
    s->speed = bc_vec3_len(s->vel) * (s->told.speed < 0.0f ? -1.0f : 1.0f);
}

bool bc_ships_bounce(bc_ship_state_t *a, const bc_ship_class_t *a_cls,
                     bc_ship_state_t *b, const bc_ship_class_t *b_cls,
                     bool *touching, f32 dt)
{
    bc_contact_t unused;
    return bc_ships_collide(a, a_cls, b, b_cls, touching, dt, &unused);
}

bool bc_ships_collide(bc_ship_state_t *a, const bc_ship_class_t *a_cls,
                      bc_ship_state_t *b, const bc_ship_class_t *b_cls,
                      bool *touching, f32 dt, bc_contact_t *contact)
{
    bc_hull_pose_t at_a = { a_cls, a->pos, a->fwd, a->up };
    bc_hull_pose_t at_b = { b_cls, b->pos, b->fwd, b->up };
    bc_vec3_t point;
    bool before = *touching;
    if (!before && resting(a) && resting(b)) return false;
    *touching = bc_hulls_touch(&at_a, &at_b, &point);
    if (!*touching) return false;

    bc_vec3_t from_a = bc_vec3_sub(point, a->pos), from_b = bc_vec3_sub(point, b->pos);
    bc_vec3_t change_a = push(a, a_cls, b, b_cls, from_a, before, dt);
    bc_vec3_t change_b = push(b, b_cls, a, a_cls, from_b, before, dt);
    take(a, a_cls, from_a, change_a);
    take(b, b_cls, from_b, change_b);
    contact->at = point;
    contact->force_a = bc_vec3_len(change_a) * a_cls->mass;
    contact->force_b = bc_vec3_len(change_b) * b_cls->mass;
    return true;
}
