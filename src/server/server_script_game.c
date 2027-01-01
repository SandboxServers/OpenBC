/* What the scripts of a modded game see of it, and when they are called.
 *
 * So far that is one thing: a torpedo hits a ship, and Effects.TorpedoShieldHit or
 * TorpedoHullHit is called as the game calls them, after the plain damage is done. What can
 * change on the server is in the tables SHIELDS and SYSTEM below and nowhere else: the shields
 * of the ship that was hit, and the health of its hull, reactor, impulse engines and weapons.
 * A script may put a part of it off (server_script_later.c): it is called again then, and the
 * ship is the one it kept.
 * Everything for the eye and the ear is there to be asked for and does nothing. Whatever else
 * a script wants it does not get: the call ends there, and the hit stays the plain one it was. */
#include "openbc/log.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_scripts.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "server_script_game.h"
#include "server_script_later.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What one call may take, and all calls of one tick together: 200,000 steps are 1 to 9 ms of
 * a tick's 33 on a processor of 2012, whatever the script does. A mod's special torpedo
 * takes 1,500 to 2,700. One that goes on for longer with what is only for the eye, a thousand
 * sparks one by one, is let go to its end in the trial only: that shows after how many steps
 * it changes nothing more, and there it ends in play. */
#define CALL_STEPS  100000u
#define TICK_STEPS  200000u
#define TRIAL_STEPS 1000000u
#define START_STEPS 40000000u                   /* loading them, once */
#define MOST_KINDS  256
/* All the trials of a start together. One of a mod's weapons with a thousand sparks takes a
 * hundred million, and that is two seconds. */
static u64 g_most_tried = 800000000u;

enum { SHIELD_HIT, HULL_HIT, HOOKS };
static const char *const HOOK[HOOKS] = { "TorpedoShieldHit", "TorpedoHullHit" };

/* The systems a script can have of a ship */
enum { HULL, REACTOR, ENGINES, PHASERS, TUBES, CANNONS, SYSTEMS };
/* A script's number for one: the system, and above these bits which part of it, from 1; 0: itself */
enum { PART_SHIFT = 8, TRIAL_CHILDREN = 2, CHANGED_SHIPS = 4 };

/* How a ship was before a call touched it, and which systems that left damaged, in that order */
typedef struct {
    int slot;
    f32 shield[BC_MAX_SHIELD_FACINGS], drained[BC_MAX_SHIELD_FACINGS], health[BC_MAX_SUBSYSTEMS], hull;
    u8 changed[BC_MAX_SUBSYSTEMS];
    int changes;
} was;

/* A kind of hit whose script does more to the ship than a picture and a sound. The game's
 * scripts know a projectile by nothing but its damage. */
typedef struct { f32 damage; int hook; bool off, said; u32 dearest, ends; } special;  /* ends: 0, by itself */

static struct {
    py_vm *vm;
    special kind[MOST_KINDS];
    int kinds;
    /* the hit it is about */
    int slot;                                   /* of the ship, 0: there is none, the trial's */
    i32 ship;
    f32 damage, radius;
    bool asked;                                 /* it went for the ship itself */
    bool asked_kind, never_said;                /* what kind of ship it is; the data has no word on it */
    bool later, later_said;                     /* a clock's call: any ship it kept will do */
    int at;                                     /* the slot of the ship looked up last */
    was was[CHANGED_SHIPS];
    int touched;
    const bc_ship_class_t *trial_class;         /* NULL: no ship is known at all */
    f32 trial[BC_MAX_SHIELD_FACINGS], trial_system[SYSTEMS + TRIAL_CHILDREN], trial_most, trial_radius;
    f32 tick;                                   /* game time of the last call */
    u32 tick_steps;
    bool tick_said;
    u32 dice;
    u32 dearest;                                /* steps of the trial's longest call */
    u64 tried;                                  /* steps of all its calls so far */
    u32 acted, settled;                         /* steps at its last change: this call, the trial's latest */
    int loaded;                                 /* the trial's dice: 1 all lowest, 2 all highest */
} g_run;

/* --- things that only look or sound --- */

static py_val nothing(void) { return (py_val){ .kind = PY_NULL }; }

static py_val a_thing(py_vm *vm, py_val self, const py_val *arg, int n);
static py_val thing_attr(py_vm *vm, py_val self, const char *name)
{
    (void)self;
    return name[0] == '_' ? nothing() : py_native(vm, name, a_thing, py_none());
}
static const py_type THING = { "Effect", thing_attr };

static py_val a_thing(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)self; (void)arg; (void)n;
    return py_host_obj(vm, &THING, 0, 0);
}
static py_val no_answer(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self; (void)arg; (void)n;
    return py_none();
}

/* --- the ship that was hit --- */

/* Only that one: a script may have kept another from an earlier hit. The number is looked
 * up each time. NULL without an exception: the trial's. */
static bool ship_is_there(py_vm *vm, py_val self, bc_ship_state_t **ship, const bc_ship_class_t **cls)
{
    *ship = NULL;
    *cls = NULL;
    if (!g_run.slot && py_host_id(self) == 0) return true;
    const int slot = g_run.slot ? find_hit_ship(py_host_id(self)) : 0;
    if (slot <= 0 || (!g_run.later && (py_host_id(self) != g_run.ship || slot != g_run.slot))) {
        py_raise(vm, "RuntimeError", "that is not the ship that was hit");
        return false;
    }
    g_run.at = slot;
    *ship = &g_peers.peers[slot].ship;
    *cls = bc_registry_get_ship(&g_registry, g_peers.peers[slot].class_index);
    if (!*cls) py_raise(vm, "RuntimeError", "nothing is known of that ship");
    return *cls != NULL;
}

