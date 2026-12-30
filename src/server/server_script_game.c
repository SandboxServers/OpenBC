/* What the scripts of a modded game see of it, and when they are called.
 *
 * So far that is one thing: a torpedo hits a ship, and Effects.TorpedoShieldHit or
 * TorpedoHullHit is called as the game calls them, after the plain damage is done. What can
 * change on the server is in the table SHIELDS below and nowhere else: the shields of the
 * ship that was hit. Everything for the eye and the ear is there to be asked for and does
 * nothing. Whatever else a script wants it does not get: the call ends there, and the hit
 * stays the plain one it was. */
#include "openbc/log.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_scripts.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "server_script_game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What one call may take, and all calls of one tick together: 200,000 steps are 1 to 9 ms of
 * a tick's 33 on a processor of 2012, whatever the script does. A mod's special torpedo
 * takes 1,500 to 2,700. */
#define CALL_STEPS  100000u
#define TICK_STEPS  200000u
#define START_STEPS 40000000u                   /* loading them, once */
#define MOST_KINDS  256

enum { SHIELD_HIT, HULL_HIT, HOOKS };
static const char *const HOOK[HOOKS] = { "TorpedoShieldHit", "TorpedoHullHit" };

/* A kind of hit whose script does more to the ship than a picture and a sound. The game's
 * scripts know a projectile by nothing but its damage. */
typedef struct { f32 damage; int hook; bool off, said; u32 dearest; } special;

static struct {
    py_vm *vm;
    special kind[MOST_KINDS];
    int kinds;
    /* the hit it is about */
    int slot;                                   /* of the ship, 0: there is none, the trial's */
    i32 ship;
    f32 damage, radius;
    bool asked;                                 /* it went for the ship itself */
    f32 trial[BC_MAX_SHIELD_FACINGS], trial_most, trial_radius;
    f32 tick;                                   /* game time of the last call */
    u32 tick_steps;
    bool tick_said;
    u32 dice;
    u32 dearest;                                /* steps of the trial's longest call */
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
    if (!g_run.slot || py_host_id(self) != g_run.ship || find_hit_ship(g_run.ship) != g_run.slot) {
        py_raise(vm, "RuntimeError", "that is not the ship that was hit");
        return false;
    }
    *ship = &g_peers.peers[g_run.slot].ship;
    *cls = bc_registry_get_ship(&g_registry, g_peers.peers[g_run.slot].class_index);
    return *cls != NULL;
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
    const f32 most = cls ? cls->shield_hp[i] : g_run.trial_most;
    const double want = py_number(arg[1], 0.0);
    const f32 now = !(want > 0.0) ? 0.0f : want > (double)most ? most : (f32)want;
    if (!ship) {
        g_run.trial[i] = now;
        return py_none();
    }
    if (now == ship->shield_hp[i]) return py_none();
    TEL("script.shield", g_run.slot, TEL_N("facing", i), TEL_N("before", ship->shield_hp[i]),
        TEL_N("after", now));
    ship->shield_drained[i] += ship->shield_hp[i] - now;
    ship->shield_hp[i] = now;
    return py_none();
}

typedef struct { const char *name; py_fn fn; } entry;

/* The one thing of the server's that a script can change. */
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
    static const entry SHIP[] = { { "GetShields", get_shields }, { "GetRadius", get_radius } };
    py_val v = FIND(LOOKS, name, self);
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
    static const entry SYSTEM[] = { { "GetRandomNumber", get_random_number } };
    return FIND(SYSTEM, name, self);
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
    return FIND(APP, name, self);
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

/* Calls it for the hit that is set in g_run. */
static bool call(int hook, u32 steps)
{
    py_vm *vm = g_run.vm;
    py_val effects, fn, result;
    py_budget(vm, steps);
    if (!py_import(vm, "Effects", &effects)) return false;      /* it is loaded already */
    const py_val arg[2] = { py_host_obj(vm, &SHIP_TYPE, g_run.ship, 0), py_host_obj(vm, &EVENT_TYPE, 0, 0) };
    py_keep(vm, "ship", arg[0]);
    py_keep(vm, "event", arg[1]);
    const u64 began = bc_us_now();
    const bool ok = py_get(vm, effects, HOOK[hook], &fn) && py_call(vm, fn, arg, 2, &result);
    TEL("script.call", g_run.slot ? g_run.slot : -1, TEL_S("hook", HOOK[hook]),
        TEL_N("us", bc_us_now() - began), TEL_N("steps", py_steps(vm)), TEL_N("memory", py_memory(vm)),
        TEL_N("ok", ok), TEL_N("trial", !g_run.slot), TEL_S("why", ok ? "" : why_not()));
    return ok;
}

/* One kind of hit on ships that are not there: with shields from none to more than any ship
 * has, small and large, with a small and a large blast, and with the lowest, the highest and
 * other dice. All of them each time: a script that did nothing to the first ship may be one
 * that waits for another. True: the script never failed.
 * asked: it wanted to know or change something of the ship, on any of them. */
