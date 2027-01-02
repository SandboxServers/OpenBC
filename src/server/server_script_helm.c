/* How a mission's script flies the ships that are nobody's, and what its orders see of space
 * beside ships: planets, torpedoes, and the marks they set for themselves. */
#include "server_script_inside.h"
#include "server_ships.h"

#include "openbc/combat.h"
#include "openbc/movement.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/world.h"

#include <stdio.h>

enum { MANY_MARKS = BC_SCRIPT_SHIPS, IN_REACH = BC_SCRIPT_SHIPS + BC_MAX_BODIES,
       IN_SHIP = 0, IN_WORLD = 1 };                 /* how a direction is meant */

/* Numbers of what is no ship, beyond any object of the game's and apart from each other */
#define TORPEDOES 0x60000000
#define BODIES    0x70000000
#define MARKS     0x71000000

/* The jump to somewhere in the same place */
#define JUMP_SPEED  75.0f
#define JUMP_FACING 0.96592583f                     /* 15 degrees */
#define JUMP_CLEAR  50.0f

static struct { char name[BC_SCRIPT_NAME]; bc_vec3_t at; bool set; } g_marks[MANY_MARKS];
static int g_next_mark;
static bc_script_flight_t g_flights[BC_SCRIPT_SHIPS];
static u32 g_shots[BC_MAX_TORPEDOES];               /* that the scripts have been told of */
static int g_shot_count;

static const py_type BODY, TORPEDO, MARK, NEAR_LIST;
static const bc_vec3_t AHEAD = { 0.0f, 1.0f, 0.0f };

void bc_script_helm_clear(void)
{
    memset(g_marks, 0, sizeof(g_marks));
    memset(g_flights, 0, sizeof(g_flights));
    g_next_mark = g_shot_count = 0;
}

/* --- a ship's course --- */

static bool is_ours(const bc_script_ship_t *s)
{
    return bc_script_ships_in_play() && s->slot >= BC_BASE_SLOT && g_peers.peers[s->slot].ship.object_id == s->id;
}
bc_script_flight_t *bc_script_flight(const bc_script_ship_t *s)
{
    bc_script_flight_t *f = &g_flights[s - g_script_ships];
    if (f->ship == s->id) return f;
    memset(f, 0, sizeof(*f));
    f->ship = s->id;
    f->helm.along = AHEAD;
    f->helm.in_ship = true;
    f->alert = 2;                                   /* what the server's ships start with */
    return f;
}
static bool course_of(const bc_script_ship_t *s, bc_script_flight_t **f, bc_ship_state_t **ship, bc_helm_limits_t *can)
{
    const bc_ship_class_t *cls;
    if (!is_ours(s)) return false;                  /* a player's is flown by its player */
    *f = bc_script_flight(s);
    *ship = bc_script_ship_state(s, &cls);
    if (!*ship) return false;
    *can = bc_helm_limits(cls, bc_ship_engine_power(*ship, cls));
    (*f)->flown = true;
    return true;
}
void bc_script_helm_pushed(const bc_script_ship_t *s)
{
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    course_of(s, &f, &ship, &can);
}
static f32 turn(const bc_script_ship_t *s, bc_vec3_t by)
{
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    return course_of(s, &f, &ship, &can) ? bc_helm_turn(&f->helm, can, ship->spin, by) : 0.0f;
}
f32 bc_script_turn_toward(const bc_script_ship_t *s, bc_vec3_t direction)
{
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    return ship ? turn(s, bc_turn_to(ship->fwd, bc_vec3_normalize(direction), ship->up)) : 0.0f;
}
void bc_script_impulse(const bc_script_ship_t *s, f32 impulse, bc_vec3_t along, bool in_ship)
{
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    if (course_of(s, &f, &ship, &can)) bc_helm_impulse(&f->helm, impulse, along, in_ship);
}

/* --- where things are --- */

static bc_vec3_t radial(bc_vec3_t from, bc_vec3_t to, f32 *away)
{
    const bc_vec3_t v = bc_vec3_sub(to, from);
    *away = bc_vec3_len(v);
    return bc_vec3_normalize(v);
}
static int place_of(const bc_script_ship_t *s)
{
    return bc_script_ships_in_play() ? g_peers.peers[s->slot].ship.place : 0;
}