/* Before the ship looked up last is changed. NULL: raised, they are too many. */
static was *remember(py_vm *vm)
{
    for (int i = 0; i < g_run.touched; i++) if (g_run.was[i].slot == g_run.at) return &g_run.was[i];
    if (g_run.touched == CHANGED_SHIPS) {
        py_raise(vm, "RuntimeError", "too many ships at once");
        return NULL;
    }
    const bc_ship_state_t *ship = &g_peers.peers[g_run.at].ship;
    was *w = &g_run.was[g_run.touched++];
    w->slot = g_run.at;
    w->hull = ship->hull_hp;
    w->changes = 0;
    memcpy(w->shield, ship->shield_hp, sizeof(w->shield));
    memcpy(w->drained, ship->shield_drained, sizeof(w->drained));
    memcpy(w->health, ship->subsystem_hp, sizeof(w->health));
    return w;
}
static void take_back(void)
{
    for (int i = 0; i < g_run.touched; i++) {
        const was *w = &g_run.was[i];
        bc_ship_state_t *ship = &g_peers.peers[w->slot].ship;
        memcpy(ship->shield_hp, w->shield, sizeof(w->shield));
        memcpy(ship->shield_drained, w->drained, sizeof(w->drained));
        memcpy(ship->subsystem_hp, w->health, sizeof(w->health));
        ship->hull_hp = w->hull;
    }
    bc_script_later_undo();
}
static void announce(void)
{
    for (int i = 0; i < g_run.touched; i++)
        for (int k = 0; k < g_run.was[i].changes; k++) bc_announce_damage(g_run.was[i].slot, g_run.was[i].changed[k]);
}

static bool facing_of(py_vm *vm, const py_val *arg, int n, int want, int *facing)
{
    *facing = n == want && arg[0].kind == PY_INT ? (int)arg[0].u.i : -1;
    if (*facing >= 0 && *facing < BC_MAX_SHIELD_FACINGS) return true;
    py_raise(vm, "ValueError", "there is no such side of the shields");
    return false;
}
static py_val get_cur_shields(py_vm *vm, py_val self, const py_val *arg, int n)
{
    int i;
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    if (!facing_of(vm, arg, n, 1, &i) || !ship_is_there(vm, self, &ship, &cls)) return nothing();
    return py_float(ship ? ship->shield_hp[i] : g_run.trial[i]);
}
static py_val get_max_shields(py_vm *vm, py_val self, const py_val *arg, int n)
{
    int i;
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    if (!facing_of(vm, arg, n, 1, &i) || !ship_is_there(vm, self, &ship, &cls)) return nothing();
    return py_float(cls ? cls->shield_hp[i] : g_run.trial_most);
}
/* As ShieldClass::SetCurShields: from nothing to all there can be. How full a side counts as
 * when it is hit is still that of the last charge, so what is taken is written down as a
 * hit's is. */
static py_val set_cur_shields(py_vm *vm, py_val self, const py_val *arg, int n)
{
    int i;
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    if (!facing_of(vm, arg, n, 2, &i) || !ship_is_there(vm, self, &ship, &cls)) return nothing();
    if (arg[1].kind != PY_INT && arg[1].kind != PY_FLOAT) return py_raise(vm, "TypeError", "not a number");
    g_run.acted = py_steps(vm);
    const f32 most = cls ? cls->shield_hp[i] : g_run.trial_most;
    const double want = py_number(arg[1], 0.0);
    const f32 now = !(want > 0.0) ? 0.0f : want > (double)most ? most : (f32)want;
    if (!ship) {
        g_run.trial[i] = now;
        return py_none();
    }
    if (now == ship->shield_hp[i]) return py_none();
    if (!remember(vm)) return nothing();
    TEL("script.shield", g_run.at, TEL_N("facing", i), TEL_N("before", ship->shield_hp[i]),
        TEL_N("after", now));
    ship->shield_drained[i] += ship->shield_hp[i] - now;
    ship->shield_hp[i] = now;
    return py_none();
}

typedef struct { const char *name; py_fn fn; } entry;

/* What a script can change on the server: this, and SYSTEM below. */
static const entry SHIELDS[] = {
    { "GetCurShields", get_cur_shields }, { "GetMaxShields", get_max_shields },
    { "SetCurShields", set_cur_shields },
};

static py_val find(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native(vm, name, list[i].fn, self);
    return nothing();
}
#define FIND(list, name, self) find(vm, list, sizeof(list) / sizeof((list)[0]), name, self)

static py_val shields_attr(py_vm *vm, py_val self, const char *name) { return FIND(SHIELDS, name, self); }
static const py_type SHIELDS_TYPE = { "ShieldClass", shields_attr };

static py_val get_shields(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return py_host_obj(vm, &SHIELDS_TYPE, py_host_id(self), 0);
}

/* --- its systems --- */

