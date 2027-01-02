#include "openbc/torpedo_tracker.h"
#include "openbc/ship_state.h"
#include "openbc/movement.h"
#include "openbc/log.h"
#include "openbc/telemetry.h"
#include <string.h>
#include <math.h>

void bc_torpedo_mgr_init(bc_torpedo_mgr_t *mgr)
{
    memset(mgr, 0, sizeof(*mgr));
}

/* Direction to where the target will be when a torpedo gets there. */
static bc_vec3_t lead(bc_vec3_t from, f32 speed, const bc_torpedo_target_t *target)
{
    f32 time = speed > 0.0f ? bc_vec3_dist(target->point, from) / speed : 0.0f;
    bc_vec3_t vel = bc_vec3_add(target->vel, bc_vec3_scale(target->accel, 0.5f * time));
    bc_vec3_t there = bc_vec3_add(target->point, bc_vec3_scale(vel, time));
    return bc_vec3_normalize(bc_vec3_sub(there, from));
}

/* Turn a unit vector toward another by at most limit radians.
 *
 * The original measures the turn as the arc cosine of the two unit vectors' dot product in
 * single precision. Near parallel that reads nought (below about 0.00025 rad) or moves in
 * coarse steps, so a torpedo stops correcting a little off its aim: 0.1 units at 400 away,
 * which decides whether it passes under a small ship. The volatile makes every platform
 * round where the original does. */
static bc_vec3_t turn_to(bc_vec3_t dir, bc_vec3_t want, f32 limit)
{
    const double dot = (double)dir.x * want.x + (double)dir.y * want.y + (double)dir.z * want.z;
    volatile f32 along = (f32)dot;
    if ((double)along < dot) along = nextafterf(along, 2.0f);
    if (along >= 1.0f) return dir;
    f32 angle = along > -1.0f ? (f32)acos((double)along) : (f32)acos(-1.0);
    bc_vec3_t side = bc_vec3_sub(want, bc_vec3_scale(dir, along));
    f32 across = bc_vec3_len(side);
    if (angle > limit) angle = limit;
    if (across < 1e-6f) {       /* straight behind: any way round will do */
        if (along > 0.0f) return dir;
        bc_vec3_t axis = fabsf(dir.z) < 0.9f ? (bc_vec3_t){ 0.0f, 0.0f, 1.0f }
                                             : (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
        side = bc_vec3_cross(dir, axis);
        across = bc_vec3_len(side);
    }
    return bc_vec3_normalize(bc_vec3_add(
        bc_vec3_scale(dir, cosf(angle)),
        bc_vec3_scale(side, sinf(angle) / across)));
}

static bool is_guided(const bc_projectile_def_t *kind)
{
    return kind->max_angular_accel > 0.0f && kind->guidance_lifetime > 0.0f;
}

bool bc_torpedo_is_brief(const bc_projectile_def_t *kind)
{
    return is_guided(kind) && kind->guidance_lifetime < BC_TORPEDO_BRIEF_GUIDANCE;
}

int bc_torpedo_spawn(bc_torpedo_mgr_t *mgr, const bc_projectile_def_t *kind,
                      int shooter_slot, i32 target_id, bc_vec3_t aim,
                      const bc_torpedo_target_t *target,
                      bc_vec3_t pos, bc_vec3_t dir, f32 speed)
{
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        bc_torpedo_t *t = &mgr->torpedoes[i];
        if (t->active) continue;
        bool guided = is_guided(kind);
        if (!guided && target)
            dir = lead(pos, speed, target);

        t->active = true;
        t->shooter_slot = shooter_slot;
        t->pulse = false;           /* the caller says so */
        t->place = 0;               /* the caller says where it was fired */
        t->net_type = kind->wire_kind ? kind->wire_kind : kind->net_type_id;
        t->shooter_ship = -1;
        t->shooter_number = t->system_len = 0;
        t->target_id = target ? target_id : -1;
        t->aim = aim;
        t->last_seen = target ? target->point : pos;
        t->pos = pos;
        t->dir = dir;
        t->speed = speed;
        t->damage = kind->damage;
        t->damage_radius = kind->damage_radius_factor;
        t->lifetime = kind->lifetime > 0.0f ? kind->lifetime
                                            : BC_TORPEDO_LIFETIME_SEC;
        t->guidance = guided
                    ? kind->guidance_lifetime * BC_TORPEDO_GUIDANCE_FACTOR : 0.0f;
        t->guidance_left = t->guidance;
        t->max_turn = kind->max_angular_accel * BC_TORPEDO_TURN_FACTOR;
        t->brief = bc_torpedo_is_brief(kind);
        t->owed = 0.0f;
        mgr->count++;
        t->trace = 0;
        t->shot = bc_tel_next_shot();
        t->shooter_instance = bc_tel_ship_of(shooter_slot);
        if (bc_tel_on) {
            u64 cause;
            u32 conn;
            bc_tel_cause_get(&cause, &conn);
            t->trace = cause ? cause : bc_tel_new_trace();
            bc_tel_cause(t->trace, conn);
            bc_tel_shot(t->shot, shooter_slot, t->shooter_instance);
            TEL("shot.launch", shooter_slot, TEL_N("id", i), TEL_N("target", t->target_id),
                TEL_N("net_type", t->net_type), TEL_DATA("kind", kind->name),
                TEL_N("x", pos.x), TEL_N("y", pos.y), TEL_N("z", pos.z),
                TEL_N("dx", t->dir.x), TEL_N("dy", t->dir.y), TEL_N("dz", t->dir.z),
                TEL_N("speed", speed), TEL_N("damage", t->damage),
                TEL_N("radius", t->damage_radius), TEL_N("lifetime", t->lifetime),
                TEL_N("guidance", t->guidance));
            bc_tel_shot(0, -1, 0);
            bc_tel_cause(cause, conn);
        }
        return i;
    }
    static bool said;
    if (!said) LOG_WARN("combat", "%d shots are under way: one more will do no damage "
                        "(said once)", BC_MAX_TORPEDOES);
    said = true;
    return -1;
}