/* Every ship and body in a ship's place but itself */
int bc_script_things_near(const bc_script_ship_t *s, bc_script_thing_t *out, int most)
{
    int count = 0;
    const int place = place_of(s);
    for (int i = 0; i < BC_SCRIPT_SHIPS && count < most; i++) {
        const bc_script_ship_t *o = &g_script_ships[i];
        const bc_ship_class_t *cls;
        const bc_ship_state_t *state = o->state == FREE || o->state == LEAVING || o->id == s->id || place_of(o) != place
            ? NULL : bc_script_ship_state(o, &cls);
        if (state) out[count++] = (bc_script_thing_t){ .id = o->id, .pos = state->pos, .vel = state->vel,
            .accel = state->accel, .radius = o->radius, .cloaked = state->cloak_state == BC_CLOAK_CLOAKED };
    }
    for (int i = 0; i < g_world.body_count && count < most; i++) {
        const bc_body_t *b = &g_world.bodies[i];
        if (b->place == place) out[count++] = (bc_script_thing_t){ .id = BODIES + i, .pos = b->pos, .radius = b->extent };
    }
    return count;
}

/* Whatever has a place, to a script */
static bool where(py_val v, bc_vec3_t *at, f32 *radius)
{
    const py_type *type = py_host_type(v);
    const i32 id = py_host_id(v);
    const bc_ship_class_t *cls;
    if (type == &MARK && id - MARKS >= 0 && id - MARKS < MANY_MARKS && g_marks[id - MARKS].set) {
        *at = g_marks[id - MARKS].at;
        *radius = 0.0f;
        return true;
    }
    if (type == &BODY && id - BODIES >= 0 && id - BODIES < g_world.body_count) {
        *at = g_world.bodies[id - BODIES].pos;
        *radius = g_world.bodies[id - BODIES].extent;
        return true;
    }
    const bc_script_ship_t *s = type == &MARK || type == &BODY || type == &TORPEDO ? NULL : bc_script_ship_by_id(id);
    const bc_ship_state_t *state = s ? bc_script_ship_state(s, &cls) : NULL;
    if (!state) return false;
    *at = state->pos;
    *radius = s->radius;
    return true;
}
static bool where_is(i32 id, bc_vec3_t *at, f32 *radius)
{
    const bc_ship_class_t *cls;
    if (id >= BODIES && id - BODIES < g_world.body_count) {
        *at = g_world.bodies[id - BODIES].pos;
        *radius = g_world.bodies[id - BODIES].extent;
        return true;
    }
    if (id >= MARKS && id < MARKS + MANY_MARKS && g_marks[id - MARKS].set) {
        *at = g_marks[id - MARKS].at;
        *radius = 0.0f;
        return true;
    }
    const bc_script_ship_t *s = bc_script_ship_by_id(id);
    const bc_ship_state_t *state = s ? bc_script_ship_state(s, &cls) : NULL;
    if (!state) return false;
    *at = state->pos;
    *radius = s->radius;
    return true;
}

/* --- the jump --- */

/* Out of it at its engines' speed. False: it wasn't in one. */
static bool end_jump(const bc_script_ship_t *s)
{
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    if (!course_of(s, &f, &ship, &can)) return false;
    const bool was = f->jumps;
    f->jumps = false;
    f->jump_to = 0;
    if (!was) return false;
    const f32 speed = bc_vec3_len(ship->vel);
    if (speed > can.speed) ship->vel = bc_vec3_scale(ship->vel, can.speed / speed);
    ship->speed = bc_vec3_len(ship->vel);
    bc_helm_impulse(&f->helm, 0.0f, AHEAD, true);
    return true;
}

/* How far from `at` toward `to` a sphere is met first: 1 is all the way; below 0: it begins in it. */
static f32 free_way(bc_vec3_t at, bc_vec3_t to, bc_vec3_t centre, f32 radius)
{
    const bc_vec3_t way = bc_vec3_sub(to, at), off = bc_vec3_sub(at, centre);
    const f32 a = bc_vec3_dot(way, way), b = 2.0f * bc_vec3_dot(off, way), c = bc_vec3_dot(off, off) - radius * radius;
    if (c < 0.0f) return -1.0f;
    const f32 root = b * b - 4.0f * a * c;
    if (a <= 0.0f || root < 0.0f) return 1.0f;
    const f32 t = (-b - sqrtf(root)) / (2.0f * a);
    return t >= 0.0f && t < 1.0f ? t : 1.0f;
}

/* Asked for once by a script, and then again each step until it is there or something is in
 * the way: the ship turns, and goes in a straight line as soon as it looks there. */
