/* Four of the orders' helpers the game does itself although a script describes them: whom a
 * ship picks as its target, how it keeps clear of what is in its way, how it shares out its
 * power, and its firing. A script makes them and says what they go by; here is what they do. */
#include "server_script_inside.h"

#include "openbc/hull.h"
#include "openbc/combat.h"
#include "openbc/movement.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/torpedo_tracker.h"

#include <stdio.h>
#include <stdlib.h>

enum { MANY_NATIVES = 256, IN_THE_WAY = 32, HURT_BY = 32, IN_A_TREE = 512,
       THINGS_NEAR = BC_SCRIPT_SHIPS + BC_MAX_BODIES };

#define TARGET_EVERY  5.0f
#define TARGET_IDLE  45.0f                          /* with none there is */
#define NEAR_ENOUGH  30.0f                          /* no nearer one is better for it */
#define REMEMBERED    1.0f
#define LOOKS_AHEAD  10.0f
#define LOOK_STEP     0.5f
#define SHARE_EVERY   3.0f
#define FIRE_EVERY    0.1f
#define USE_RISES     0.05f                         /* of the phasers, a second of firing; it falls half as fast */
#define WORTH_FIRING  1.75f
#define FAR_SHOT     60.0f                          /* seconds a shot flies at most, to be worth it */
#define MOST_POWER    1.25f                         /* of what a system draws as a rule */

typedef struct {
    i32 order;
    bc_script_native_t kind;
    char name[BC_SCRIPT_NAME];                      /* of the target it has; "": none */
    i32 target;
    u32 group_was;
    bool idle;
    struct { i32 ship; f32 share; } hurt[HURT_BY];
    int hurts;
    struct { i32 id; f32 at; } way[IN_THE_WAY];     /* what is in it, and when it was so last */
    int ways;
    f32 power;                                      /* of the engines before it; below 0: as it is */
    /* Of one that fires; `name` is whom at */
    int step;
    int part;                                       /* of the target it aims at; -1: none */
    bool sees, held_back, tell, off;                /* held back: its torpedoes would do too much */
    f32 use, used_at;                               /* of the phasers, 0 to 1 */
    u8 round, rated_in[BC_MAX_SUBSYSTEMS];          /* the target's systems are judged a few at a time */
    f32 rated[BC_MAX_SUBSYSTEMS];
} native;

static native *g_natives;                           /* MANY_NATIVES */
static u8 g_cloaks[BC_SCRIPT_SHIPS];                /* as they were last */
static i32 g_cloak_of[BC_SCRIPT_SHIPS];

bool bc_script_natives_start(void)
{
    bc_script_natives_stop();
    memset(g_cloaks, 0, sizeof(g_cloaks));
    memset(g_cloak_of, 0, sizeof(g_cloak_of));
    g_natives = calloc(MANY_NATIVES, sizeof(*g_natives));
    return g_natives != NULL;
}
void bc_script_natives_stop(void)
{
    free(g_natives);
    g_natives = NULL;
}
static native *native_of(i32 order)
{
    for (int i = 0; i < MANY_NATIVES; i++) if (g_natives[i].order == order) return &g_natives[i];
    return NULL;
}

/* By the name of its class alone, as there: a mod's own version of one is not asked either. */
bc_script_native_t bc_script_native_kind(py_val script)
{
    static const struct { const char *name; bc_script_native_t kind; } LIST[] = {
        { "SelectTarget", BC_NATIVE_TARGET }, { "AvoidObstacles", BC_NATIVE_AVOID },
        { "FireScript", BC_NATIVE_FIRE }, { "ManagePower", BC_NATIVE_POWER },
    };
    for (size_t i = 0; i < COUNT(LIST); i++) if (!strcmp(LIST[i].name, py_class_name(script))) return LIST[i].kind;
    return BC_NATIVE_NONE;
}

static double says(py_vm *vm, py_val script, const char *name, double otherwise)
{
    py_val v;
    return py_there(vm, script, name, &v) && (v.kind == PY_INT || v.kind == PY_FLOAT) ? py_number(v, otherwise) : otherwise;
}

/* A new one for this order; false: raised. */
bool bc_script_native_set(py_vm *vm, bc_script_native_t kind, i32 order, py_val script)
{
    native *it = native_of(order);
    py_val v;
    if (!it) it = native_of(0);
    if (!it) {
        py_raise(vm, "MemoryError", "too many orders");
        return false;
    }
    memset(it, 0, sizeof(*it));
    it->order = order;
    it->kind = kind;
    it->power = -1.0f;
    it->step = -2;
    it->part = -1;
    it->round = 1;
    it->used_at = g_game_time;
    if (kind != BC_NATIVE_TARGET) return true;
    if (!py_there(vm, script, "pTargetGroup", &v) || !bc_script_group_of(v)) {
        py_raise(vm, "TypeError", "it picks out of no group");
        return false;
    }
    it->group_was = bc_script_group_of(v)->version;
    if (py_there(vm, script, "sCurrentTarget", &v)) snprintf(it->name, sizeof(it->name), "%s", py_text(v));
    const bc_script_ship_t *s = bc_script_ship_named(it->name);
    if (s) it->target = s->id;
    return true;
}
void bc_script_native_gone(i32 order)
{
    native *it = order ? native_of(order) : NULL;
    /* One that goes while it keeps clear leaves the engines at their most, as in the game. */
    if (it) memset(it, 0, sizeof(*it));
}

/* --- whom to attack --- */

static bool can_be(const bc_script_ship_t *own, const bc_script_ship_t *s, const bc_ship_state_t **state,
                   const bc_ship_class_t **cls)
{
    if (!s || s->state != HERE || s->id == own->id) return false;
    *state = bc_script_ship_state(s, cls);
    return *state && (*state)->cloak_state != BC_CLOAK_CLOAKED &&
           (!bc_script_ships_in_play() || bc_same_place(*state, &g_peers.peers[own->slot].ship));
}