/* The one of the ship's systems that holds all weapons of a kind; NULL: it has none. */
static const bc_ss_entry_t *weapons_of(const bc_ship_class_t *cls, const char *type)
{
    f32 most;
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        const bc_subsystem_def_t *def = bc_ship_part(cls, e->hp_index, &most);
        if (!strcmp(def ? def->type : e->weapons, type)) return e;
    }
    return NULL;
}
static int find_system(const bc_ship_class_t *cls, int which)
{
    static const char *const WEAPONS[] = { "phaser", "torpedo_tube", "pulse_weapon" };
    if (which == HULL) return bc_ship_hull_index(cls);
    if (which >= PHASERS) {
        const bc_ss_entry_t *e = weapons_of(cls, WEAPONS[which - PHASERS]);
        return e ? e->hp_index : -1;
    }
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++)
        if (!strcmp(cls->subsystems[i].type, which == REACTOR ? "power" : "impulse_engine")) return i;
    return -1;
}
/* The system with this place, as what it is made of; NULL: it is no system of its own. */
static const bc_ss_entry_t *entry_at(const bc_ship_class_t *cls, int hp)
{
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].hp_index == hp) return &cls->ser_list.entries[i];
    return NULL;
}
static const py_type SYSTEM_PART;
static py_val a_system(py_vm *vm, py_val self, int which)
{
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    if (!ship_is_there(vm, self, &ship, &cls)) return nothing();
    if (cls && find_system(cls, which) < 0) return py_none();    /* the game has none either */
    return py_host_obj(vm, &SYSTEM_PART, py_host_id(self), which);
}
static py_val get_hull(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, HULL);
}
static py_val get_reactor(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, REACTOR);
}
static py_val get_engines(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, ENGINES);
}
static py_val get_phasers(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, PHASERS);
}
static py_val get_tubes(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, TUBES);
}
static py_val get_cannons(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return a_system(vm, self, CANNONS);
}

/* The health of the system a script holds, and where the ship keeps it: at is -1 in the trial. */
typedef struct { bc_ship_state_t *ship; const bc_ship_class_t *cls; int at; f32 now, most; } system_state;
static bool look_up(py_vm *vm, py_val self, system_state *s)
{
    const int which = py_host_more(self) & ((1 << PART_SHIFT) - 1), part = py_host_more(self) >> PART_SHIFT;
    if (!ship_is_there(vm, self, &s->ship, &s->cls)) return false;
    s->at = -1;
    if (!s->ship && part > TRIAL_CHILDREN) {        /* kept from a real ship */
        py_raise(vm, "RuntimeError", "the ship has no such system");
        return false;
    }
    s->now = s->ship ? 0.0f : g_run.trial_system[part ? SYSTEMS + part - 1 : which];
    s->most = g_run.trial_most;
    if (!s->ship) return true;
    s->at = find_system(s->cls, which);
    if (part) {
        const bc_ss_entry_t *e = entry_at(s->cls, s->at);
        s->at = e && part <= e->child_count ? e->child_hp_index[part - 1] : -1;
    }
    if (s->at < 0 || !bc_ship_part(s->cls, s->at, &s->most)) {
        py_raise(vm, "RuntimeError", "the ship has no such system");
        return false;
    }
    s->now = s->ship->subsystem_hp[s->at];
    return true;
}
static py_val get_condition(py_vm *vm, py_val self, const py_val *arg, int n)
{
    system_state s;
    (void)arg; (void)n;
    return look_up(vm, self, &s) ? py_float(s.now) : nothing();
}
static py_val get_max_condition(py_vm *vm, py_val self, const py_val *arg, int n)
{
    system_state s;
    (void)arg; (void)n;
    return look_up(vm, self, &s) ? py_float(s.most) : nothing();
}
static py_val get_condition_percentage(py_vm *vm, py_val self, const py_val *arg, int n)
{
    system_state s;
    (void)arg; (void)n;
    if (!look_up(vm, self, &s)) return nothing();
    return py_float(s.most > 0.0f ? s.now / s.most : 0.0f);
}
/* As ShipSubsystem::SetCondition: no more than all there can be, and what is left damaged goes
 * on the repair list. Nothing more: a hull at 0 does not end the ship, the next hit that gets
 * to it does. */