static bool jump(const bc_script_ship_t *s, i32 to, f32 distance)      /* also once it burns, as in the game */
{
    static bc_script_thing_t close[IN_REACH];
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    bc_vec3_t at, goal;
    f32 radius, away, way = 1.0f;
    if (!course_of(s, &f, &ship, &can) || !where_is(to, &at, &radius) || can.accel <= 0.0f) {
        end_jump(s);
        return false;
    }
    bc_vec3_t dir = radial(ship->pos, at, &away);
    if (away <= JUMP_CLEAR || away <= radius + distance) {
        end_jump(s);
        return false;
    }
    goal = bc_vec3_add(ship->pos, bc_vec3_scale(dir, away - radius - distance));
    const int count = bc_script_things_near(s, close, IN_REACH);
    for (int i = 0; i < count; i++) {
        const f32 t = free_way(ship->pos, goal, close[i].pos, close[i].radius + JUMP_CLEAR);
        if (t < 0.0f) {
            end_jump(s);
            return false;
        }
        way = fminf(way, t);
    }
    goal = bc_vec3_add(ship->pos, bc_vec3_scale(bc_vec3_sub(goal, ship->pos), way));
    dir = radial(ship->pos, goal, &away);
    f->jumps = true;
    f->jump_to = to;
    f->jump_near = distance;
    bc_script_turn_toward(s, dir);
    if (bc_vec3_dot(ship->fwd, dir) < JUMP_FACING) {
        end_jump(s);
        bc_helm_impulse(&f->helm, 1.0f, AHEAD, true);
        return true;
    }
    ship->vel = bc_vec3_scale(dir, JUMP_SPEED);
    return true;
}

bool bc_script_helm_step(int slot, f32 dt)
{
    const bc_script_ship_t *s = NULL;
    for (int i = 0; i < BC_SCRIPT_SHIPS && !s; i++)
        if (g_flights[i].flown && g_script_ships[i].state != FREE && g_script_ships[i].slot == slot &&
            g_flights[i].ship == g_script_ships[i].id && is_ours(&g_script_ships[i])) s = &g_script_ships[i];
    if (!s) return false;
    bc_script_flight_t *f = bc_script_flight(s);
    const bc_ship_class_t *cls;
    bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    if (!ship) return false;
    if (f->jumps) jump(s, f->jump_to, f->jump_near);
    const f32 power = bc_ship_engine_power(ship, cls);
    bc_helm_step(ship, &f->helm, bc_helm_limits(cls, power),
                 !ship->alive ? BC_HELM_DYING : power <= 0.0f ? BC_HELM_NO_ENGINES : BC_HELM_RUNS, dt);
    /* No report of a player's stands behind it: it is where it is. */
    ship->told.pos = ship->pos;
    ship->told.fwd = ship->fwd;
    ship->told.up = ship->up;
    ship->told.speed = ship->speed;
    return true;
}

/* --- what a script says to a ship, and asks of one --- */

#define WITH_SHIP bc_script_ship_t *s = bc_script_ship_of(vm, self); IDLE; if (!s) return nothing()
#define WITH_STATE WITH_SHIP; const bc_ship_class_t *cls; bc_ship_state_t *ship = bc_script_ship_state(s, &cls); \
    if (!ship) return py_raise(vm, "RuntimeError", "that ship is gone")
#define A_POINT(i) (n > (i) ? bc_script_point_of(arg[i]) : NULL)
static py_val no_point(py_vm *vm) { return py_raise(vm, "TypeError", "not a point"); }

FN(ship_at) { WITH_STATE; return bc_script_point(vm, ship->pos); }
FN(ship_ahead) { WITH_STATE; return bc_script_point(vm, ship->fwd); }
FN(ship_above) { WITH_STATE; return bc_script_point(vm, ship->up); }
FN(ship_right) { WITH_STATE; return bc_script_point(vm, bc_vec3_cross(ship->fwd, ship->up)); }
FN(ship_turned) { WITH_STATE; return bc_script_turn(vm, ship->fwd, ship->up); }
FN(ship_velocity) { WITH_STATE; return bc_script_point(vm, ship->vel); }
FN(ship_acceleration) { WITH_STATE; return bc_script_point(vm, ship->accel); }
FN(ship_spin) { WITH_STATE; return bc_script_point(vm, ship->spin); }
FN(predicted)                                       /* (where, how fast, how much faster, when) */
{
    IDLE;
    const bc_vec3_t *at = A_POINT(0), *vel = A_POINT(1), *accel = A_POINT(2);
    return at && vel && accel ? bc_script_point(vm, bc_predicted(*at, *vel, *accel, real(arg, n, 3))) : no_point(vm);
}
FN(ship_relative)                                   /* (the way there, how far, which way, how far off its nose) */
{
    WITH_STATE;
    const bc_vec3_t *to = A_POINT(0);
    f32 away;
    if (!to) return no_point(vm);
    const bc_vec3_t dir = radial(ship->pos, *to, &away);
    const py_val four[4] = { bc_script_point(vm, bc_vec3_sub(*to, ship->pos)), py_float(away), bc_script_point(vm, dir),
                             py_float(acosf(fmaxf(-1.0f, fminf(1.0f, bc_vec3_dot(ship->fwd, dir))))) };
    return py_tuple(vm, four, 4);
}