static f32 rating(py_vm *vm, const native *it, py_val script, const bc_script_ship_t *own, const bc_ship_state_t *ship,
                  const bc_script_ship_t *s, const bc_ship_state_t *state)
{
    const bc_vec3_t off = bc_vec3_sub(state->pos, ship->pos);
    const f32 away = bc_vec3_len(off);
    const bool sets = says(vm, script, "bSetShipTarget", 1.0) != 0.0;
    const bool has = sets ? bc_script_flight(own)->target == s->id : !strcmp(it->name, s->name);
    f32 hurt = 0.0f, wanted = 0.0f, sum = 0.0f;
    for (int i = 0; i < it->hurts; i++) if (it->hurt[i].ship == s->id) hurt = it->hurt[i].share;
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *o = &g_script_ships[i];
        if (o->state != FREE && o->state != LEAVING && o->id != own->id && bc_script_flight(o)->target == s->id) wanted += 1.0f;
    }
    if (away > 0.0f) {
        sum += fminf(1.0f, NEAR_ENOUGH / away) * (f32)says(vm, script, "fDistanceFactor", 1.0);
        sum += bc_vec3_dot(ship->fwd, off) / away * (f32)says(vm, script, "fInFrontFactor", 0.2);
    }
    if (has) sum += (f32)says(vm, script, "fIsTargetFactor", 1.0);
    sum += bc_script_figure_now(s, (bc_script_figure_t){ BC_FIGURE_SHIELD, BC_MAX_SHIELD_FACINGS }) *
           (f32)says(vm, script, "fShieldFactor", -0.2);
    sum += bc_script_weapons_share(s) * (f32)says(vm, script, "fWeaponsFactor", -0.2);
    sum += bc_script_hull_share(s) * (f32)says(vm, script, "fHullFactor", -0.1);
    sum += hurt * (f32)says(vm, script, "fDamageFactor", 1.0);
    return sum + wanted * (f32)says(vm, script, "fPopularityFactor", -1.1);
}

static const bc_script_ship_t *best_target(py_vm *vm, const native *it, py_val script, const bc_script_ship_t *own)
{
    const bc_ship_class_t *cls, *its;
    const bc_ship_state_t *ship = bc_script_ship_state(own, &cls), *state;
    const bc_script_ship_t *best = NULL, *only = NULL;
    f32 most = -1e20f;
    int count = 0;
    py_val group;
    if (!ship || !py_there(vm, script, "pTargetGroup", &group) || !bc_script_group_of(group)) return NULL;
    const py_val names = py_tied(group);
    for (int i = 0; i < py_len(names); i++) {
        const bc_script_ship_t *s = bc_script_ship_named(py_text(py_at(names, i)));
        if (!can_be(own, s, &state, &its)) continue;
        only = s;
        count++;
        const f32 r = rating(vm, it, script, own, ship, s, state);
        if (r > most) { most = r; best = s; }
    }
    return count == 1 ? only : best;
}

/* All below it, and those of the trees it was told of, hear of the new one. */
static bool tell_all(py_vm *vm, i32 order, py_val script, const char *name)
{
    static i32 all[IN_A_TREE];                      /* too much for the stack */
    const bc_orders_t *o = bc_script_orders();
    int count = bc_order_tree(o, order, false, all, IN_A_TREE);
    const py_val target = py_str(vm, name);
    py_val trees;
    if (py_there(vm, script, "lAdditionalSetTargetAITrees", &trees))
        for (int i = 0; i < py_len(trees); i++)
            count += bc_order_tree(o, (i32)py_number(py_at(trees, i), 0.0), false, all + count, IN_A_TREE - count);
    for (int i = 1; i < count; i++) if (!bc_script_order_calls(vm, all[i], "SetTarget", &target, 1)) return false;
    return true;
}

static py_val pick(py_vm *vm, native *it, const bc_script_ship_t *own, py_val script)
{
    const i32 order = it->order;
    const bc_script_ship_t *best = best_target(vm, it, script, own);
    const char *name = best ? best->name : "";
    it->idle = !best;
    if (says(vm, script, "bSetShipTarget", 1.0) != 0.0) bc_script_aim_at(vm, own, best ? best->id : 0);
    if (strcmp(name, it->name)) {
        char told[BC_SCRIPT_NAME];
        snprintf(it->name, sizeof(it->name), "%s", name);
        snprintf(told, sizeof(told), "%s", name);
        it->target = best ? best->id : 0;
        if (best && says(vm, script, "bCallSetTargetFunctions", 1.0) != 0.0 && !tell_all(vm, order, script, told))
            return nothing();
    } else it->target = best ? best->id : 0;
    if (best) return py_int(BC_PS_NORMAL);
    return py_int((i32)says(vm, script, bc_script_flight(own)->target ? "eNoTargetPreprocessStatus"
                                                                     : "eNoTargetNoShipTargetPreprocessStatus",
                            BC_PS_SKIP_DORMANT));
}

/* --- what is in the way --- */

typedef struct { bc_vec3_t dir, vel; f32 blocked, against; } danger;    /* blocked: the cosine */

/* Whether two that move come nearer than `radius` to each other within this step */
static bool meets(bc_vec3_t at, bc_vec3_t step, bc_vec3_t other, bc_vec3_t other_step, f32 radius)
{
    const bc_vec3_t v = bc_vec3_sub(step, other_step), off = bc_vec3_sub(at, other);
    const f32 a = bc_vec3_dot(v, v), b = 2.0f * bc_vec3_dot(off, v), c = bc_vec3_dot(off, off) - radius * radius;
    const f32 part = b * b - 4.0f * a * c;
    if (a <= 0.0f || part < 0.0f) return false;
    const f32 root = sqrtf(part), first = (-b - root) / (2.0f * a), last = (-b + root) / (2.0f * a);
    const f32 when = first >= 0.0f ? first : last;
    return when >= 0.0f && when < 1.0f;
}