bool bc_torpedo_has_room(const bc_torpedo_mgr_t *mgr)
{
    for (int i = 0; i < BC_MAX_TORPEDOES; i++)
        if (!mgr->torpedoes[i].active) return true;
    return false;
}

static void steer(bc_torpedo_t *t, f32 dt, bc_torpedo_target_fn get_target,
                  void *user_data)
{
    bc_torpedo_target_t target;
    if (t->target_id < 0 || t->guidance_left <= 0.0f) return;
    if (get_target && get_target(t->target_id, t->aim, &target, user_data) &&
        bc_places_meet(t->place, target.place)) {
        if (target.cloaked) {
            target.point = t->last_seen;
            target.vel = target.accel = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        }
        t->last_seen = target.point;
        if (bc_vec3_dist(target.point, t->pos) > 1e-3f)
            t->dir = turn_to(t->dir,
                             lead(t->pos, t->speed, &target),
                             t->guidance_left / t->guidance * t->max_turn *
                             /* the original counts a thousandth on a first update */
                             (t->guidance_left >= t->guidance ? 0.001f : dt));
    }
    t->guidance_left -= dt;
}

/* Take a torpedo a piece of its way on, and see what it meets there. Where it is, is told once
 * a step, with the last piece, and where it meets something or ends. */