static py_val change(py_vm *vm, py_val self, const py_val *arg, int n, bool share)
{
    system_state s;
    if (!look_up(vm, self, &s)) return nothing();
    if (n != 1 || (arg[0].kind != PY_INT && arg[0].kind != PY_FLOAT)) return py_raise(vm, "TypeError", "not a number");
    const double want = py_number(arg[0], 0.0) * (share ? (double)s.most : 1.0);
    const f32 now = !(want > 0.0) ? 0.0f : want > (double)s.most ? s.most : (f32)want;
    const int which = py_host_more(self), part = which >> PART_SHIFT;
    g_run.acted = py_steps(vm);
    if (!s.ship) {
        g_run.trial_system[part ? SYSTEMS + part - 1 : which] = now;
        return py_none();
    }
    was *w = remember(vm);
    if (!w) return nothing();
    TEL("script.system", g_run.at, TEL_N("index", s.at), TEL_N("before", s.now), TEL_N("after", now));
    if (which == HULL) bc_ship_set_hull_hp(s.ship, s.cls, now);
    else s.ship->subsystem_hp[s.at] = now;
    int k = 0;
    while (k < w->changes && w->changed[k] != s.at) k++;
    if (k == w->changes && now < s.most) w->changed[w->changes++] = (u8)s.at;
    return py_none();
}
static py_val set_condition(py_vm *vm, py_val self, const py_val *arg, int n)
{
    return change(vm, self, arg, n, false);
}
static py_val set_condition_percentage(py_vm *vm, py_val self, const py_val *arg, int n)
{
    return change(vm, self, arg, n, true);
}
/* What it is made of: engines, banks or tubes. In the trial there are two. */
static py_val get_part_count(py_vm *vm, py_val self, const py_val *arg, int n)
{
    system_state s;
    (void)arg; (void)n;
    if (!look_up(vm, self, &s)) return nothing();
    const bc_ss_entry_t *e = s.ship ? entry_at(s.cls, s.at) : NULL;
    return py_int(py_host_more(self) >> PART_SHIFT ? 0 : !s.ship ? TRIAL_CHILDREN : e ? e->child_count : 0);
}
static py_val get_part(py_vm *vm, py_val self, const py_val *arg, int n)
{
    const py_val count = get_part_count(vm, self, arg, n);
    if (!count.kind) return nothing();
    if (n != 1 || arg[0].kind != PY_INT || arg[0].u.i < 0 || arg[0].u.i >= count.u.i) return py_none();
    return py_host_obj(vm, &SYSTEM_PART, py_host_id(self), py_host_more(self) | (arg[0].u.i + 1) << PART_SHIFT);
}
static const entry SYSTEM[] = {
    { "GetCondition", get_condition }, { "GetMaxCondition", get_max_condition },
    { "GetConditionPercentage", get_condition_percentage },
    { "SetCondition", set_condition }, { "SetConditionPercentage", set_condition_percentage },
    { "GetNumChildSubsystems", get_part_count }, { "GetChildSubsystem", get_part },
};
static py_val system_part_attr(py_vm *vm, py_val self, const char *name) { return FIND(SYSTEM, name, self); }
static const py_type SYSTEM_PART = { "ShipSubsystem", system_part_attr };

/* --- what kind of ship it is --- */

static const bc_ship_class_t *kind_of_ship(py_vm *vm, py_val self)
{
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    if (!ship_is_there(vm, self, &ship, &cls)) return NULL;
    g_run.asked_kind = true;
    if (!cls) cls = g_run.trial_class;
    if (cls && cls->species_known) return cls;
    g_run.never_said = true;
    py_raise(vm, "RuntimeError", "the ship data does not say what species a ship is");
    return NULL;
}
static py_val get_species(py_vm *vm, py_val self, const py_val *arg, int n)
{
    const bc_ship_class_t *cls = kind_of_ship(vm, self);
    (void)arg; (void)n;
    return cls ? py_int(cls->species) : nothing();
}
static py_val is_stationary(py_vm *vm, py_val self, const py_val *arg, int n)
{
    const bc_ship_class_t *cls = kind_of_ship(vm, self);
    (void)arg; (void)n;
    return cls ? py_int(cls->stationary) : nothing();
}
static py_val property_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry PROPERTY[] = { { "GetSpecies", get_species }, { "IsStationary", is_stationary } };
    return FIND(PROPERTY, name, self);
}
static const py_type PROPERTY_TYPE = { "ShipProperty", property_attr };
static py_val get_property(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)arg; (void)n;
    return py_host_obj(vm, &PROPERTY_TYPE, py_host_id(self), 0);
}

static py_val get_radius(py_vm *vm, py_val self, const py_val *arg, int n)
{
    bc_ship_state_t *ship;
    const bc_ship_class_t *cls;
    (void)arg; (void)n;
    if (!ship_is_there(vm, self, &ship, &cls)) return nothing();
    return py_float(cls ? cls->radius : g_run.trial_radius);
}
static py_val ship_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LOOKS[] = {
        { "GetContainingSet", a_thing }, { "GetNode", a_thing }, { "GetRandomPointOnModel", a_thing },
        { "CallNextHandler", no_answer },
    };
    static const entry SHIP[] = {
        { "GetShields", get_shields }, { "GetRadius", get_radius }, { "GetHull", get_hull },
        { "GetPowerSubsystem", get_reactor }, { "GetImpulseEngineSubsystem", get_engines },
        { "GetPhaserSystem", get_phasers }, { "GetTorpedoSystem", get_tubes },
        { "GetPulseWeaponSystem", get_cannons }, { "GetShipProperty", get_property },
    };
    py_val v = FIND(LOOKS, name, self);
    if (!v.kind) v = bc_script_later_ship(vm, self, name);
    if (v.kind || name[0] == '_') return v;
    g_run.asked = true;
    return FIND(SHIP, name, self);
}
static const py_type SHIP_TYPE = { "ShipClass", ship_attr };

/* --- the hit --- */

static py_val get_damage(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self; (void)arg; (void)n;
    return py_float(g_run.damage);
}
static py_val get_blast(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self; (void)arg; (void)n;
    return py_float(g_run.radius);
}
static py_val event_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry EVENT[] = {
        { "GetDamage", get_damage }, { "GetRadius", get_blast }, { "GetTargetObject", a_thing },
        { "GetObjectHitPoint", a_thing }, { "GetObjectHitNormal", a_thing },
    };
    return FIND(EVENT, name, self);
}
static const py_type EVENT_TYPE = { "WeaponHitEvent", event_attr };

/* --- App --- */