static bool in_the_way(const bc_ship_state_t *ship, f32 room, const bc_script_thing_t *o)
{
    f32 margin = o->radius;
    if (o->cloaked) return false;
    if (margin > 25.0f) margin = fminf(1.25f * margin, margin + 125.0f);
    if (bc_vec3_len(bc_vec3_sub(ship->pos, o->pos)) < margin + room) return true;
    bc_vec3_t at = ship->pos, other = o->pos;
    for (f32 t = LOOK_STEP; t <= LOOKS_AHEAD; t += LOOK_STEP) {
        const bc_vec3_t next = bc_predicted(ship->pos, ship->vel, ship->accel, t);
        const bc_vec3_t its = bc_predicted(o->pos, o->vel, o->accel, t);
        if (meets(at, bc_vec3_sub(next, at), other, bc_vec3_sub(its, other), room)) return true;
        at = next;
        other = its;
    }
    return false;
}

static bc_vec3_t across(bc_vec3_t v, bc_vec3_t of)
{
    const f32 square = bc_vec3_dot(of, of);
    return bc_vec3_normalize(square > 0.0f ? bc_vec3_sub(v, bc_vec3_scale(of, bc_vec3_dot(v, of) / square)) : v);
}

/* How good this way is, by all that is near; the best is the one the least is against. */
static f32 appeal(const bc_ship_state_t *ship, bc_vec3_t way, const danger *d, int count)
{
    f32 sum = 0.0f;
    for (int i = 0; i < count; i++) {
        const f32 toward = bc_vec3_dot(d[i].dir, way);
        if (toward >= d[i].blocked) { sum += d[i].against * 3.25f; continue; }
        if (bc_vec3_len(d[i].vel) > 0.0625f) {
            sum += (fabsf(bc_vec3_dot(bc_vec3_normalize(d[i].vel), way)) - 0.5f) * d[i].against * 2.0f;
            const f32 side = bc_vec3_dot(across(way, d[i].vel), across(d[i].dir, d[i].vel));
            sum += side >= 0.0f ? (side - 0.5f) * d[i].against * 2.0f : (-1.0f - side) * d[i].against;
        } else sum += ((toward + 1.0f) / (d[i].blocked + 1.0f) - 0.5f) * 2.0f * d[i].against;
        sum += bc_vec3_dot(ship->fwd, way) * d[i].against * -0.25f;
    }
    return sum;
}

static void steer_clear(const bc_script_ship_t *own, const bc_ship_state_t *ship, const bc_script_thing_t *const *things, int count)
{
    danger d[IN_THE_WAY];
    int dangers = 0;
    bc_vec3_t best = ship->fwd;
    f32 most = -INFINITY;
    bool safe = true;
    for (int i = 0; i < count; i++) {
        const bc_vec3_t off = bc_vec3_sub(things[i]->pos, ship->pos);
        const f32 away = bc_vec3_len(off), reach = things[i]->radius + own->radius;
        if (away <= 0.0f) continue;
        d[dangers++] = (danger){ .dir = bc_vec3_scale(off, 1.0f / away), .vel = things[i]->vel, .against = -50.0f / away,
                                 .blocked = away <= reach ? 0.0f : sqrtf(away * away - reach * reach) / away };
    }
    for (int i = 0; i < dangers; i++) {
        const bc_vec3_t away = bc_vec3_scale(d[i].dir, -1.0f);
        const f32 a = appeal(ship, away, d, dangers);
        if (a > most) { most = a; best = away; }
        safe = safe && bc_vec3_dot(d[i].dir, ship->fwd) < d[i].blocked;
    }
    for (int i = 0; i < 27; i++) {
        if (i == 13) continue;                      /* no way at all */
        const bc_vec3_t way = bc_vec3_normalize((bc_vec3_t){ (f32)(i / 9 - 1), (f32)(i / 3 % 3 - 1), (f32)(i % 3 - 1) });
        const f32 a = appeal(ship, way, d, dangers);
        if (a > most) { most = a; best = way; }
    }
    bc_script_turn_toward(own, best);
    bc_script_impulse(own, safe ? 1.0f : 0.0f, (bc_vec3_t){ 0.0f, 1.0f, 0.0f }, true);
}

static py_val avoid(native *it, const bc_script_ship_t *own)
{
    static bc_script_thing_t close[THINGS_NEAR];     /* too much for the stack */
    const bc_script_thing_t *found[IN_THE_WAY];
    int count = 0;
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(own, &cls);
    if (!ship) return py_int(BC_PS_DONE);
    if (bc_script_flight(own)->jumps || !bc_script_engines_work(own)) return py_int(BC_PS_NORMAL);
    const f32 speed = bc_vec3_len(ship->vel);
    const f32 often = speed < 0.1f ? 2.5f : speed > 2.0f ? 4.0f : 2.5f + 1.5f * (speed - 0.1f) / 1.9f;
    const f32 room = own->radius * often;
    const bc_vec3_t then = bc_predicted(ship->pos, ship->vel, ship->accel, LOOKS_AHEAD);
    const f32 look = fmaxf(225.0f, room + bc_vec3_len(bc_vec3_sub(then, ship->pos)));
    const int things = bc_script_things_near(own, close, THINGS_NEAR);
    for (int i = 0; i < things && count < IN_THE_WAY; i++) {
        int k = 0;
        while (k < it->ways && it->way[k].id != close[i].id) k++;
        const bool so = bc_vec3_len(bc_vec3_sub(close[i].pos, then)) - close[i].radius <= look
                        && in_the_way(ship, room, &close[i]);
        if (so && k == it->ways && k < IN_THE_WAY) it->way[it->ways++].id = close[i].id;
        if (so && k < IN_THE_WAY) it->way[k].at = g_game_time;
        if (so || (k < it->ways && g_game_time - it->way[k].at <= REMEMBERED)) found[count++] = &close[i];
    }
    for (int k = it->ways - 1; k >= 0; k--) if (g_game_time - it->way[k].at > REMEMBERED) it->way[k] = it->way[--it->ways];
    if (!count) {
        if (it->power >= 0.0f) bc_script_engine_power(own, it->power);
        it->power = -1.0f;
        return py_int(BC_PS_NORMAL);
    }
    steer_clear(own, ship, found, count);
    const f32 before = bc_script_engine_power(own, 1.25f);
    if (it->power < 0.0f) it->power = before;
    return py_int(BC_PS_SKIP_ACTIVE);
}