FN(ship_impulse)
{
    WITH_SHIP;
    const bc_vec3_t *along = A_POINT(1);
    if (!along) return no_point(vm);
    bc_script_impulse(s, real(arg, n, 0), *along, whole(arg, n, 2) == IN_SHIP);
    return py_none();
}
FN(ship_speed)
{
    WITH_SHIP;
    const bc_vec3_t *along = A_POINT(1);
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    if (!along) return no_point(vm);
    if (course_of(s, &f, &ship, &can)) bc_helm_speed(&f->helm, can, real(arg, n, 0), *along, whole(arg, n, 2) == IN_SHIP);
    return py_none();
}
FN(ship_turn_to_point)
{
    WITH_STATE;
    const bc_vec3_t *to = A_POINT(0);
    return to ? py_float(bc_script_turn_toward(s, bc_vec3_sub(*to, ship->pos))) : no_point(vm);
}
FN(ship_turn_to_direction)
{
    WITH_SHIP;
    const bc_vec3_t *to = A_POINT(0);
    return to ? py_float(bc_script_turn_toward(s, *to)) : no_point(vm);
}
FN(ship_turn_by)
{
    WITH_SHIP;
    const bc_vec3_t *by = A_POINT(0);
    return by ? py_float(turn(s, *by)) : no_point(vm);
}
/* (from, to) or (from, to, from above, to above); a direction of no length is none. */
static py_val turn_from_to(py_vm *vm, const bc_script_ship_t *s, bc_vec3_t up, bc_vec3_t from, bc_vec3_t to,
                           const bc_vec3_t *from_up, const bc_vec3_t *to_up)
{
    (void)vm;
    if (!from_up || !to_up || bc_vec3_len(*from_up) <= 0.0f || bc_vec3_len(*to_up) <= 0.0f)
        return py_float(turn(s, bc_turn_to(from, to, up)));
    return py_float(turn(s, bc_turn_to_both(from, *from_up, to, *to_up, up)));
}
FN(ship_turn_from_to)
{
    WITH_STATE;
    const bc_vec3_t *from = A_POINT(0), *to = A_POINT(1);
    return from && to ? turn_from_to(vm, s, ship->up, *from, *to, A_POINT(2), A_POINT(3)) : no_point(vm);
}
FN(ship_turn_to_both)
{
    WITH_STATE;
    const bc_vec3_t *to = A_POINT(0), *up = A_POINT(1);
    return to ? turn_from_to(vm, s, ship->up, ship->fwd, *to, &ship->up, up) : no_point(vm);
}
FN(ship_spin_so)
{
    WITH_SHIP;
    const bc_vec3_t *spin = A_POINT(0);
    bc_script_flight_t *f;
    bc_ship_state_t *ship;
    bc_helm_limits_t can;
    if (!spin) return no_point(vm);
    if (course_of(s, &f, &ship, &can)) bc_helm_spin(&f->helm, *spin);
    return py_none();
}
FN(ship_jump)
{
    WITH_SHIP;
    bc_vec3_t at;
    f32 radius;
    if (!n || !where(arg[0], &at, &radius)) return py_raise(vm, "TypeError", "to what");
    return py_int(jump(s, py_host_id(arg[0]), real(arg, n, 1)));
}
FN(ship_end_jump) { WITH_SHIP; end_jump(s); return py_none(); }
FN(ship_jumps) { WITH_SHIP; return py_int(is_ours(s) && bc_script_flight(s)->jumps); }

FN(ship_alert) { WITH_SHIP; return py_int(bc_script_flight(s)->alert); }
FN(ship_set_alert)
{
    WITH_SHIP;
    const i32 level = whole(arg, n, 0);
    if (level < 0 || level > 2) return py_raise(vm, "ValueError", "no such alert");
    bc_script_flight(s)->alert = (u8)level;
    if (is_ours(s)) bc_script_parts_alert(s, level);
    return py_none();
}