static py_val cast(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self;
    return n == 1 && py_host_type(arg[0]) == &SHIP_TYPE ? arg[0] : py_none();
}
/* From 0 to one less than asked for. Dice of the scripts' own: nothing else rolls them. */
static py_val get_random_number(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)self;
    if (n < 1 || arg[0].kind != PY_INT || arg[0].u.i <= 0) return py_raise(vm, "ValueError", "a number above 0");
    if (g_run.loaded) return py_int(g_run.loaded == 1 ? 0 : arg[0].u.i - 1);
    g_run.dice = g_run.dice * 1103515245u + 12345u;
    return py_int((i32)((g_run.dice >> 8) % (u32)arg[0].u.i));
}
static py_val zero(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self; (void)arg; (void)n;
    return py_int(0);
}
static py_val system_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry WRAPPER[] = { { "GetRandomNumber", get_random_number } };
    return FIND(WRAPPER, name, self);
}
static const py_type SYSTEM_TYPE = { "SystemWrapper", system_attr };

typedef struct { const char *name; i32 value; } number;
static py_val a_number(const number *list, size_t count, const char *name)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_int(list[i].value);
    return nothing();
}
static py_val sides_attr(py_vm *vm, py_val self, const char *name)
{
    static const number SIDES[] = { { "NUM_SHIELDS", BC_MAX_SHIELD_FACINGS } };
    (void)vm; (void)self;
    return a_number(SIDES, 1, name);
}
static const py_type SIDES_TYPE = { "ShieldClass", sides_attr };
static py_val detail_attr(py_vm *vm, py_val self, const char *name)
{
    static const number DETAIL[] = { { "LOW", 0 }, { "MEDIUM", 1 }, { "HIGH", 2 } };
    (void)vm; (void)self;
    return a_number(DETAIL, 3, name);
}
static const py_type DETAIL_TYPE = { "EffectController", detail_attr };

static py_val app_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry APP[] = {
        { "ObjectClass_Cast", cast }, { "ShipClass_Cast", cast },
        { "EffectController_GetEffectLevel", zero },    /* nobody watches here: the least */
        { "TGModelUtils_CastNodeToAVObject", a_thing },
        { "TGProfilingInfo_StartTiming", a_thing }, { "TGProfilingInfo_StopTiming", a_thing },
        { "TGSequence_Create", a_thing }, { "TGSoundAction_Create", a_thing },
        { "TGAction_CreateNull", a_thing }, { "EffectAction_Create", a_thing },
        { "AnimTSParticleController_Create", a_thing },
        { "ExplosionPlumeController_Create", a_thing },
        { "SparkParticleController_Create", a_thing },
    };
    static const struct { const char *name; const py_type *type; } THINGS[] = {
        { "g_kSystemWrapper", &SYSTEM_TYPE }, { "ShieldClass", &SIDES_TYPE },
        { "EffectController", &DETAIL_TYPE }, { "g_kIconManager", &THING },
    };
    for (size_t i = 0; i < sizeof(THINGS) / sizeof(THINGS[0]); i++)
        if (!strcmp(THINGS[i].name, name)) return py_host_obj(vm, THINGS[i].type, 0, 0);
    const py_val later = bc_script_later_app(vm, name);
    return later.kind ? later : FIND(APP, name, self);
}
static const py_type APP_TYPE = { "App", app_attr };

/* --- calling them --- */

static const char *why_not(void)
{
    const char *e = py_error(g_run.vm);
    return !strncmp(e, "stopped: a script ran", 21) ? "steps" :
           !strncmp(e, "stopped: the scripts use", 24) || !strncmp(e, "stopped: no memory", 18) ? "memory" :
           !strncmp(e, "RuntimeError: maximum recursion", 31) ? "depth" :
           !strncmp(e, "AttributeError", 14) ? "refused" : "error";
}

/* Calls it for the hit that is set in g_run. With `looks`, what is left of it after these
 * steps is only for the eye, and it may end there. */
static bool call(int hook, u32 steps, bool looks)
{
    py_vm *vm = g_run.vm;
    py_val effects, fn, result;
    py_budget(vm, steps);
    if (!py_import(vm, "Effects", &effects)) return false;      /* it is loaded already */
    const py_val arg[2] = { py_host_obj(vm, &SHIP_TYPE, g_run.ship, 0), py_host_obj(vm, &EVENT_TYPE, 0, 0) };
    py_keep(vm, "ship", arg[0]);
    py_keep(vm, "event", arg[1]);
    const u64 began = bc_us_now();
    g_run.acted = 0;
    g_run.touched = 0;
    bc_script_later_mark();
    const bool whole = py_get(vm, effects, HOOK[hook], &fn) && py_call(vm, fn, arg, 2, &result);
    const bool ok = whole || (looks && !strcmp(why_not(), "steps"));
    TEL("script.call", g_run.slot ? g_run.slot : -1, TEL_S("hook", HOOK[hook]),
        TEL_N("us", bc_us_now() - began), TEL_N("steps", py_steps(vm)), TEL_N("memory", py_memory(vm)),
        TEL_N("ok", ok), TEL_N("trial", !g_run.slot), TEL_S("why", whole ? "" : ok ? "looks" : why_not()));
    return ok;
}