/* --- its power --- */

/* Whether a system draws any power now. One that is off or disabled does not, nor does a
 * tractor beam that holds nothing, nor shields that a cloak holds off. */
static bool draws_now(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int i)
{
    const bc_ss_entry_t *e = &cls->ser_list.entries[i];
    if (e->normal_power <= 0.0f || !ship->subsys_enabled[i] || bc_ship_part_disabled(ship, cls, e->hp_index)) return false;
    if (e->format == BC_SS_FORMAT_SHIELD) return bc_cloak_shields_active(ship);
    return e->power_mode != BC_POWER_MODE_BACKUP_FIRST || ship->tractor_beam >= 0;
}

/* What the reactor makes and what the batteries can add is shared out among the systems, the
 * cloak aside. Full batteries give, those below nine tenths get. Nobody gets more than
 * MOST_POWER: what is left over is shared again among the others. One that draws nothing now
 * keeps its share all the same and leaves it unused, so a tractor beam at rest costs a ship
 * some of its speed. */
static void share_power(bc_ship_state_t *ship, const bc_ship_class_t *cls, bool saves)
{
    const bc_ss_list_t *list = &cls->ser_list;
    const f32 has = ship->main_battery, room = cls->main_battery_limit;
    const f32 wanted = room * (saves ? 1.0625f : 0.9f);
    f32 made = cls->power_output, conduit = cls->main_conduit_capacity;
    f32 weight[BC_SS_MAX_ENTRIES], sum = 0.0f;
    if (room <= 0.0f) return;
    if (list->reactor_entry_idx >= 0) {
        const bc_ss_entry_t *reactor = &list->entries[list->reactor_entry_idx];
        const f32 whole = reactor->max_condition > 0.0f
                        ? ship->subsystem_hp[reactor->hp_index] / reactor->max_condition : 1.0f;
        made *= whole;
        conduit *= whole;
    }
    f32 share;
    if (has < wanted) {
        const f32 lacks = 1.0f - has / wanted;                  /* a tenth of what is held back is given */
        share = made * (1.0f - 0.9f * lacks);
    } else {
        const f32 over = (has - wanted) / (room - wanted);
        share = made * (1.0f - over) + over * (fminf(has, conduit) +
                                               fminf(ship->backup_battery, cls->backup_conduit_capacity));
    }
    for (int i = 0; i < list->count; i++) {
        const bc_ss_entry_t *e = &list->entries[i];
        const bool draws = (e->format == BC_SS_FORMAT_POWERED || e->format == BC_SS_FORMAT_SHIELD) &&
                           e->power_mode != BC_POWER_MODE_BACKUP_ONLY;
        f32 most;
        const bc_subsystem_def_t *def = bc_ship_part(cls, e->hp_index, &most);
        const char *type = def ? def->type : "";
        weight[i] = !draws ? 0.0f : !strcmp(type, "sensor") ? 0.25f : !strcmp(type, "warp_engine") ? 0.05f : 1.0f;
        sum += weight[i];
    }
    for (bool again = true; again; ) {
        again = false;
        for (int i = 0; i < list->count; i++) {
            const f32 needs = draws_now(ship, cls, i) ? list->entries[i].normal_power : 0.0f;
            if (weight[i] <= 0.0f) continue;
            f32 part = needs > 0.0f ? share * weight[i] / sum / needs : 0.0f;
            if (part > MOST_POWER) {
                part = MOST_POWER;
                share -= part * needs;
                sum -= weight[i];
                weight[i] = 0.0f;
                again = true;
            }
            bc_ship_set_power(ship, cls, i, (u8)(fmaxf(part, 0.0f) * 100.0f + 0.5f));
        }
    }
}

/* --- its fire --- */

static bool says_so(py_vm *vm, py_val script, const char *name)
{
    py_val v;
    return py_there(vm, script, name, &v) && py_true(vm, v);
}

/* Whether another of its own side is in the way */
static bool friend_between(const bc_script_ship_t *own, const bc_ship_state_t *ship, const bc_script_ship_t *target, bc_vec3_t to)
{
    const py_val side = bc_script_mission_side(own->name);
    const bc_vec3_t line = bc_vec3_sub(to, ship->pos), dir = bc_vec3_normalize(line);
    const f32 len = bc_vec3_len(line);
    for (int i = 0; side.kind && i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        const bc_ship_class_t *cls;
        if (s->state == FREE || s->state == LEAVING || s == own || s == target || !bc_script_in_group(side, s->name)) continue;
        const bc_ship_state_t *it = bc_script_ship_state(s, &cls);
        if (!it || !bc_same_place(it, ship)) continue;
        const bc_vec3_t off = bc_vec3_sub(it->pos, ship->pos);
        const f32 along = fmaxf(0.0f, fminf(len, bc_vec3_dot(off, dir)));
        if (bc_vec3_dist(off, bc_vec3_scale(dir, along)) > s->radius) continue;
        if (!cls->hull.known) return true;
        const bc_vec3_t right = bc_vec3_cross(it->fwd, it->up), a = bc_vec3_scale(off, -1.0f), b = bc_vec3_sub(to, it->pos);
        bc_vec3_t met;
        if (bc_hull_trace(cls, (bc_vec3_t){ bc_vec3_dot(a, right), bc_vec3_dot(a, it->fwd), bc_vec3_dot(a, it->up) },
                          (bc_vec3_t){ bc_vec3_dot(b, right), bc_vec3_dot(b, it->fwd), bc_vec3_dot(b, it->up) }, &met))
            return true;
    }
    return false;
}