void bc_script_aim_at(py_vm *vm, const bc_script_ship_t *s, i32 target)
{
    bc_script_flight_t *f = bc_script_flight(s);
    if (f->target == target) return;
    f->target = target;
    bc_script_event_post("ET_TARGET_WAS_CHANGED", py_none(), bc_script_a_ship(vm, s));
}
FN(ship_target) { WITH_SHIP; return bc_script_a_ship(vm, bc_script_ship_by_id(bc_script_flight(s)->target)); }
FN(ship_set_target)                                 /* a name, a ship, or None */
{
    WITH_SHIP;
    const bc_script_ship_t *to = !n ? NULL : arg[0].kind == PY_STR ? bc_script_ship_named(py_text(arg[0]))
                                                                 : bc_script_ship_by_id(py_host_id(arg[0]));
    bc_script_aim_at(vm, s, to ? to->id : 0);
    return py_none();
}
FN(ship_set_orders)
{
    WITH_SHIP;
    bc_script_orders_give(s->id, n ? arg[0] : py_none());
    return py_none();
}
/* A station has whom it fires at, which is all there is to its orders here. */
FN(ship_orders) { WITH_SHIP; return s->station ? s->targets : bc_script_orders_it_has(vm, s->id); }
FN(ship_no_orders) { WITH_SHIP; bc_script_orders_give(s->id, py_none()); return py_none(); }
FN(yes) { IDLE; return py_int(1); }
FN(no) { IDLE; return py_int(0); }

py_val bc_script_helm_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetWorldLocation", ship_at }, { "GetTranslate", ship_at }, { "GetWorldForwardTG", ship_ahead },
        { "GetWorldUpTG", ship_above }, { "GetWorldRightTG", ship_right }, { "GetWorldRotation", ship_turned },
        { "GetVelocityTG", ship_velocity }, { "GetAccelerationTG", ship_acceleration },
        { "GetAngularVelocityTG", ship_spin }, { "GetPredictedPosition", predicted },
        { "GetRelativePositionInfo", ship_relative }, { "SetImpulse", ship_impulse }, { "SetSpeed", ship_speed },
        { "TurnTowardLocation", ship_turn_to_point }, { "TurnTowardDirection", ship_turn_to_direction },
        { "TurnTowardDifference", ship_turn_by }, { "TurnTowardOrientation", ship_turn_to_both },
        { "TurnDirectionsToDirections", ship_turn_from_to }, { "SetTargetAngularVelocityDirect", ship_spin_so },
        { "InSystemWarp", ship_jump }, { "StopInSystemWarp", ship_end_jump }, { "IsDoingInSystemWarp", ship_jumps },
        { "GetAlertLevel", ship_alert }, { "SetAlertLevel", ship_set_alert },
        { "GetTarget", ship_target }, { "SetTarget", ship_set_target },
        { "SetAI", ship_set_orders }, { "ClearAI", ship_no_orders }, { "GetAI", ship_orders },
        { "IsTargetable", yes }, { "HasClonedModel", no },
    };
    return FIND(LIST);
}

/* --- planets and suns --- */

#define WITH_BODY const i32 at = py_host_id(self) - BODIES; IDLE; \
    if (at < 0 || at >= g_world.body_count) return py_raise(vm, "RuntimeError", "that body is gone"); \
    const bc_body_t *b = &g_world.bodies[at]
FN(thing_id) { IDLE; return py_int(py_host_id(self)); }
FN(body_name) { WITH_BODY; return py_str(vm, b->name); }
FN(body_at) { WITH_BODY; return bc_script_point(vm, b->pos); }
FN(body_radius) { WITH_BODY; return py_float(b->extent); }
FN(body_air) { WITH_BODY; return py_float(b->atmosphere); }
FN(the_set) { IDLE; return bc_script_the_set(vm); }
static py_val body_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", thing_id }, { "GetName", body_name }, { "GetWorldLocation", body_at },
        { "GetRadius", body_radius }, { "GetAtmosphereRadius", body_air }, { "IsTypeOf", no },
        { "GetContainingSet", the_set },
    };
    return FIND(LIST);
}
static const py_type BODY = { "Planet", body_attr };
FN(cast_body)
{
    IDLE;
    const i32 at = n && py_host_type(arg[0]) == &BODY ? py_host_id(arg[0]) - BODIES : -1;
    return at >= 0 && at < g_world.body_count && g_world.bodies[at].kind != BC_BODY_ASTEROID ? arg[0] : py_none();
}