static bool try_hit(int hook, f32 damage, bool *asked)
{
    static const f32 MOST[] = { 1.0f, 100.0f, 500.0f, 1000.0f, 3000.0f, 10000.0f, 200000.0f };
    static const f32 FULL[] = { 1.0f, 0.5f, 0.05f, 0.0f };
    bool good = true;
    *asked = false;
    g_run.dearest = 0;
    for (int m = 0; m < 7 && good; m++)
        for (int part = 0; part < 4 && good; part++) {
            g_run.trial_most = MOST[m];
            g_run.trial_radius = m % 2 ? 0.2f : 20.0f;
            for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) g_run.trial[i] = MOST[m] * FULL[part];
            g_run.slot = g_run.ship = 0;
            g_run.damage = damage;
            g_run.radius = part % 2 ? 0.01f : 5.0f;
            g_run.loaded = (m + part) % 4;
            if (g_run.loaded == 3) g_run.loaded = 0;
            g_run.asked = false;
            good = call(hook, CALL_STEPS);
            *asked |= g_run.asked;
            if (py_steps(g_run.vm) > g_run.dearest) g_run.dearest = py_steps(g_run.vm);
        }
    g_run.loaded = 0;
    return good;
}

/* Which kinds of hit are to call a script at all is found out before anybody plays, on the
 * shields and on the hull. One that fails in play after all is named then. */
static void try_kind(const char *name, f32 damage, int *told)
{
    for (int i = 0; i < g_run.kinds; i++) if (g_run.kind[i].damage == damage) return;
    bool special_one = false, lacking = false;
    for (int hook = 0; hook < HOOKS; hook++) {
        bool asked;
        const bool ok = try_hit(hook, damage, &asked);
        if (ok && !asked) continue;
        if (!ok) {
            LOG_DEBUG("init", "%s for %s: %s", HOOK[hook], name, py_error(g_run.vm));
            lacking = true;
            continue;
        }
        if (g_run.kinds == MOST_KINDS) return;
        g_run.kind[g_run.kinds++] = (special){ .damage = damage, .hook = hook, .dearest = g_run.dearest };
        special_one = true;
    }
    if (lacking) LOG_WARN("init", "  %s (damage %g): not all its script does to a ship is possible here yet, "
                          "so its hits %s", name, (double)damage, special_one ?
                          "on the shields or on the hull do plain damage only" : "do plain damage only");
    if (!special_one) return;
    LOG_INFO("init", "  %s (damage %g): its script changes the ship that is hit", name, (double)damage);
    (*told)++;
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
    py_settle(g_run.vm);
    LOG_INFO("init", "Scripts: %d of %d projectiles do more than plain damage", told, g_registry.projectile_count);
    return true;
}

void bc_script_game_stop(void)
{
    py_free(g_run.vm);
    memset(&g_run, 0, sizeof(g_run));
}

static void tick_is_full(void)
{
    if (!g_run.tick_said) LOG_WARN("script", "The scripts have used up their time in this tick: the hits "
                                   "left in it are plain ones (said once)");
    g_run.tick_said = true;
}

void bc_scripts_torpedo_hit(int slot, f32 damage, f32 radius, bool hull)
{
    if (!g_run.vm) return;
    special *k = NULL;
    for (int i = 0; i < g_run.kinds && !k; i++)
        if (g_run.kind[i].damage == damage && g_run.kind[i].hook == (hull ? HULL_HIT : SHIELD_HIT))
            k = &g_run.kind[i];
    if (!k || k->off) return;

    if (g_run.tick != g_game_time) {
        g_run.tick = g_game_time;
        g_run.tick_steps = 0;
    }
    const u32 left = TICK_STEPS - g_run.tick_steps;
    if (left < k->dearest) {
        tick_is_full();
        return;
    }
    g_run.slot = slot;
    g_run.ship = g_peers.peers[slot].ship.object_id;
    g_run.damage = damage;
    g_run.radius = radius;
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    f32 had[BC_MAX_SHIELD_FACINGS], drained[BC_MAX_SHIELD_FACINGS];
    memcpy(had, ship->shield_hp, sizeof(had));
    memcpy(drained, ship->shield_drained, sizeof(drained));
    const u64 began = bc_us_now();
    const bool ok = call(k->hook, left < CALL_STEPS ? left : CALL_STEPS);
    const u32 took = py_steps(g_run.vm);
    g_run.slot = g_run.ship = 0;
    g_run.tick_steps += took < left ? took : left;
    if (took > k->dearest) k->dearest = took;
    if (ok) {
        LOG_DEBUG("script", "%s, damage %g, on slot %d: %u steps, %u us", HOOK[k->hook], (double)damage, slot,
                  (unsigned)took, (unsigned)(bc_us_now() - began));
        return;
    }
    /* An error of its own leaves what it did, as in the game. Our limits do not: half of
     * what it was to do is nothing the game ever does, so the hit is a plain one. */
    const char *why = why_not();
    const bool stopped = !strcmp(why, "steps") || !strcmp(why, "memory") || !strcmp(why, "depth");
    if (stopped) {
        memcpy(ship->shield_hp, had, sizeof(had));
        memcpy(ship->shield_drained, drained, sizeof(drained));
    }
    if (left < CALL_STEPS && !strcmp(why, "steps")) {   /* the tick's end, not its own */
        tick_is_full();
        return;
    }
    k->off = stopped;
    if (!k->said) LOG_WARN("script", "%s, damage %g, failed%s: %s", HOOK[k->hook], (double)damage,
                           k->off ? " and is not called again" : "; its hits stay plain ones",
                           py_error(g_run.vm));
    k->said = true;
}