/* The best of those judged so far; two more of them each time, and all anew once each has been. */
static int best_part(native *it, const bc_script_ship_t *target, bc_vec3_t from, bool disabled_too, bool disable_first)
{
    u16 parts[BC_MAX_SUBSYSTEMS], due[BC_MAX_SUBSYSTEMS];
    const int count = bc_script_aims(target, 0, !disabled_too, parts, BC_MAX_SUBSYSTEMS);
    bool there[BC_MAX_SUBSYSTEMS] = { false };
    int waiting = 0, best = -1;
    f32 most = -INFINITY;
    for (int i = 0; i < count; i++) there[parts[i]] = true;
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) if (!there[i]) it->rated_in[i] = 0;
    for (int again = 0; again < 2 && count && !waiting; again++) {
        if (again) it->round = it->round == 255 ? 1 : it->round + 1;
        for (int i = 0; i < count; i++) if (it->rated_in[parts[i]] != it->round) due[waiting++] = parts[i];
    }
    for (; waiting > 2; waiting--) {
        const int out = bc_script_random(waiting);
        memmove(&due[out], &due[out + 1], (size_t)(waiting - 1 - out) * sizeof(due[0]));
    }
    for (int i = 0; i < waiting; i++) {
        it->rated_in[due[i]] = it->round;
        it->rated[due[i]] = bc_script_aim_worth(target, due[i], from, disable_first);
    }
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        if (it->rated_in[i] && it->rated[i] > most) { most = it->rated[i]; best = i; }
    return best;
}

/* The first there is of the kinds the script names, the one it puts first before the rest */
static int listed_part(const bc_script_ship_t *target, py_val list, bool disabled_too, bool disable_first)
{
    u16 parts[BC_MAX_SUBSYSTEMS];
    int count = 0, worn = 0;
    double rank = py_number(py_at(py_at(list, 0), 1), 0.0);
    for (int i = 0; i < py_len(list); i++) {
        const py_val one = py_at(list, i);
        const double its = py_number(py_at(one, 1), 0.0);
        if (count && its < rank && (!disable_first || worn < count)) break;
        rank = its;
        const int more = bc_script_aims(target, (i32)py_number(py_at(one, 0), 0.0), !disabled_too, parts + count,
                                        BC_MAX_SUBSYSTEMS - count);
        for (int k = count; k < count + more; k++) worn += bc_script_worn(target, parts[k]);
        count += more;
    }
    for (int i = 0; disable_first && i < count; i++) if (!bc_script_worn(target, parts[i])) return parts[i];
    return count ? parts[0] : -1;
}

static int chosen_part(py_vm *vm, native *it, py_val script, const bc_ship_state_t *ship, const bc_script_ship_t *target)
{
    const bool too = says_so(vm, script, "bAttackDisabledSubsystems"), first = says_so(vm, script, "bDisableFirst");
    py_val list;
    if (py_there(vm, script, "lTargetSubsystems", &list) && py_len(list)) return listed_part(target, list, too, first);
    return says_so(vm, script, "bChooseSubsystemTargets") ? best_part(it, target, ship->pos, too, first) : -1;
}

/* Whether the torpedoes on their way there and those in the tubes would be the end of what is only
 * to be disabled, or of the ship */
static bool too_much(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     const bc_script_ship_t *target, const bc_ship_state_t *its, const bc_ship_class_t *its_cls, int part, bc_vec3_t to)
{
    const bc_projectile_def_t *kind = bc_registry_get_torpedo(&g_registry, cls, ship->torpedo_type);
    const bc_vec3_t off = bc_vec3_sub(to, ship->pos);
    f32 coming = 0.0f, most;
    int count = 0;
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        const bc_torpedo_t *t = &g_torpedoes.torpedoes[i];
        if (t->active && t->target_id == target->id) coming += t->damage;
    }
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *w = &cls->subsystems[i];
        if (strcmp(w->type, "torpedo_tube")) continue;
        if (bc_vec3_dot(off, bc_vec3_sub(bc_combat_ship_to_world(ship, w->direction), ship->pos)) > 0.0f) count += w->max_ready;
    }
    const f32 ours = kind ? kind->damage * (f32)count : 0.0f;
    if (part >= 0 && its->subsystem_hp[part] - ours - coming <= 0.0f) return true;
    for (int i = 0; i < its_cls->ser_list.count; i++) {
        const int hp = its_cls->ser_list.entries[i].hp_index;
        const bc_subsystem_def_t *def = bc_ship_part(its_cls, hp, &most);
        if (def && def->is_critical && its->subsystem_hp[hp] <= ours) return true;
    }
    return false;
}