/* What is near a line or a point: a list to be gone through one by one */
typedef struct { int count, at; i32 id[IN_REACH]; } near_list;

static py_val list_near(py_vm *vm, bc_vec3_t from, bc_vec3_t to, f32 radius, bool with_air)
{
    static near_list l;
    f32 away;
    const bc_vec3_t dir = radial(from, to, &away);
    memset(&l, 0, sizeof(l));
    for (int i = 0; i < BC_SCRIPT_SHIPS + g_world.body_count && l.count < IN_REACH; i++) {
        const bool ship = i < BC_SCRIPT_SHIPS;
        const bc_script_ship_t *s = ship ? &g_script_ships[i] : NULL;
        const bc_body_t *b = ship ? NULL : &g_world.bodies[i - BC_SCRIPT_SHIPS];
        const bc_ship_class_t *cls;
        if (ship ? s->state == FREE || s->state == LEAVING || place_of(s) != 0 : b->place != 0) continue;
        const bc_ship_state_t *state = ship ? bc_script_ship_state(s, &cls) : NULL;
        if (ship && !state) continue;
        const bc_vec3_t at = ship ? state->pos : b->pos;
        const f32 along = fmaxf(0.0f, fminf(away, bc_vec3_dot(dir, bc_vec3_sub(at, from))));
        const f32 reach = radius + (ship ? s->radius : b->extent + (with_air ? b->atmosphere : 0.0f));
        if (bc_vec3_len(bc_vec3_sub(at, bc_vec3_add(from, bc_vec3_scale(dir, along)))) <= reach)
            l.id[l.count++] = ship ? s->id : BODIES + i - BC_SCRIPT_SHIPS;
    }
    return py_host_data(vm, &NEAR_LIST, &l, sizeof(l));
}
static py_val list_attr(py_vm *vm, py_val self, const char *name) { (void)vm; (void)self; (void)name; return nothing(); }
static const py_type NEAR_LIST = { "ObjectIterator", list_attr };
FN(near_line)
{
    IDLE;
    const bc_vec3_t *from = A_POINT(0), *to = A_POINT(1);
    return from && to ? list_near(vm, *from, *to, real(arg, n, 2), n > 3 && py_true(vm, arg[3])) : no_point(vm);
}
FN(near_point)
{
    IDLE;
    const bc_vec3_t *at = A_POINT(0);
    return at ? list_near(vm, *at, *at, real(arg, n, 1), n > 2 && py_true(vm, arg[2])) : no_point(vm);
}
FN(near_next)
{
    IDLE;
    near_list *l = n ? py_data(arg[0], &NEAR_LIST) : NULL;
    if (!l) return py_raise(vm, "TypeError", "which list");
    while (l->at < l->count) {
        const i32 id = l->id[l->at++];
        const bc_script_ship_t *s = bc_script_ship_by_id(id);
        if (id >= BODIES) return py_host_obj(vm, &BODY, id, 0);
        if (s) return bc_script_a_ship(vm, s);
    }
    return py_none();
}
FN(nothing_more) { IDLE; return py_none(); }
static py_val space_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetLineIntersectObjects", near_line }, { "GetNearObjects", near_point }, { "GetNextObject", near_next },
        { "EndObjectIteration", nothing_more },
        { "AddObject", nothing_more }, { "RemoveObject", nothing_more }, { "UpdateObject", nothing_more },
    };
    return FIND(LIST);
}
static const py_type SPACE = { "ProximityManager", space_attr };
py_val bc_script_space(py_vm *vm) { return py_host_obj(vm, &SPACE, 0, 0); }

/* --- torpedoes on their way: their number is their shot's --- */

static const bc_torpedo_t *torpedo_of(i32 id)
{
    for (int i = 0; id >= TORPEDOES && id < BODIES && i < BC_MAX_TORPEDOES; i++) {
        const bc_torpedo_t *t = &g_torpedoes.torpedoes[i];
        if (t->active && TORPEDOES + (i32)(t->shot & 0x0FFFFFFF) == id) return t;
    }
    return NULL;
}
static py_val a_torpedo(py_vm *vm, u32 shot) { return py_host_obj(vm, &TORPEDO, TORPEDOES + (i32)(shot & 0x0FFFFFFF), 0); }
#define WITH_TORPEDO const bc_torpedo_t *t = torpedo_of(py_host_id(self)); IDLE; \
    if (!t) return py_raise(vm, "RuntimeError", "that torpedo is gone")