static void piece(bc_torpedo_mgr_t *mgr, int i, f32 dt, bool last, bc_torpedo_meet_fn meet,
                  bc_torpedo_hit_fn on_hit, void *user_data)
{
    bc_torpedo_t *t = &mgr->torpedoes[i];

    bc_vec3_t from = t->pos;
    t->pos = bc_vec3_add(from, bc_vec3_scale(t->dir, t->speed * dt));
    t->from = from;
    t->lifetime -= dt;

    i32 ship_id = -1;
    bc_vec3_t point = t->pos;
    bool hit = meet && meet(t->shooter_slot, t->shooter_ship, t->place, from, t->pos, &ship_id, &point,
                            user_data);
    if (bc_tel_on) {
        bc_tel_cause(t->trace, 0);
        bc_tel_shot(t->shot, t->shooter_slot, t->shooter_instance);
        if (last || hit || t->lifetime <= 0.0f)
            TEL("shot.state", t->shooter_slot, TEL_N("id", i), TEL_N("target", t->target_id),
                TEL_N("x", t->pos.x), TEL_N("y", t->pos.y), TEL_N("z", t->pos.z),
                TEL_N("dx", t->dir.x), TEL_N("dy", t->dir.y), TEL_N("dz", t->dir.z),
                TEL_N("lifetime", t->lifetime), TEL_N("guidance_left", t->guidance_left));
    }
    bool done = t->lifetime <= 0.0f;
    if (hit) {
        f32 left = on_hit ? on_hit(t, ship_id, point, user_data) : 0.0f;
        /* A planet or a rock (no ship) uses it up. */
        if (ship_id < 0 || left <= 0.0f) done = true;
        else {
            t->damage_radius *= left / t->damage;
            t->damage = left;
        }
    }
    if (bc_tel_on) {
        if (done)
            TEL("shot.end", t->shooter_slot, TEL_N("id", i), TEL_N("hit", hit),
                TEL_S("why", hit ? "hit" : "lifetime over"),
                TEL_N("ship", hit ? ship_id : -1), TEL_N("x", point.x),
                TEL_N("y", point.y), TEL_N("z", point.z));
    }
    if (done) {
        t->active = false;
        mgr->count--;
    }
    if (bc_tel_on) {
        bc_tel_shot(0, -1, 0);
        bc_tel_cause(0, 0);
    }
}

/* Take a torpedo one step on: it is steered once, and goes in pieces no longer in time
 * than a picture of the game (the lab's originals draw 64 a second). A shot through a face that is
 * down has to be found inside the shields to meet the far face, and a fast one crosses a
 * small ship in less than a tick. The way it takes is the same as in one piece. */
static void move(bc_torpedo_mgr_t *mgr, int i, f32 dt, bc_torpedo_target_fn get_target,
                 bc_torpedo_meet_fn meet, bc_torpedo_hit_fn on_hit, void *user_data)
{
    steer(&mgr->torpedoes[i], dt, get_target, user_data);
    int pieces = (int)ceilf(dt / BC_TORPEDO_FINE_STEP - 0.001f);
    if (pieces < 1) pieces = 1;
    for (int n = 0; n < pieces && mgr->torpedoes[i].active; n++)
        piece(mgr, i, dt / (f32)pieces, n == pieces - 1, meet, on_hit, user_data);
}

void bc_torpedo_tick(bc_torpedo_mgr_t *mgr, f32 dt,
                      bc_torpedo_target_fn get_target,
                      bc_torpedo_meet_fn meet,
                      bc_torpedo_hit_fn on_hit,
                      void *user_data)
{
    if (dt <= 0.0f) return;

    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        bc_torpedo_t *t = &mgr->torpedoes[i];
        if (!t->active) continue;

        f32 rest = dt;
        if (t->brief) {
            t->owed += dt;
            while (t->active && t->guidance_left > 0.0f && t->owed >= BC_TORPEDO_FINE_STEP) {
                t->owed -= BC_TORPEDO_FINE_STEP;
                move(mgr, i, BC_TORPEDO_FINE_STEP, get_target, meet, on_hit, user_data);
            }
            if (!t->active || t->guidance_left > 0.0f) continue;
            rest = t->owed;                 /* straight on from here */
            t->owed = 0.0f;
        }
        if (rest > 0.0f) move(mgr, i, rest, get_target, meet, on_hit, user_data);
    }
}