/* 1 up to `most`, then less, and nothing from half as much again */
static f32 within(f32 v, f32 most)
{
    return v <= 0.0f || v >= 1.5f * most ? 0.0f : v <= most ? 1.0f : 1.0f - v / (1.5f * most);
}
/* The kind of torpedo that does most at such a target, or least if it is to be spared */
static void load_wisely(const bc_script_ship_t *own, const bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 away, f32 speed, bool spare)
{
    int best = -1, kinds = 0;
    f32 most = -INFINITY;
    for (int i = 0; i < BC_MAX_AMMO_TYPES; i++) {
        const bc_projectile_def_t *k = cls->torpedo_types[i] && bc_script_guns_left(own, i) != 0
                                     ? bc_registry_get_torpedo(&g_registry, cls, (u8)i) : NULL;
        if (!k) continue;
        const f32 worth = k->damage - k->power_cost;
        const f32 fast = k->guidance_lifetime > 0.0f || k->launch_speed > 0.0f ? k->max_angular_accel * 4.0f + k->launch_speed : 0.0f;
        const f32 score = spare ? -k->damage : worth * within(away, k->guidance_lifetime * k->launch_speed) * 0.25f + worth * within(speed, fast);
        kinds++;
        if (score > most) { most = score; best = i; }
    }
    if (kinds && ship->torpedo_type != best) bc_script_guns_load(own, best, false);
}

/* Phasers are always fired from near. From afar it takes a weak shield and phasers that have rested. */
static bool worth_phasers(const native *it, const bc_ship_state_t *ship, const bc_ship_class_t *cls, const bc_ship_state_t *its,
                          bc_vec3_t to)
{
    f32 near_ = 0.0f, shield = 1.0f;
    for (int i = 0; i < cls->subsystem_count && near_ <= 0.0f; i++)
        if (!strcmp(cls->subsystems[i].type, "phaser")) near_ = cls->subsystems[i].max_damage_distance;
    const f32 away = bc_vec3_dist(to, ship->pos);
    if (near_ <= 0.0f || away < near_ * 2.0f) return near_ > 0.0f;
    const f32 distance = (near_ * 6.0f - away) / (near_ * 4.0f);
    if (distance < 0.0f) return false;
    if (bc_cloak_shields_active(its)) {
        const int face = bc_combat_shield_facing(its, bc_vec3_sub(ship->pos, its->pos));
        f32 others = 0.0f;
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) if (i != face) others += its->shield_hp[i];
        others /= BC_MAX_SHIELD_FACINGS - 1;
        if (its->shield_hp[face] > others && its->shield_hp[face] > 0.0f) shield = atanf(others / its->shield_hp[face]) / 1.5707964f;
    }
    return shield + it->use + distance > WORTH_FIRING;
}

/* Whether a tube or cannon points at where the target will be when the shot is there */
static bool good_shot(const bc_ship_state_t *ship, const bc_ship_class_t *cls, bc_guns_t which, const bc_ship_state_t *its, bc_vec3_t to, f32 dot)
{
    const char *type = which == BC_GUNS_TUBES ? "torpedo_tube" : "pulse_weapon";
    f32 speed = 0.0f;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, type)) continue;
        const bc_projectile_def_t *k = which == BC_GUNS_TUBES ? bc_registry_get_torpedo(&g_registry, cls, ship->torpedo_type)
                                                              : bc_registry_find_projectile(&g_registry, cls->subsystems[i].projectile);
        if (k) speed = fmaxf(speed, k->launch_speed);
    }
    if (speed <= 0.0f) return false;
    const f32 time = bc_vec3_dist(to, ship->pos) / speed;
    const bc_vec3_t off = bc_vec3_sub(bc_predicted(to, its->vel, its->accel, time), ship->pos), way = bc_vec3_normalize(off);
    if (bc_vec3_len(off) >= speed * FAR_SHOT) return false;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *w = &cls->subsystems[i];
        if (strcmp(w->type, type)) continue;
        const bc_vec3_t ahead = bc_vec3_normalize(which == BC_GUNS_TUBES ? w->direction : w->forward);
        if (bc_vec3_dot(bc_vec3_sub(bc_combat_ship_to_world(ship, ahead), ship->pos), way) > dot) return true;
    }
    return false;
}

static void hold_fire(const bc_script_ship_t *own, py_val weapons, i32 target)
{
    for (int i = 0; i < py_len(weapons); i++) {
        const int which = bc_script_weapons_of(py_at(weapons, i), own);
        if (which >= 0) bc_script_guns_cease(own, (bc_guns_t)which, target);
    }
}

/* Whoever picks the target tells all below it. What fires here is one of them, and has no function
 * of a script's that could be called: it ceases, and forgets which system it was at. As in the game
 * it goes on with the step it was at, whether it sees the new one it asks when it comes round. */
bool bc_script_native_at(py_vm *vm, i32 order, py_val name)
{
    native *it = native_of(order);
    const py_val script = bc_script_order_script(order);
    const bc_script_ship_t *own = bc_script_ship_by_id(bc_order_owner(bc_script_orders(), order));
    if (!it || it->kind != BC_NATIVE_FIRE || !script.kind || (name.kind != PY_STR && name.kind != PY_NONE)) return true;
    const bc_script_ship_t *was = bc_script_ship_named(it->name);
    py_val weapons;
    if (own && was && py_there(vm, script, "lWeapons", &weapons)) hold_fire(own, weapons, was->id);
    snprintf(it->name, sizeof(it->name), "%s", name.kind == PY_STR ? py_text(name) : "");
    it->part = -1;
    memset(it->rated_in, 0, sizeof(it->rated_in));
    return py_put(vm, script, "sTarget", name);
}