/* The function that waited at the ship for what a clock was to send it. */
static bool call_later(const char *name, i32 ship, u32 steps)
{
    py_vm *vm = g_run.vm;
    char module[96];
    const char *dot = strrchr(name, '.');
    py_val in, fn, result;
    bool ok = false;
    g_run.touched = 0;
    bc_script_later_mark();
    py_budget(vm, steps);
    snprintf(module, sizeof(module), "%.*s", dot ? (int)(dot - name) : 0, name);
    const py_val arg[2] = { py_host_obj(vm, &SHIP_TYPE, ship, 0), py_host_obj(vm, &EVENT_TYPE, 0, 0) };
    py_keep(vm, "ship", arg[0]);
    py_keep(vm, "event", arg[1]);
    const u64 began = bc_us_now();
    if (!dot) py_raise(vm, "ValueError", "not the name of a function");
    else ok = py_import(vm, module, &in) && py_get(vm, in, dot + 1, &fn) && py_call(vm, fn, arg, 2, &result);
    TEL("script.call", g_run.slot ? g_run.slot : -1, TEL_S("hook", dot ? dot + 1 : name),
        TEL_N("us", bc_us_now() - began), TEL_N("steps", py_steps(vm)), TEL_N("memory", py_memory(vm)),
        TEL_N("ok", ok), TEL_N("trial", !g_run.slot), TEL_S("why", ok ? "" : why_not()));
    return ok;
}

enum { WAITING = 8 };
typedef char waiting[WAITING][96];
static int who_waits(i32 ship, int type, waiting names)
{
    const char *name;
    int count = 0;
    while (count < WAITING && (name = bc_script_later_waits(ship, type, count)) != NULL)
        snprintf(names[count++], sizeof(names[0]), "%s", name);
    return count;
}
/* One may have sent another away in the meantime. */
static bool still_waits(i32 ship, int type, const char *fn)
{
    const char *name;
    for (int i = 0; (name = bc_script_later_waits(ship, type, i)) != NULL; i++) if (!strcmp(name, fn)) return true;
    return false;
}

/* All that the trial's call has put off, at once. */
static bool try_later(void)
{
    i32 ship;
    int type;
    bool good = true;
    for (int k = 0; good && k < WAITING && bc_script_later_due(0.0f, true, &ship, &type); k++) {
        waiting names;
        const int count = who_waits(ship, type, names);
        for (int i = 0; good && i < count; i++) {
            if (!still_waits(ship, type, names[i])) continue;
            good = call_later(names[i], ship, CALL_STEPS);
            g_run.tried += py_steps(g_run.vm);
        }
    }
    return good;
}

static const f32 MOST[] = { 1.0f, 100.0f, 500.0f, 1000.0f, 3000.0f, 10000.0f, 200000.0f };
static const f32 FULL[] = { 1.0f, 0.5f, 0.05f, 0.0f };

static bool try_once(int hook, f32 damage, int m, int part, const bc_ship_class_t *cls, bool *asked)
{
    g_run.trial_class = cls;
    g_run.trial_most = MOST[m];
    g_run.trial_radius = m % 2 ? 0.2f : 20.0f;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) g_run.trial[i] = MOST[m] * FULL[part];
    for (int i = 0; i < SYSTEMS + TRIAL_CHILDREN; i++) g_run.trial_system[i] = MOST[m] * FULL[part];
    g_run.slot = g_run.ship = 0;
    g_run.damage = damage;
    g_run.radius = part % 2 ? 0.01f : 5.0f;
    g_run.loaded = (m + part) % 4;
    if (g_run.loaded == 3) g_run.loaded = 0;
    g_run.asked = false;
    const bool good = call(hook, TRIAL_STEPS, false);
    g_run.tried += py_steps(g_run.vm);
    if (py_steps(g_run.vm) > g_run.dearest) g_run.dearest = py_steps(g_run.vm);
    if (g_run.acted > g_run.settled) g_run.settled = g_run.acted;
    const bool whole = good && try_later();
    *asked |= g_run.asked;
    bc_script_later_forget();
    return whole;
}

typedef struct { bool asked, went, tripped; } kinds_tried;

/* A script that looks the kind of ship up in a list of its own may find nothing there for one
 * of them. That is its own slip, on any server, and no reason to do without it for the others. */
static bool try_kind_of_ship(int hook, f32 damage, int m, int part, const bc_ship_class_t *cls, bool *asked,
                             kinds_tried *kinds)
{
    g_run.asked_kind = false;
    bool good = try_once(hook, damage, m, part, cls, asked);
    if (!g_run.asked_kind) return good;
    kinds->asked = true;
    const char *e = py_error(g_run.vm);
    if (good) kinds->went = true;
    else if (!strncmp(e, "IndexError", 10) || !strncmp(e, "KeyError", 8)) good = kinds->tripped = true;
    return good;
}

/* One kind of hit on ships that are not there: with shields and systems from none to more than
 * any ship has, small and large, with a small and a large blast, and with the lowest, the
 * highest and other dice. All of them each time: a script that did nothing to the first ship
 * may be one that waits for another. One that asks what kind of ship it is gets every kind the
 * data has. True: the script never failed, but for kinds of ship it has no place for itself.
 * asked: it wanted to know or change something of the ship, on any of them. Once all the
 * trials have taken too much, it tells nothing. */