FN(torpedo_at) { WITH_TORPEDO; return bc_script_point(vm, t->pos); }
FN(torpedo_velocity) { WITH_TORPEDO; return bc_script_point(vm, bc_vec3_scale(t->dir, t->speed)); }
FN(torpedo_target) { WITH_TORPEDO; return py_int(t->target_id > 0 ? t->target_id : 0); }
FN(torpedo_by) { WITH_TORPEDO; return py_int(t->shooter_ship); }
FN(torpedo_name) { IDLE; return py_str(vm, ""); }
FN(torpedo_is) { IDLE; return py_int(whole(arg, n, 0) == BC_SCRIPT_CT_TORPEDO); }
static py_val torpedo_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", thing_id }, { "GetName", torpedo_name }, { "GetWorldLocation", torpedo_at },
        { "GetVelocityTG", torpedo_velocity }, { "GetTargetID", torpedo_target }, { "GetParentID", torpedo_by },
        { "IsTypeOf", torpedo_is }, { "GetContainingSet", the_set },
    };
    return FIND(LIST);
}
static const py_type TORPEDO = { "Torpedo", torpedo_attr };
FN(cast_torpedo) { IDLE; return n && py_host_type(arg[0]) == &TORPEDO ? arg[0] : py_none(); }
FN(torpedo_by_id)
{
    IDLE;
    const i32 id = whole(arg, n, 1);
    return torpedo_of(id) ? py_host_obj(vm, &TORPEDO, id, 0) : py_none();
}
bool bc_script_is_thing(py_val v)                   /* an object of the game's that is no ship */
{
    const py_type *type = py_host_type(v);
    return type == &BODY || type == &TORPEDO;
}

/* All of a kind in the set: ships and torpedoes, the rest a script has no use for */
FN(all_of)
{
    IDLE;
    static py_val v[BC_MAX_TORPEDOES + BC_SCRIPT_SHIPS];
    const i32 kind = whole(arg, n, 0);
    int count = 0;
    for (int i = 0; kind == BC_SCRIPT_CT_TORPEDO && i < BC_MAX_TORPEDOES; i++)
        if (g_torpedoes.torpedoes[i].active) v[count++] = a_torpedo(vm, g_torpedoes.torpedoes[i].shot);
    for (int i = 0; kind == BC_SCRIPT_CT_SHIP && i < BC_SCRIPT_SHIPS; i++)
        if (g_script_ships[i].state == HERE || g_script_ships[i].state == BURNING) v[count++] = bc_script_a_ship(vm, &g_script_ships[i]);
    return py_tuple(vm, v, count);
}
py_val bc_script_set_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetClassObjectList", all_of } };
    return FIND(LIST);
}

/* Whether it flies at this ship and would be there within so many seconds */
static bool comes(const bc_torpedo_t *t, const bc_script_ship_t *s, f32 within, i32 by, bool only_by)
{
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    if (!t->active || !ship || t->target_id != s->id || t->place != ship->place || (only_by && t->shooter_ship != by)) return false;
    const bc_vec3_t off = bc_vec3_sub(t->pos, ship->pos), vel = bc_vec3_scale(t->dir, t->speed);
    return bc_vec3_dot(off, vel) <= 0.0f && t->speed > 0.0f && bc_vec3_len(off) / t->speed < within;
}
FN(coming)                                          /* (ship, set, within, whose, whether that counts) */
{
    IDLE;
    static py_val v[BC_MAX_TORPEDOES];
    const bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    int count = 0;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "at which ship");
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        const bc_torpedo_t *t = &g_torpedoes.torpedoes[i];
        if (comes(t, s, real(arg, n, 2), whole(arg, n, 3), whole(arg, n, 4) != 0))
            v[count++] = py_int(TORPEDOES + (i32)(t->shot & 0x0FFFFFFF));
    }
    return py_list(vm, v, count);
}
FN(is_coming)                                       /* (ship, torpedo, within, whose, whether that counts) */
{
    IDLE;
    const bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    const bc_torpedo_t *t = n > 1 ? torpedo_of(py_host_id(arg[1])) : NULL;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "at which ship");
    return py_int(t && comes(t, s, real(arg, n, 2), whole(arg, n, 3), whole(arg, n, 4) != 0));
}