/* One of its weapon systems at its target: ready it, and fire or cease */
static void fire_system(py_vm *vm, native *it, py_val script, const bc_script_ship_t *own, const bc_script_ship_t *target, bc_guns_t which)
{
    const bc_ship_class_t *cls, *its_cls;
    bc_ship_state_t *ship = bc_script_ship_state(own, &cls);
    const bc_ship_state_t *its = bc_script_ship_state(target, &its_cls);
    const bool too = says_so(vm, script, "bAttackDisabledSubsystems");
    bc_vec3_t point = { 0.0f, 0.0f, 0.0f };
    if (it->part >= 0) bc_script_aim_point(target, it->part, &point);
    const bc_vec3_t to = bc_combat_ship_to_world(its, point);
    bool fires = its->alive && target->state == HERE;
    if (fires && !too && which == BC_GUNS_TUBES) fires = !too_much(ship, cls, target, its, its_cls, it->part, to);
    if (which == BC_GUNS_TUBES && it->held_back == fires) {
        it->held_back = !fires;
        it->tell = true;
    }
    if (fires && which == BC_GUNS_PHASERS) {
        if (says_so(vm, script, "bChangePowerSetting")) ship->phaser_level = says_so(vm, script, "bHighPower") ? 2 : 0;
        if (says_so(vm, script, "bSmartPhasers")) {
            const f32 since = g_game_time - it->used_at;
            fires = worth_phasers(it, ship, cls, its, to);
            it->use = fires ? fminf(1.0f, it->use + since * USE_RISES) : fmaxf(0.0f, it->use - since * USE_RISES * 0.5f);
            it->used_at = g_game_time;
        }
    }
    if (fires && which == BC_GUNS_TUBES && says_so(vm, script, "bChooseTorpsWisely"))
        load_wisely(own, ship, cls, bc_vec3_dist(to, ship->pos),
                    bc_helm_limits(its_cls, bc_ship_engine_power(its, its_cls)).speed, !too);
    const bool aimed = which == BC_GUNS_TUBES ? !cls->torpedoes_unaimed : which == BC_GUNS_CANNONS && !cls->pulses_unaimed;
    if (fires && aimed) fires = good_shot(ship, cls, which, its, to, (f32)says(vm, script, "fFireDotThreshold", 0.9848));
    if (!fires) {
        bc_script_guns_cease(own, which, target->id);
        return;
    }
    if (which != BC_GUNS_TUBES || !says_so(vm, script, "bDumbFireTorps")) {
        bc_script_guns_fire_at(own, which, target->id, point);
        return;
    }
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *w = &cls->subsystems[i];
        if (!strcmp(w->type, "torpedo_tube") && bc_vec3_dot(bc_vec3_sub(to, ship->pos),
                bc_vec3_sub(bc_combat_ship_to_world(ship, w->direction), ship->pos)) > 0.0f) bc_script_guns_fire_ahead(own, i);
    }
}

/* Everybody in its orders hears which weapons are in use, as some wait for a torpedo to be ready. */
static bool tell_weapons(py_vm *vm, native *it, py_val script, py_val weapons, const bc_script_ship_t *own)
{
    static i32 all[IN_A_TREE];                      /* too much for the stack */
    const bool held_back = it->held_back;
    const int count = bc_order_tree(bc_script_orders(), it->order, false, all, IN_A_TREE);
    py_val list = py_list(vm, NULL, 0);
    it->tell = false;
    if (!py_put(vm, script, "bCallUsingWeaponTypeFunc", py_int(0))) return false;
    for (int i = 0; i < py_len(weapons); i++)
        if (!held_back || bc_script_weapons_of(py_at(weapons, i), own) != BC_GUNS_TUBES) py_append(vm, list, py_at(weapons, i));
    for (int i = 0; i < count; i++) if (!bc_script_order_calls(vm, all[i], "UsingWeaponType", &list, 1)) return false;
    return true;
}

/* Now it looks whether it sees the target and picks what of it to fire at, now it fires: the
 * ship's scripts say at whom, with what and how. */
static py_val fire(py_vm *vm, native *it, const bc_script_ship_t *own, py_val script)
{
    const i32 order = it->order;
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(own, &cls), *its = NULL;
    py_val v, weapons = py_none();
    const char *name = py_there(vm, script, "sTarget", &v) ? py_text(v) : "";
    py_there(vm, script, "lWeapons", &weapons);
    if (strcmp(name, it->name)) {                   /* it ceases at the one it had */
        const bc_script_ship_t *was = it->name[0] ? bc_script_ship_named(it->name) : NULL;
        if (was) hold_fire(own, weapons, was->id);
        snprintf(it->name, sizeof(it->name), "%s", name);
        it->part = -1;
        memset(it->rated_in, 0, sizeof(it->rated_in));
    }
    const bc_script_ship_t *target = bc_script_ship_named(it->name);
    if (target) its = bc_script_ship_state(target, &cls);
    if (!ship || !its || target == own || (bc_script_ships_in_play() && !bc_same_place(ship, its))) return py_int(BC_PS_DONE);
    if (it->tell || says_so(vm, script, "bCallUsingWeaponTypeFunc")) {
        char at[sizeof(it->name)];
        const i32 ids[2] = { own->id, target->id };
        snprintf(at, sizeof(at), "%s", it->name);
        if (!tell_weapons(vm, it, script, weapons, own)) return nothing();
        it = native_of(order);                      /* who was told may have changed the orders */
        if (!it || !it->name[0] || bc_script_ship_by_id(ids[0]) != own) return py_int(BC_PS_DONE);
        /* Another target: that one is not fired at any more, or nobody would tell it to cease. */
        if (bc_script_ship_by_id(ids[1]) != target || strcmp(py_there(vm, script, "sTarget", &v) ? py_text(v) : "", at))
            return py_int(BC_PS_NORMAL);
    }
    const int count = py_len(weapons);
    const bool off = !says_so(vm, script, "bEnabled");
    if (off && !it->off) hold_fire(own, weapons, target->id);       /* once: another order may fire at it */
    it->off = off;
    if (off || !count) return py_int(BC_PS_NORMAL);
    if (!it->sees || it->step == -2) {
        it->sees = bc_vec3_dist(its->pos, ship->pos) <= says(vm, script, "fMaxFiringRange", 1e20) &&
                   !friend_between(own, ship, target, its->pos);
        it->step = it->sees ? -1 : -2;
        if (!it->sees) hold_fire(own, weapons, target->id);
    }
    if (it->step == -1) it->part = chosen_part(vm, it, script, ship, target);
    else if (it->step >= 0) {
        const bool may = it->part >= 0 || says_so(vm, script, "bAttackIfNoSubsystemsLeft");
        if (!may) hold_fire(own, weapons, target->id);
        for (int i = 0; may && i < count; i++) {
            const int which = bc_script_weapons_of(py_at(weapons, i), own);
            if (which >= 0) fire_system(vm, it, script, own, target, (bc_guns_t)which);
        }
        it->step = count - 1;
    }
    it->step = (it->step + 3) % (count + 2) - 2;
    return py_int(BC_PS_NORMAL);
}

