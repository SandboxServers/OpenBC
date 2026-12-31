/* Four of the orders' helpers the game does itself although a script describes them: whom a
 * ship picks as its target, how it keeps clear of what is in its way, how it shares out its
 * power, and its firing. A script makes them and says what they go by; here is what they do.
 * Firing is not done yet. */
#include "server_script_inside.h"

#include "openbc/movement.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"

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
    return !it || it->kind == BC_NATIVE_FIRE ? TARGET_EVERY : it->kind == BC_NATIVE_AVOID ? 0.0f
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