/* Who has come and gone since the last time */
void bc_script_torpedoes_look(py_vm *vm)
{
    if (!bc_script_event_heard("ET_TORPEDO_ENTERED_SET") && !bc_script_event_heard("ET_TORPEDO_EXITED_SET")) {
        g_shot_count = 0;
        return;
    }
    for (int i = g_shot_count - 1; i >= 0; i--) {
        if (torpedo_of(TORPEDOES + (i32)(g_shots[i] & 0x0FFFFFFF))) continue;
        bc_script_event_post("ET_TORPEDO_EXITED_SET", py_none(), a_torpedo(vm, g_shots[i]));
        g_shots[i] = g_shots[--g_shot_count];
    }
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        const bc_torpedo_t *t = &g_torpedoes.torpedoes[i];
        bool told = !t->active || g_shot_count == BC_MAX_TORPEDOES;
        for (int k = 0; k < g_shot_count && !told; k++) told = g_shots[k] == t->shot;
        if (told) continue;
        g_shots[g_shot_count++] = t->shot;
        bc_script_event_post("ET_TORPEDO_ENTERED_SET", py_none(), a_torpedo(vm, t->shot));
    }
}

/* --- marks: a place with a name --- */

static int mark_named(const char *name)
{
    for (int i = 0; name[0] && i < MANY_MARKS; i++) if (g_marks[i].set && !strcmp(g_marks[i].name, name)) return i;
    return -1;
}
#define WITH_MARK const i32 at = py_host_id(self) - MARKS; IDLE; \
    if (at < 0 || at >= MANY_MARKS || !g_marks[at].set) return py_raise(vm, "RuntimeError", "that placement is gone")
FN(mark_name) { WITH_MARK; return py_str(vm, g_marks[at].name); }
FN(mark_at) { WITH_MARK; return bc_script_point(vm, g_marks[at].at); }
FN(mark_put)
{
    WITH_MARK;
    const bc_vec3_t *to = A_POINT(0);
    if (!to) return no_point(vm);
    g_marks[at].at = *to;
    return py_none();
}
FN(mark_radius) { WITH_MARK; return py_float(0.0); }
static py_val mark_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", thing_id }, { "GetName", mark_name }, { "GetWorldLocation", mark_at }, { "GetTranslate", mark_at },
        { "SetTranslate", mark_put }, { "UpdateNodeOnly", nothing_more }, { "GetRadius", mark_radius },
        { "GetContainingSet", the_set },
    };
    return FIND(LIST);
}
static const py_type MARK = { "PlacementObject", mark_attr };
FN(mark_make)                                       /* (name, set, ...); the oldest makes room */
{
    IDLE;
    if (!n || !py_text(arg[0])[0]) return py_raise(vm, "TypeError", "a name");
    int i = mark_named(py_text(arg[0]));
    if (i < 0) {
        i = g_next_mark;
        g_next_mark = (g_next_mark + 1) % MANY_MARKS;
    }
    memset(&g_marks[i], 0, sizeof(g_marks[i]));
    snprintf(g_marks[i].name, sizeof(g_marks[i].name), "%s", py_text(arg[0]));
    g_marks[i].set = true;
    return py_host_obj(vm, &MARK, MARKS + i, 0);
}
FN(mark_find) { IDLE; const int i = n > 1 ? mark_named(py_text(arg[1])) : -1; return i < 0 ? py_none() : py_host_obj(vm, &MARK, MARKS + i, 0); }

/* --- App --- */

static py_val directions_attr(py_vm *vm, py_val self, const char *name)
{
    static const number LIST[] = {
        { "DIRECTION_MODEL_SPACE", IN_SHIP }, { "DIRECTION_WORLD_SPACE", IN_WORLD },
        { "GREEN_ALERT", 0 }, { "YELLOW_ALERT", 1 }, { "RED_ALERT", 2 },
    };
    (void)vm; (void)self;
    return find_number(LIST, COUNT(LIST), name);
}
static const py_type DIRECTIONS = { "class", directions_attr };

py_val bc_script_helm_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "Planet_Cast", cast_body }, { "Torpedo_Cast", cast_torpedo }, { "Torpedo_GetObjectByID", torpedo_by_id },
        { "AIScriptAssist_GetIncomingTorpIDsInSet", coming }, { "AIScriptAssist_TorpIsIncoming", is_coming },
        { "PlacementObject_Create", mark_make }, { "PlacementObject_GetObject", mark_find },
    };
    const py_val self = py_none();
    if (!strcmp(name, "ShipClass") || !strcmp(name, "PhysicsObjectClass")) return py_host_obj(vm, &DIRECTIONS, 0, 0);
    if (!strcmp(name, "CT_TORPEDO")) return py_int(BC_SCRIPT_CT_TORPEDO);
    return FIND(LIST);
}