/* --- for the orders --- */

/* Called as a script's function is, so that what it calls has the same limits. self: the order */
py_val bc_script_native_update(py_vm *vm, i32 order, i32 ship, py_val script)
{
    native *it = native_of(order);
    const bc_script_ship_t *own = bc_script_ship_by_id(ship);
    if (!it || !own) return py_int(BC_PS_DONE);
    switch (it->kind) {
    case BC_NATIVE_TARGET: return pick(vm, it, own, script);
    case BC_NATIVE_AVOID:  return avoid(it, own);
    case BC_NATIVE_FIRE:   return fire(vm, it, own, script);
    case BC_NATIVE_POWER: {
        const bc_ship_class_t *cls;
        bc_ship_state_t *state = bc_script_ship_state(own, &cls);
        if (state && bc_script_ships_in_play() && own->slot >= BC_BASE_SLOT)
            share_power(state, cls, says(vm, script, "bConservePower", 0.0) != 0.0);
        return py_int(BC_PS_NORMAL);
    }
    default:               return py_int(BC_PS_NORMAL);
    }
}
f32 bc_script_native_again_in(i32 order)
{
    const native *it = native_of(order);
    return !it ? TARGET_EVERY : it->kind == BC_NATIVE_FIRE ? FIRE_EVERY : it->kind == BC_NATIVE_AVOID ? 0.0f
         : it->kind == BC_NATIVE_POWER ? SHARE_EVERY : it->idle ? TARGET_IDLE : TARGET_EVERY;
}

/* --- what makes a ship look for a target at once --- */

static bool picks_from(const native *it, const char *name)
{
    const py_val script = bc_script_order_script(it->order);
    py_val group;
    return script.kind && py_there(bc_script_orders_vm(), script, "pTargetGroup", &group) &&
           bc_script_group_of(group) && bc_script_in_group(group, name);
}
void bc_script_natives_ship_came(const bc_script_ship_t *s)
{
    for (int i = 0; g_natives && i < MANY_NATIVES; i++) {
        const native *it = &g_natives[i];
        if (it->kind != BC_NATIVE_TARGET) continue;
        if (bc_order_owner(bc_script_orders(), it->order) == s->id || picks_from(it, s->name)) bc_order_ask_now(bc_script_orders(), it->order);
    }
}
/* For one more: the place of one that is gone, or of who did least */
static int makes_room(const native *it)
{
    int least = 0;
    for (int i = 0; i < it->hurts; i++) {
        if (!bc_script_ship_by_id(it->hurt[i].ship)) return i;
        if (it->hurt[i].share < it->hurt[least].share) least = i;
    }
    return least;
}
/* `share` of the ship's own hull */
void bc_script_natives_hurt(i32 ship, i32 by, f32 share)
{
    for (int i = 0; g_natives && by && i < MANY_NATIVES; i++) {
        native *it = &g_natives[i];
        if (it->kind != BC_NATIVE_TARGET || bc_order_owner(bc_script_orders(), it->order) != ship) continue;
        int k = 0;
        while (k < it->hurts && it->hurt[k].ship != by) k++;
        if (k == HURT_BY) k = makes_room(it);
        else if (k == it->hurts) it->hurts++;
        if (it->hurt[k].ship != by) it->hurt[k].share = 0.0f;
        it->hurt[k].ship = by;
        it->hurt[k].share += share;
    }
}
void bc_script_natives_look(py_vm *vm)
{
    bc_orders_t *o = bc_script_orders();
    if (!g_natives) return;
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        const bc_ship_class_t *cls;
        const bc_ship_state_t *state = s->state == HERE ? bc_script_ship_state(s, &cls) : NULL;
        if (!state) continue;
        const u8 was = g_cloak_of[i] == s->id ? g_cloaks[i] : BC_CLOAK_DECLOAKED, now = state->cloak_state;
        g_cloak_of[i] = s->id;
        g_cloaks[i] = now;
        if (now == was) continue;
        if (now == BC_CLOAK_DECLOAKING) bc_script_event_post("ET_DECLOAK_BEGINNING", py_none(), bc_script_a_ship(vm, s));
        if (now == BC_CLOAK_CLOAKED) bc_script_event_post("ET_CLOAK_COMPLETED", py_none(), bc_script_a_ship(vm, s));
        for (int k = 0; k < MANY_NATIVES; k++) {
            const native *it = &g_natives[k];
            if (it->kind != BC_NATIVE_TARGET) continue;
            if ((now == BC_CLOAK_CLOAKED && it->target == s->id) || (now == BC_CLOAK_DECLOAKING && picks_from(it, s->name)))
                bc_order_ask_now(o, it->order);
        }
    }
    for (int i = 0; i < MANY_NATIVES; i++) {
        native *it = &g_natives[i];
        py_val group;
        if (it->kind != BC_NATIVE_TARGET) continue;
        if (it->target && !bc_script_ship_by_id(it->target)) {
            it->target = 0;
            bc_order_ask_now(o, it->order);
        }
        if (!py_there(vm, bc_script_order_script(it->order), "pTargetGroup", &group) || !bc_script_group_of(group)) continue;
        if (bc_script_group_of(group)->version == it->group_was) continue;
        it->group_was = bc_script_group_of(group)->version;
        bc_order_ask_now(o, it->order);
    }
}