static bool try_hit(int hook, f32 damage, bool *asked)
{
    const bc_ship_class_t *ships = g_registry.ships;
    const int count = g_registry.ship_count;
    kinds_tried kinds = { 0 };
    bool good = true;
    *asked = false;
    g_run.dearest = g_run.settled = 0;
    for (int k = 0; k < 28 && good && g_run.tried < g_most_tried; k++)
        good = try_kind_of_ship(hook, damage, k / 4, k % 4, count ? &ships[k % count] : NULL, asked, &kinds);
    for (int s = 0; s < count && good && kinds.asked && g_run.tried < g_most_tried; s++) {
        int same = 0;
        while (ships[same].species != ships[s].species || ships[same].stationary != ships[s].stationary ||
               ships[same].species_known != ships[s].species_known) same++;
        for (int part = 0; same == s && part < 4 && good; part += 2)
            good = try_kind_of_ship(hook, damage, 3 + part, part, &ships[s], asked, &kinds);
    }
    g_run.loaded = 0;
    g_run.trial_class = NULL;
    return good && (!kinds.tripped || kinds.went);
}

/* Which kinds of hit are to call a script at all is found out before anybody plays, on the
 * shields and on the hull. One that fails in play after all is named then. */
static void try_kind(const char *name, f32 damage, int *told)
{
    for (int i = 0; i < g_run.kinds; i++) if (g_run.kind[i].damage == damage) return;
    if (g_run.tried >= g_most_tried) return;
    const int before = g_run.kinds;
    bool special_one = false, lacking = false;
    for (int hook = 0; hook < HOOKS; hook++) {
        bool asked;
        const bool ok = try_hit(hook, damage, &asked);
        if (g_run.tried >= g_most_tried) {
            g_run.kinds = before;
            LOG_WARN("init", "  %s (damage %g): trying the scripts out took too long, so its hits do plain damage "
                     "only, and those of every weapon after it. The scripts of the weapons are too long",
                     name, (double)damage);
            return;
        }
        if (ok && !asked) continue;
        /* Twice what was seen, for the ship that takes it another way round. */
        const u32 ends = g_run.dearest > CALL_STEPS ? g_run.settled * 2 + 1000 : 0;
        if (!ok || ends > CALL_STEPS) {
            LOG_DEBUG("init", "%s for %s: %s", HOOK[hook], name,
                      ok ? "it takes too long to change the ship" : py_error(g_run.vm));
            lacking = true;
            continue;
        }
        if (g_run.kinds == MOST_KINDS) return;
        g_run.kind[g_run.kinds++] = (special){ .damage = damage, .hook = hook, .ends = ends,
                                                .dearest = ends ? ends : g_run.dearest };
        special_one = true;
    }
    if (lacking) LOG_WARN("init", "  %s (damage %g): not all its script does to a ship is possible here yet, "
                          "so its hits %s", name, (double)damage, special_one ?
                          "on the shields or on the hull do plain damage only" : "do plain damage only");
    if (!special_one) return;
    LOG_INFO("init", "  %s (damage %g): its script changes the ship that is hit", name, (double)damage);
    (*told)++;
}

/* There to be imported, and nothing in it: whoever wants something of it ends there. */
static py_val nothing_attr(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self; (void)name;
    return nothing();
}
static const py_type EMPTY = { "module", nothing_attr };

/* In the game the mission's script is loaded before anybody fires, and a mod may choose there
 * which ships it has, for its weapons to look up later. Only its head matters, and that may end
 * where it wants what the hits have no use for, or at a file nobody has looked at. */
static void load_mission(const py_host *host)
{
    static const char *const LEFT_OUT[] = {
        "loadspacehelper", "MissionLib", "Tactical", "Tactical.Interface", "Tactical.Interface.ShieldPercentages",
    };
    py_val in;
    for (size_t i = 0; i < sizeof(LEFT_OUT) / sizeof(LEFT_OUT[0]); i++)
        py_keep(g_run.vm, LEFT_OUT[i], py_module(g_run.vm, LEFT_OUT[i], &EMPTY));
    if (host->pass_over) host->pass_over(host->ctx, true);
    const bool whole = py_import(g_run.vm, g_map_name, &in);
    const char *passed = host->pass_over ? host->pass_over(host->ctx, false) : NULL;
    if (passed)
        LOG_INFO("init", "scripts/%s is not a known file, so the weapons' scripts go without what %s "
                 "chooses at its start", passed, g_map_name);
    else if (!whole)
        LOG_DEBUG("init", "The hits have of %s what comes before: %s", g_map_name, py_error(g_run.vm));
}

bool bc_script_game_start(const py_host *host, char *why, size_t room)
{
    py_val effects;
    int told = 0;
    bc_script_game_stop();
    g_run.dice = 1;
    g_run.tick = -1.0f;
    py_host mine = *host;
    mine.steps = START_STEPS;
    g_run.vm = py_new(&mine);
    if (!g_run.vm) {
        snprintf(why, room, "there is no memory for the scripts");
        return false;
    }
    py_keep(g_run.vm, "App", py_module(g_run.vm, "App", &APP_TYPE));
    load_mission(host);
    if (!py_import(g_run.vm, "Effects", &effects)) {
        snprintf(why, room, "The script Effects does not run here: %.300s", py_error(g_run.vm));
        bc_script_game_stop();
        return false;
    }
    for (int hook = 0; hook < HOOKS; hook++) {
        py_val fn;
        if (py_get(g_run.vm, effects, HOOK[hook], &fn)) continue;
        LOG_WARN("init", "The scripts have no Effects.%s: every hit is a plain one", HOOK[hook]);
        return true;
    }
    for (int i = 0; i < g_registry.projectile_count; i++) {
        const bc_projectile_def_t *p = &g_registry.projectiles[i];
        try_kind(p->script, p->damage, &told);
        for (int s = 0; s < g_registry.ship_count; s++) {   /* a cannon's does less */
            const bc_ship_class_t *cls = &g_registry.ships[s];
            int k = 0;
            while (k < cls->subsystem_count && (strcmp(cls->subsystems[k].type, "pulse_weapon") ||
                                                strcmp(cls->subsystems[k].projectile, p->script))) k++;
            if (k == cls->subsystem_count) continue;
            try_kind(p->script, p->damage * BC_PULSE_DAMAGE, &told);
            break;
        }
    }
    if (g_run.never_said)
        LOG_WARN("init", "The ship data was made by an older tools/mod_data.py and does not say what species "
                 "a ship is, which weapons' scripts ask for: make it again");
    py_settle(g_run.vm);
    LOG_INFO("init", "Scripts: %d of %d projectiles do more than plain damage", told, g_registry.projectile_count);
    LOG_DEBUG("init", "Scripts: trying them out took %.1f million steps", (double)g_run.tried / 1e6);
    return true;
}

void bc_script_game_stop(void)
{
    py_free(g_run.vm);
    memset(&g_run, 0, sizeof(g_run));
    bc_script_later_forget();
}

static void tick_is_full(void)
{
    if (!g_run.tick_said) LOG_WARN("script", "The scripts have used up their time in this tick: the hits "
                                   "left in it are plain ones (said once)");
    g_run.tick_said = true;
}

static u32 steps_left(void)
{
    if (g_run.tick != g_game_time) {
        g_run.tick = g_game_time;
        g_run.tick_steps = 0;
    }
    return TICK_STEPS - g_run.tick_steps;
}
/* A call is over. False: our limits stopped it, and nothing of it is left. An error of its own
 * leaves what it did, as in the game. Our limits do not: half of what it was to do is nothing
 * the game ever does. */
static bool finish(bool ok, u32 left)
{
    const char *why = ok ? "" : why_not();
    const u32 took = py_steps(g_run.vm);
    const bool stopped = !strcmp(why, "steps") || !strcmp(why, "memory") || !strcmp(why, "depth");
    g_run.slot = g_run.ship = 0;
    g_run.later = false;
    g_run.tick_steps += took < left ? took : left;
    if (stopped) take_back();
    else announce();
    return !stopped;
}

static bool is_there(i32 ship) { return find_hit_ship(ship) > 0; }

/* What hits have put off, once its time has come: as the game sends the event of a timer. What
 * this tick has no time for waits for the next. */
void bc_scripts_tick(void)
{
    i32 ship;
    int type;
    if (!g_run.vm || !bc_script_later_any()) return;
    bc_script_later_tidy(is_there);
    while (steps_left() >= CALL_STEPS && bc_script_later_due(g_game_time, false, &ship, &type)) {
        waiting names;
        const int count = who_waits(ship, type, names);
        for (int i = 0; i < count; i++) {
            if (!still_waits(ship, type, names[i])) continue;
            const u32 left = steps_left();
            g_run.slot = find_hit_ship(ship);
            g_run.ship = ship;
            g_run.later = true;
            const bool ok = call_later(names[i], ship, left < CALL_STEPS ? left : CALL_STEPS);
            finish(ok, left);
            if (!ok && !g_run.later_said) LOG_WARN("script", "%s, put off by a hit, failed: %s (said once)", names[i],
                                                   py_error(g_run.vm));
            g_run.later_said |= !ok;
        }
    }
}

void bc_scripts_torpedo_hit(int slot, f32 damage, f32 radius, bool hull)
{
    if (!g_run.vm) return;
    special *k = NULL;
    for (int i = 0; i < g_run.kinds && !k; i++)
        if (g_run.kind[i].damage == damage && g_run.kind[i].hook == (hull ? HULL_HIT : SHIELD_HIT))
            k = &g_run.kind[i];
    if (!k || k->off) return;

    const u32 left = steps_left();
    if (left < k->dearest) {
        tick_is_full();
        return;
    }
    g_run.slot = slot;
    g_run.ship = g_peers.peers[slot].ship.object_id;
    g_run.damage = damage;
    g_run.radius = radius;
    const u64 began = bc_us_now();
    const bool ok = call(k->hook, k->ends ? k->ends : left < CALL_STEPS ? left : CALL_STEPS, k->ends != 0);
    const u32 took = py_steps(g_run.vm);
    const bool stopped = !finish(ok, left);
    if (took > k->dearest) k->dearest = took;
    if (ok) {
        LOG_DEBUG("script", "%s, damage %g, on slot %d: %u steps, %u us", HOOK[k->hook], (double)damage, slot,
                  (unsigned)took, (unsigned)(bc_us_now() - began));
        return;
    }
    if (left < CALL_STEPS && !strcmp(why_not(), "steps")) {   /* the tick's end, not its own */
        tick_is_full();
        return;
    }
    k->off = stopped;
    if (!k->said) LOG_WARN("script", "%s, damage %g, failed%s: %s", HOOK[k->hook], (double)damage,
                           k->off ? " and is not called again" : "; its hits stay plain ones",
                           py_error(g_run.vm));
    k->said = true;
}
