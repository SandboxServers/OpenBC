/* A ship's systems as a mission's scripts see them: which it has, what state they are in, and
 * where its weapons bear. A system is known by its ship and its place among the figures of
 * health; what is asked of one is looked up then, so nothing here can be out of date. */
#include <stdlib.h>
#include "server_script_inside.h"

#include "openbc/combat.h"
#include "openbc/hull.h"
#include "openbc/movement.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"

#define PARTS BC_MAX_SUBSYSTEMS

/* What App.CT_... of a system's stands for: a kind of the data's, and whether it is the whole
 * system, one of the weapons in it, or either. */
typedef enum { WHOLE, ONE_OF_IT, EITHER } level_t;
typedef struct { const char *name, *cast, *type; i32 number; level_t level; } class_t;
static const class_t CLASSES[] = {
    { "CT_SHIP_SUBSYSTEM", "ShipSubsystem_Cast", "", 101, EITHER },
    { "CT_POWERED_SUBSYSTEM", "PoweredSubsystem_Cast", "", 102, WHOLE },
    { "CT_WEAPON_SYSTEM", "WeaponSystem_Cast", "", 103, WHOLE },
    { "CT_WEAPON", "Weapon_Cast", "", 104, ONE_OF_IT },
    { "CT_PHASER_SYSTEM", "PhaserSystem_Cast", "phaser", 105, WHOLE },
    { "CT_PULSE_WEAPON_SYSTEM", "PulseWeaponSystem_Cast", "pulse_weapon", 106, WHOLE },
    { "CT_TORPEDO_SYSTEM", "TorpedoSystem_Cast", "torpedo_tube", 107, WHOLE },
    { "CT_TRACTOR_BEAM_SYSTEM", "TractorBeamSystem_Cast", "tractor_beam", 108, WHOLE },
    { "CT_PHASER_BANK", "PhaserBank_Cast", "phaser", 109, ONE_OF_IT },
    { "CT_PULSE_WEAPON", "PulseWeapon_Cast", "pulse_weapon", 110, ONE_OF_IT },
    { "CT_TORPEDO_TUBE", "TorpedoTube_Cast", "torpedo_tube", 111, ONE_OF_IT },
    { "CT_TRACTOR_BEAM", "TractorBeamProjector_Cast", "tractor_beam", 112, ONE_OF_IT },
    { "CT_SENSOR_SUBSYSTEM", "SensorSubsystem_Cast", "sensor", 113, WHOLE },
    { "CT_IMPULSE_ENGINE_SUBSYSTEM", "ImpulseEngineSubsystem_Cast", "impulse_engine", 114, WHOLE },
    { "CT_WARP_ENGINE_SUBSYSTEM", "WarpEngineSubsystem_Cast", "warp_engine", 115, WHOLE },
    { "CT_CLOAKING_SUBSYSTEM", "CloakingSubsystem_Cast", "cloak", 116, WHOLE },
    { "CT_SHIELD_SUBSYSTEM", "ShieldClass_Cast", "shield", 117, WHOLE },
    { "CT_POWER_SUBSYSTEM", "PowerSubsystem_Cast", "power", 118, WHOLE },
    { "CT_REPAIR_SUBSYSTEM", "RepairSubsystem_Cast", "repair", 119, WHOLE },
    { "CT_HULL_SUBSYSTEM", "HullClass_Cast", "hull", 120, WHOLE },
};
#define FACES BC_MAX_SHIELD_FACINGS

static const py_type PART, PROPERTY, AMMO, MATCH;

typedef struct {
    const bc_script_ship_t *ship;
    bc_ship_state_t *state;
    const bc_ship_class_t *cls;
    int hp;
    const bc_ss_entry_t *whole;                     /* NULL: it is one of the parts of a system */
    int entry;                                      /* of that system, or of the one it is in */
    const bc_subsystem_def_t *def;                  /* for a group its first weapon's */
    const char *type;
} part_t;

/* A ship that is only tried, or whose wreck has made room already: whole, or lost. */
static struct { i32 id; bc_ship_state_t state; } g_apart;

bc_ship_state_t *bc_script_ship_state(const bc_script_ship_t *s, const bc_ship_class_t **cls)
{
    bc_peer_t *p = &g_peers.peers[s->slot];
    if (bc_script_ships_in_play() && p->ship.object_id == s->id) {
        *cls = bc_registry_get_ship(&g_registry, p->ship.class_index);
        return *cls ? &p->ship : NULL;
    }
    const int at = bc_registry_find_ship_index(&g_registry, (u16)s->species);
    *cls = at < 0 ? NULL : bc_registry_get_ship(&g_registry, at);
    if (!*cls) return NULL;
    if (g_apart.id != s->id || g_apart.state.class_index != at) {
        bc_ship_init(&g_apart.state, *cls, at, s->id, 0, 0);
        bc_ship_assign_subsystem_ids(&g_apart.state, *cls);
        g_apart.id = s->id;
    }
    if (bc_script_ships_in_play()) {
        g_apart.state.alive = false;
        memset(g_apart.state.subsystem_hp, 0, sizeof(g_apart.state.subsystem_hp));
    }
    return &g_apart.state;
}

static bool part_at(const bc_script_ship_t *s, int hp, part_t *p)
{
    memset(p, 0, sizeof(*p));
    p->ship = s;
    p->hp = hp;
    p->entry = -1;
    p->state = s && hp >= 0 && hp < PARTS ? bc_script_ship_state(s, &p->cls) : NULL;
    if (!p->state) return false;
    const bc_ss_list_t *list = &p->cls->ser_list;
    for (int i = 0; i < list->count && p->entry < 0; i++) {
        const bc_ss_entry_t *e = &list->entries[i];
        if (e->hp_index == hp) { p->whole = e; p->entry = i; }
        for (int c = 0; c < e->child_count && p->entry < 0; c++) if (e->child_hp_index[c] == hp) p->entry = i;
    }
    f32 most;
    p->def = bc_ship_part(p->cls, hp, &most);
    p->type = p->def ? p->def->type : p->whole ? p->whole->weapons : "";
    return p->entry >= 0;
}
static bool part_of(py_vm *vm, py_val self, part_t *p)
{
    if (part_at(bc_script_ship_by_id(py_host_id(self)), py_host_more(self), p)) return true;
    py_raise(vm, "RuntimeError", "that ship is gone");
    return false;
}
static py_val a_part(py_vm *vm, const bc_script_ship_t *s, int hp) { return py_host_obj(vm, &PART, s->id, hp); }

static bool is_weapon(const char *type)
{
    return !strcmp(type, "phaser") || !strcmp(type, "pulse_weapon") || !strcmp(type, "torpedo_tube") ||
           !strcmp(type, "tractor_beam");
}
static bool part_is(const part_t *p, i32 number)
{
    for (size_t i = 0; i < COUNT(CLASSES); i++) {
        const class_t *c = &CLASSES[i];
        if (c->number != number) continue;
        if (c->level != EITHER && (c->level == WHOLE) != (p->whole != NULL)) return false;
        if (c->type[0]) return !strcmp(c->type, p->type);
        if (!strcmp(c->name, "CT_POWERED_SUBSYSTEM"))
            return p->whole->format == BC_SS_FORMAT_POWERED || !strcmp(p->type, "shield");
        return c->level == EITHER || is_weapon(p->type);
    }
    return false;
}
/* The ship's system of this kind; -1: it has none. */
static int system_of(const bc_script_ship_t *s, i32 number)
{
    part_t p;
    const bc_ship_class_t *cls;
    if (!bc_script_ship_state(s, &cls)) return -1;
    for (int i = 0; i < cls->ser_list.count; i++)
        if (part_at(s, cls->ser_list.entries[i].hp_index, &p) && part_is(&p, number)) return p.hp;
    return -1;
}

/* --- figures: shares of what there is at most --- */

int bc_script_figure_number(bc_script_figure_t f) { return f.what * 1024 + f.part; }
bc_script_figure_t bc_script_figure(int number)
{
    return (bc_script_figure_t){ (u8)(number / 1024), (u16)(number % 1024) };
}
/* Which phaser or cannon, or which tube, the one at this place is; -1: none. */
static int count_to(const bc_ship_class_t *cls, int hp, bool tubes)
{
    int count = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const char *type = cls->subsystems[i].type;
        if (tubes ? strcmp(type, "torpedo_tube") != 0 : strcmp(type, "phaser") && strcmp(type, "pulse_weapon")) continue;
        if (i == hp) return count < (tubes ? BC_MAX_TORPEDO_TUBES : BC_MAX_PHASER_BANKS) ? count : -1;
        count++;
    }
    return -1;
}
static f32 share(f32 now, f32 most) { return most > 0.0f ? now / most : 0.0f; }

f32 bc_script_figure_now(const bc_script_ship_t *s, bc_script_figure_t f)
{
    const bc_ship_class_t *cls;
    const bc_ship_state_t *state = bc_script_ship_state(s, &cls);
    f32 most = 0.0f, now = 0.0f;
    if (!state) return 0.0f;
    switch (f.what) {
    case BC_FIGURE_CONDITION:
        return bc_ship_part(cls, f.part, &most) ? share(state->subsystem_hp[f.part], most) : 0.0f;
    case BC_FIGURE_SHIELD:
        /* All of them are as good as the weakest. Switched off they count for nothing. */
        if (!bc_shields_switched_on(state, cls)) return 0.0f;
        if (f.part < FACES) return share(state->shield_hp[f.part], cls->shield_hp[f.part]);
        now = 1.0f;
        for (int i = 0; i < FACES; i++) now = fminf(now, share(state->shield_hp[i], cls->shield_hp[i]));
        return now;
    case BC_FIGURE_BATTERY: return share(state->main_battery, cls->main_battery_limit);
    case BC_FIGURE_RESERVE: return share(state->backup_battery, cls->backup_battery_limit);
    case BC_FIGURE_CHARGE: {
        const int bank = count_to(cls, f.part, false);
        return bank < 0 ? 0.0f : share(state->phaser_charge[bank], cls->subsystems[f.part].max_charge);
    }
    default: return 0.0f;
    }
}

/* Of a system with parts the mean of those, as nobody can aim at the whole. */
static f32 combined(const bc_script_ship_t *s, const part_t *p)
{
    f32 sum = 0.0f;
    if (!p->whole || !p->whole->child_count)
        return bc_script_figure_now(s, (bc_script_figure_t){ BC_FIGURE_CONDITION, (u16)p->hp });
    for (int i = 0; i < p->whole->child_count; i++)
        sum += bc_script_figure_now(s, (bc_script_figure_t){ BC_FIGURE_CONDITION, (u16)p->whole->child_hp_index[i] });
    return sum / (f32)p->whole->child_count;
}
f32 bc_script_weapons_share(const bc_script_ship_t *s)
{
    const bc_ship_class_t *cls;
    part_t p;
    f32 sum = 0.0f;
    int count = 0;
    if (!bc_script_ship_state(s, &cls)) return 0.0f;
    for (int i = 0; i < cls->ser_list.count; i++) {
        if (!part_at(s, cls->ser_list.entries[i].hp_index, &p) || !part_is(&p, 103)) continue;
        sum += combined(s, &p);
        count++;
    }
    return count ? sum / (f32)count : 0.0f;
}
f32 bc_script_hull_share(const bc_script_ship_t *s)
{
    part_t p;
    return part_at(s, system_of(s, 120), &p) ? combined(s, &p) : 0.0f;
}
static bool is_ours(const part_t *p) { return bc_script_ships_in_play() && p->ship->slot >= BC_BASE_SLOT; }
bool bc_script_engines_work(const bc_script_ship_t *s)
{
    part_t p;
    return part_at(s, system_of(s, 114), &p) && !bc_ship_part_disabled(p.state, p.cls, p.hp);
}
f32 bc_script_engine_power(const bc_script_ship_t *s, f32 want)
{
    part_t p;
    if (!part_at(s, system_of(s, 114), &p)) return 0.0f;
    const f32 was = p.state->power_pct[p.entry] / 100.0f;
    if (is_ours(&p)) bc_ship_set_power(p.state, p.cls, p.entry, (u8)(want * 100.0f + 0.5f));
    return was;
}
/* On a green alert the shields and weapons are off, on a yellow one the weapons. */
void bc_script_parts_alert(const bc_script_ship_t *s, int level)
{
    static const struct { i32 number; int from; } LIST[] = {
        { 117, 1 }, { 105, 2 }, { 107, 2 }, { 106, 2 }, { 108, 0 }, { 114, 0 }, { 115, 0 }, { 113, 0 },
    };
    part_t p;
    for (size_t i = 0; i < COUNT(LIST); i++) {
        const bool on = level >= LIST[i].from;
        if (!part_at(s, system_of(s, LIST[i].number), &p) || !is_ours(&p) || p.state->subsys_enabled[p.entry] == on) continue;
        bc_ship_switch_system(p.state, p.cls, p.state->subsys_obj_id[p.hp], on);
        if (on) bc_ship_set_power(p.state, p.cls, p.entry, 100);
    }
}

/* --- a system, or a part of one --- */

#define WITH_PART part_t p; IDLE; if (!part_of(vm, self, &p)) return nothing()

FN(part_id) { WITH_PART; return py_int(p.state->subsys_obj_id[p.hp]); }
FN(part_name) { WITH_PART; return py_str(vm, p.def && !(p.whole && p.whole->child_count) ? p.def->name : p.type); }
FN(part_ship) { WITH_PART; return bc_script_a_ship(vm, p.ship); }
/* The narrowest kind it is of: the last of the list that fits. */
FN(part_kind)
{
    WITH_PART;
    i32 kind = CLASSES[0].number;
    for (size_t i = 0; i < COUNT(CLASSES); i++) if (part_is(&p, CLASSES[i].number)) kind = CLASSES[i].number;
    return py_int(kind);
}
FN(part_is_a) { WITH_PART; return py_int(part_is(&p, whole(arg, n, 0))); }
FN(part_down) { WITH_PART; return py_int(bc_ship_part_disabled(p.state, p.cls, p.hp)); }
FN(part_critical) { WITH_PART; return py_int(p.def && !(p.whole && p.whole->child_count) && p.def->is_critical); }
FN(part_condition) { WITH_PART; return py_float(p.state->subsystem_hp[p.hp]); }
/* What a script does to a ship the server flies. It can ask at once what is left; that the ship is
 * lost by it, and that the players hear of it, waits until the call is over. */
enum { MANY_CHANGES = 32 };
static struct { i32 ship; int hp; f32 was; } g_changed[MANY_CHANGES];
static int g_changed_count;
static void change(const part_t *p, f32 to)
{
    f32 most = 0.0f;
    int i = 0;
    if (!is_ours(p) || p->ship->player > 0 || !p->state->alive || !bc_ship_part(p->cls, p->hp, &most)) return;
    while (i < g_changed_count && (g_changed[i].ship != p->ship->id || g_changed[i].hp != p->hp)) i++;
    if (i == MANY_CHANGES) return;
    if (i == g_changed_count) {                     /* changed twice is one change */
        g_changed[i].ship = p->ship->id;
        g_changed[i].hp = p->hp;
        g_changed[g_changed_count++].was = p->state->subsystem_hp[p->hp];
    }
    to = fminf(fmaxf(to, 0.0f), most);
    if (p->hp == bc_ship_hull_index(p->cls)) bc_ship_set_hull_hp(p->state, p->cls, to);
    else p->state->subsystem_hp[p->hp] = to;
}
void bc_script_parts_settle(void)
{
    while (g_changed_count > 0) {
        const int hp = g_changed[--g_changed_count].hp;
        const f32 was = g_changed[g_changed_count].was;
        part_t p;
        if (!part_at(bc_script_ship_by_id(g_changed[g_changed_count].ship), hp, &p) || !p.state->alive) continue;
        const f32 now = p.state->subsystem_hp[hp];
        if (hp == bc_ship_hull_index(p.cls)) bc_ship_set_hull_hp(p.state, p.cls, was);
        else p.state->subsystem_hp[hp] = was;
        bc_set_condition(p.ship->slot, hp, now, "script");
    }
}
FN(part_set_condition) { WITH_PART; change(&p, real(arg, n, 0)); return py_none(); }
FN(part_share)
{
    WITH_PART;
    return py_float(bc_script_figure_now(p.ship, (bc_script_figure_t){ BC_FIGURE_CONDITION, (u16)p.hp }));
}
FN(part_combined) { WITH_PART; return py_float(combined(p.ship, &p)); }
FN(part_most) { WITH_PART; f32 most = 0.0f; bc_ship_part(p.cls, p.hp, &most); return py_float(most); }
FN(part_threshold) { WITH_PART; return py_float(p.def ? p.def->disabled_pct : 0.0f); }
FN(part_watcher) { WITH_PART; return bc_script_watcher(vm, p.ship->id, (bc_script_figure_t){ BC_FIGURE_CONDITION, (u16)p.hp }); }
FN(part_property) { WITH_PART; return py_host_obj(vm, &PROPERTY, p.ship->id, p.hp); }
FN(part_count) { WITH_PART; return py_int(p.whole ? p.whole->child_count : 0); }
FN(part_child)
{
    WITH_PART;
    const int i = whole(arg, n, 0);
    return p.whole && i >= 0 && i < p.whole->child_count ? a_part(vm, p.ship, p.whole->child_hp_index[i]) : py_none();
}
FN(part_parent)
{
    WITH_PART;
    return p.whole ? py_none() : a_part(vm, p.ship, p.cls->ser_list.entries[p.entry].hp_index);
}
/* Where it is, in the world */
FN(part_place)
{
    WITH_PART;
    return bc_script_point(vm, p.def ? bc_combat_ship_to_world(p.state, p.def->position) : p.state->pos);
}

/* Power. What a host sets for a ship of its own its state tells everybody. */
FN(part_on) { WITH_PART; return py_int(p.state->subsys_enabled[p.entry]); }
static py_val switched(py_vm *vm, py_val self, bool on)
{
    part_t p;
    if (!part_of(vm, self, &p)) return nothing();
    if (p.whole && p.ship->slot >= BC_BASE_SLOT)
        bc_ship_switch_system(p.state, p.cls, p.state->subsys_obj_id[p.hp], on);
    return py_none();
}
FN(part_turn_on) { IDLE; return switched(vm, self, true); }
FN(part_turn_off) { IDLE; return switched(vm, self, false); }
FN(part_power) { WITH_PART; return py_float(p.state->power_pct[p.entry] / 100.0f); }
FN(part_set_power)
{
    WITH_PART;
    const f32 want = real(arg, n, 0);
    if (p.whole && p.ship->slot >= BC_BASE_SLOT)
        bc_ship_set_power(p.state, p.cls, p.entry, (u8)(want < 0.0f ? 0.0f : want > 1.25f ? 125.0f : want * 100.0f + 0.5f));
    return py_none();
}

/* The impulse engines' */
static bc_helm_limits_t limits_of(const part_t *p)
{
    return bc_helm_limits(p->cls, p->state->subsys_enabled[p->entry] ? bc_ship_engine_power(p->state, p->cls) : 0.0f);
}
FN(engine_speed) { WITH_PART; return py_float(limits_of(&p).speed); }
FN(engine_accel) { WITH_PART; return py_float(limits_of(&p).accel); }
FN(engine_spin) { WITH_PART; return py_float(limits_of(&p).spin); }
FN(engine_spin_accel) { WITH_PART; return py_float(limits_of(&p).spin_accel); }

/* The shields' */
FN(shield_now) { WITH_PART; const int i = whole(arg, n, 0); return py_float(i >= 0 && i < FACES ? p.state->shield_hp[i] : 0.0f); }
FN(shield_most) { WITH_PART; const int i = whole(arg, n, 0); return py_float(i >= 0 && i < FACES ? p.cls->shield_hp[i] : 0.0f); }
static py_val shield_share(const part_t *p, int face)
{
    return py_float(face < 0 || face > FACES ? 0.0f
        : bc_script_figure_now(p->ship, (bc_script_figure_t){ BC_FIGURE_SHIELD, (u16)face }));
}
FN(shield_one) { WITH_PART; return shield_share(&p, whole(arg, n, 0)); }
FN(shield_all) { WITH_PART; return shield_share(&p, FACES); }
FN(shield_watcher)
{
    WITH_PART;
    const int i = whole(arg, n, 0);
    if (i < 0 || i > FACES) return py_raise(vm, "ValueError", "a ship has six shields");
    return bc_script_watcher(vm, p.ship->id, (bc_script_figure_t){ BC_FIGURE_SHIELD, (u16)i });
}

/* The reactor's */
FN(battery_now) { WITH_PART; return py_float(p.state->main_battery); }
FN(battery_most) { WITH_PART; return py_float(p.cls->main_battery_limit); }
FN(reserve_now) { WITH_PART; return py_float(p.state->backup_battery); }
FN(reserve_most) { WITH_PART; return py_float(p.cls->backup_battery_limit); }
FN(battery_watcher) { WITH_PART; return bc_script_watcher(vm, p.ship->id, (bc_script_figure_t){ BC_FIGURE_BATTERY, 0 }); }
FN(reserve_watcher) { WITH_PART; return bc_script_watcher(vm, p.ship->id, (bc_script_figure_t){ BC_FIGURE_RESERVE, 0 }); }

/* The cloak's. A ship of the server's only: a player's is the player's to hide. */
FN(cloak_is) { WITH_PART; return py_int(p.state->cloak_state == BC_CLOAK_CLOAKED); }
FN(cloak_starts) { WITH_PART; return py_int(p.state->cloak_state == BC_CLOAK_CLOAKING); }
FN(cloak_ends) { WITH_PART; return py_int(p.state->cloak_state == BC_CLOAK_DECLOAKING); }
FN(cloak_wanted) { WITH_PART; return py_int(p.state->cloak_requested || p.state->cloak_pending); }
/* The device goes on, which the ship's state tells everybody, and cloaks as soon as it can:
 * a disabled one once it is repaired. */
FN(cloak_start)
{
    WITH_PART;
    if (p.ship->slot < BC_BASE_SLOT) return py_none();
    p.state->cloak_requested = true;
    if (!bc_cloak_ask(p.state, p.cls) && bc_cloak_disabled(p.state, p.cls)) p.state->cloak_waiting = true;
    return py_none();
}
FN(cloak_stop)
{
    WITH_PART;
    if (p.ship->slot < BC_BASE_SLOT) return py_none();
    bc_cloak_cancel(p.state);
    p.state->cloak_requested = false;
    return py_none();
}

/* Nothing warps in a game of ours: the engines stand. */
FN(warp_state) { IDLE; return py_int(0); }
FN(none) { IDLE; return py_none(); }
FN(not_so) { IDLE; return py_int(0); }

/* A weapon's */
static f32 charge_of(const part_t *p)
{
    const int bank = p->whole ? -1 : count_to(p->cls, p->hp, false);
    return bank < 0 ? 0.0f : p->state->phaser_charge[bank];
}
static int ready_in(const part_t *p)
{
    const int tube = p->whole ? -1 : count_to(p->cls, p->hp, true);
    const int loaded = bc_script_guns_ready(p->ship, tube);
    if (loaded >= 0) return loaded;
    if (tube < 0 || p->state->torpedo_cooldown[tube] > 0.0f) return 0;
    return p->def->max_ready > 1 ? p->def->max_ready : 1;
}
static bool may_fire(const part_t *p)
{
    if (p->whole || !p->def || !p->state->alive || !bc_cloak_can_fire(p->state)) return false;
    if (!strcmp(p->type, "torpedo_tube"))
        return ready_in(p) > 0 && !p->state->torpedo_switching && !bc_combat_weapon_disabled(p->state, p->cls, p->hp);
    const int bank = count_to(p->cls, p->hp, false);
    if (bank < 0 || bc_combat_weapon_disabled(p->state, p->cls, p->hp)) return false;
    return p->state->phaser_firing[bank] ? p->state->phaser_charge[bank] > 0.0f
                                         : p->state->phaser_charge[bank] >= p->def->min_firing_charge;
}
static bc_vec3_t in_world(const bc_ship_state_t *s, bc_vec3_t v)
{
    const bc_vec3_t right = bc_vec3_cross(s->fwd, s->up);
    return bc_vec3_add(bc_vec3_add(bc_vec3_scale(right, v.x), bc_vec3_scale(s->fwd, v.y)), bc_vec3_scale(s->up, v.z));
}
FN(weapon_charge) { WITH_PART; return py_float(charge_of(&p)); }
FN(weapon_charge_most) { WITH_PART; return py_float(p.def ? p.def->max_charge : 0.0f); }
FN(weapon_charge_least) { WITH_PART; return py_float(p.def ? p.def->min_firing_charge : 0.0f); }
FN(weapon_charge_watcher) { WITH_PART; return bc_script_watcher(vm, p.ship->id, (bc_script_figure_t){ BC_FIGURE_CHARGE, (u16)p.hp }); }
FN(weapon_may) { WITH_PART; return py_int(may_fire(&p)); }
FN(weapon_ready) { WITH_PART; return py_int(ready_in(&p)); }
FN(weapon_appeal)
{
    WITH_PART;
    if (!may_fire(&p)) return py_float(0.0);
    return py_float(!strcmp(p.type, "phaser") ? share(charge_of(&p), p.def->max_charge) : 1.0f);
}
FN(weapon_bears)
{
    WITH_PART;
    const bc_vec3_t *at = n ? bc_script_point_of(arg[0]) : NULL;
    if (!at) return py_raise(vm, "TypeError", "not a point");
    return py_int(!p.whole && p.def && bc_combat_weapon_bears(p.state, p.cls, p.hp, *at));
}
FN(tube_direction) { WITH_PART; return bc_script_point(vm, p.def ? p.def->direction : (bc_vec3_t){ 0.0f, 1.0f, 0.0f }); }
/* The middle of its arc. The original adds a cannon's angles up another way. */
FN(weapon_direction)
{
    WITH_PART;
    if (p.whole || !p.def) return bc_script_point(vm, p.state->fwd);
    if (!strcmp(p.type, "torpedo_tube")) return bc_script_point(vm, in_world(p.state, p.def->direction));
    const f32 *w = p.def->arc_width, *h = p.def->arc_height, first = !strcmp(p.type, "pulse_weapon") ? 1.0f : 0.5f;
    const f32 width = w[0] * first + w[1] * 0.5f, height = h[0] * first + h[1] * 0.5f;
    const bc_vec3_t right = bc_vec3_cross(p.def->forward, p.def->up);
    bc_vec3_t v = bc_vec3_add(bc_vec3_scale(p.def->forward, cosf(width)), bc_vec3_scale(right, sinf(width)));
    v = bc_vec3_add(bc_vec3_scale(bc_vec3_normalize(v), cosf(height)), bc_vec3_scale(p.def->up, sinf(height)));
    return bc_script_point(vm, in_world(p.state, bc_vec3_normalize(v)));
}

FN(tube_fires_dumb) { WITH_PART; if (!p.whole) bc_script_guns_fire_ahead(p.ship, p.hp); return py_none(); }

/* Of a weapon system. Another player's fires as its player says. */
static int guns_of(const part_t *p)
{
    return !p->whole ? -1 : !strcmp(p->type, "phaser") ? BC_GUNS_PHASERS : !strcmp(p->type, "torpedo_tube") ? BC_GUNS_TUBES
         : !strcmp(p->type, "pulse_weapon") ? BC_GUNS_CANNONS : -1;
}
int bc_script_weapons_of(py_val v, const bc_script_ship_t *s)
{
    part_t p;
    return py_host_type(v) == &PART && py_host_id(v) == s->id && part_at(s, py_host_more(v), &p) ? guns_of(&p) : -1;
}
FN(system_ammo) { WITH_PART; return py_host_obj(vm, &AMMO, p.ship->id, p.state->torpedo_type); }
FN(system_ammo_of) { WITH_PART; return py_host_obj(vm, &AMMO, p.ship->id, whole(arg, n, 0)); }
FN(system_ammo_number) { WITH_PART; return py_int(p.state->torpedo_type); }
FN(system_load) { WITH_PART; bc_script_guns_load(p.ship, whole(arg, n, 0), n > 1 && !whole(arg, n, 1)); return py_none(); }
FN(system_left) { WITH_PART; return py_int(bc_script_guns_left(p.ship, whole(arg, n, 0))); }
FN(system_kinds)
{
    WITH_PART;
    const bc_ship_class_t *cls;
    int count = 0;
    for (int i = 0; bc_script_ship_state(p.ship, &cls) && i < BC_MAX_AMMO_TYPES; i++) if (cls->torpedo_types[i]) count = i + 1;
    return py_int(count);
}
FN(system_refill) { WITH_PART; bc_script_guns_refill(p.ship, whole(arg, n, -1)); return py_none(); }
FN(system_ready)
{
    WITH_PART;
    int sum = 0;
    part_t tube;
    for (int i = 0; p.whole && i < p.whole->child_count; i++)
        if (part_at(p.ship, p.whole->child_hp_index[i], &tube)) sum += ready_in(&tube);
    return py_int(sum);
}
FN(system_fires_at)
{
    WITH_PART;
    const i32 id = n ? py_host_id(arg[0]) : 0;
    const int guns = guns_of(&p);
    return py_int(id && ((guns >= 0 && bc_script_guns_aims_at(p.ship, (bc_guns_t)guns, id)) ||
                         (p.state->phaser_target_id == id && guns == BC_GUNS_PHASERS)));
}
FN(system_tries) { WITH_PART; const int guns = guns_of(&p); return py_int(guns >= 0 && bc_script_guns_aims_at(p.ship, (bc_guns_t)guns, 0)); }
FN(system_start)                                    /* (target, point in the target's own frame) */
{
    WITH_PART;
    const int guns = guns_of(&p);
    const bc_vec3_t *at = n > 1 ? bc_script_point_of(arg[1]) : NULL;
    const bc_script_ship_t *t = n ? bc_script_ship_by_id(py_host_id(arg[0])) : NULL;
    if (guns >= 0 && t) bc_script_guns_fire_at(p.ship, (bc_guns_t)guns, t->id, at ? *at : (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
    return py_none();
}
FN(system_stop) { WITH_PART; const int guns = guns_of(&p); if (guns >= 0) bc_script_guns_cease(p.ship, (bc_guns_t)guns, 0); return py_none(); }
FN(system_stop_at)
{
    WITH_PART;
    const int guns = guns_of(&p);
    const i32 id = n ? py_host_id(arg[0]) : 0;
    if (guns >= 0 && id) bc_script_guns_cease(p.ship, (bc_guns_t)guns, id);
    return py_none();
}
FN(system_level) { WITH_PART; return py_int(p.state->phaser_level); }
FN(system_set_level)
{
    WITH_PART;
    const i32 level = whole(arg, n, 0);
    if (is_ours(&p) && guns_of(&p) == BC_GUNS_PHASERS && level >= 0 && level <= 2) p.state->phaser_level = (u8)level;
    return py_none();
}

/* --- what of a ship is aimed at --- */

i32 bc_script_kind_number(const char *name)
{
    for (size_t i = 0; i < COUNT(CLASSES); i++) if (!strcmp(CLASSES[i].name, name)) return CLASSES[i].number;
    return 0;
}
static bool can_be_aimed_at(const part_t *p) { return p->def && !(p->whole && p->whole->child_count) && p->def->is_targetable; }
bool bc_script_worn(const bc_script_ship_t *s, int hp)
{
    part_t p;
    return !part_at(s, hp, &p) || bc_ship_part_disabled(p.state, p.cls, p.hp);
}
/* As in the game the kind is asked of the ship's own systems only, not of what belongs to one: a
 * script that names CT_PHASER_BANK or CT_WEAPON finds nothing, CT_PHASER_SYSTEM finds its banks. */
int bc_script_aims(const bc_script_ship_t *s, i32 kind, bool working, u16 *out, int most)
{
    const bc_ship_class_t *cls;
    const bc_ship_state_t *state = bc_script_ship_state(s, &cls);
    int count = 0;
    part_t p, part;
    for (int i = 0; state && i < cls->ser_list.count; i++) {
        const int hp = cls->ser_list.entries[i].hp_index;
        if (!part_at(s, hp, &p) || state->subsystem_hp[hp] <= 0.0f || (kind && !part_is(&p, kind)) ||
            (working && kind && bc_script_worn(s, hp))) continue;
        if (can_be_aimed_at(&p)) {
            if (count < most && !(working && bc_script_worn(s, hp))) out[count++] = (u16)hp;
            continue;
        }
        for (int c = 0; c < p.whole->child_count && count < most; c++) {
            const int its = p.whole->child_hp_index[c];
            if (!part_at(s, its, &part) || !can_be_aimed_at(&part) || (working && bc_script_worn(s, its))) continue;
            if (kind || state->subsystem_hp[its] > 0.0f) out[count++] = (u16)its;
        }
    }
    return count;
}
bool bc_script_aim_point(const bc_script_ship_t *s, int hp, bc_vec3_t *at)
{
    part_t p;
    if (!part_at(s, hp, &p) || !p.def) return false;
    *at = p.def->damage_point;
    return true;
}
/* A line from there meets the hull within the system's own size of it. */
static bool hittable(const part_t *p, bc_vec3_t from)
{
    const bc_vec3_t off = bc_vec3_sub(from, p->state->pos);
    const bc_vec3_t local = { bc_vec3_dot(off, bc_vec3_cross(p->state->fwd, p->state->up)), bc_vec3_dot(off, p->state->fwd),
                              bc_vec3_dot(off, p->state->up) };
    bc_vec3_t met;
    return p->def && p->cls->hull.known && bc_hull_trace(p->cls, local, p->def->position, &met) != BC_HULL_MISS &&
           bc_vec3_dist(met, p->def->position) < p->def->radius;
}
f32 bc_script_aim_worth(const bc_script_ship_t *s, int hp, bc_vec3_t from, bool disable_first)
{
    part_t p;
    f32 most = 0.0f;
    if (!part_at(s, hp, &p) || !bc_ship_part(p.cls, hp, &most)) return -INFINITY;
    const f32 now = p.state->subsystem_hp[hp], left = now - p.def->disabled_pct * most;
    const f32 kind = is_weapon(p.type) || (p.whole && !strcmp(p.type, "shield")) ? 5.0f
                   : !p.whole ? 0.0f : !strcmp(p.type, "cloak") ? 4.0f : !strcmp(p.type, "impulse_engine") ? 3.0f
                   : !strcmp(p.type, "hull") ? -200.0f : 0.0f;
    return (p.def->is_critical ? 6.0f : 0.0f) - (disable_first && bc_script_worn(s, hp) ? 3.0f : 0.0f) -
           (now + fmaxf(left, 0.0f)) * 0.0005f + (hittable(&p, from) ? 1.0f : 0.0f) + kind;
}
FN(part_hittable)
{
    WITH_PART;
    const bc_vec3_t *from = n ? bc_script_point_of(arg[0]) : NULL;
    return from ? py_int(hittable(&p, *from)) : py_raise(vm, "TypeError", "not a point");
}
FN(part_targetable) { WITH_PART; return py_int(can_be_aimed_at(&p)); }

static py_val part_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", part_id }, { "GetName", part_name }, { "GetParentShip", part_ship },
        { "IsTypeOf", part_is_a }, { "GetObjType", part_kind }, { "IsDisabled", part_down }, { "IsCritical", part_critical },
        { "GetCondition", part_condition }, { "SetCondition", part_set_condition }, { "GetConditionPercentage", part_share },
        { "GetMaxCondition", part_most }, { "GetDisabledPercentage", part_threshold },
        { "GetCombinedConditionPercentage", part_combined },
        { "GetConditionWatcher", part_watcher }, { "GetProperty", part_property },
        { "GetNumChildSubsystems", part_count }, { "GetChildSubsystem", part_child },
        { "GetParentSubsystem", part_parent }, { "GetWorldLocation", part_place },
        { "IsOn", part_on }, { "TurnOn", part_turn_on }, { "TurnOff", part_turn_off },
        { "IsHittableFromLocation", part_hittable }, { "IsTargetable", part_targetable },
        { "GetPowerPercentageWanted", part_power }, { "SetPowerPercentageWanted", part_set_power },
    }, ENGINE[] = {
        { "GetMaxSpeed", engine_speed }, { "GetCurMaxSpeed", engine_speed },
        { "GetMaxAccel", engine_accel }, { "GetCurMaxAccel", engine_accel },
        { "GetMaxAngularVelocity", engine_spin }, { "GetCurMaxAngularVelocity", engine_spin },
        { "GetMaxAngularAccel", engine_spin_accel }, { "GetCurMaxAngularAccel", engine_spin_accel },
    }, SHIELD[] = {
        { "GetCurShields", shield_now }, { "GetMaxShields", shield_most },
        { "GetSingleShieldPercentage", shield_one }, { "GetShieldPercentage", shield_all },
        { "GetShieldWatcher", shield_watcher },
    }, POWER[] = {
        { "GetMainBatteryPower", battery_now }, { "GetMainBatteryLimit", battery_most },
        { "GetBackupBatteryPower", reserve_now }, { "GetBackupBatteryLimit", reserve_most },
        { "GetMainBatteryWatcher", battery_watcher }, { "GetBackupBatteryWatcher", reserve_watcher },
    }, CLOAK[] = {
        { "IsCloaked", cloak_is }, { "IsCloaking", cloak_starts }, { "IsDecloaking", cloak_ends },
        { "IsTryingToCloak", cloak_wanted }, { "StartCloaking", cloak_start }, { "StopCloaking", cloak_stop },
    }, WARP[] = {
        { "GetWarpState", warp_state }, { "GetWarpSequence", none },
    }, WEAPON[] = {
        { "GetChargeLevel", weapon_charge }, { "GetMaxCharge", weapon_charge_most },
        { "GetMinFiringCharge", weapon_charge_least }, { "GetChargeWatcher", weapon_charge_watcher },
        { "CanFire", weapon_may }, { "CanHit", weapon_bears }, { "GetNumReady", weapon_ready },
        { "GetDirection", tube_direction }, { "CalculateRoughDirection", weapon_direction },
        { "CalculateWeaponAppeal", weapon_appeal }, { "FireDumb", tube_fires_dumb },
    }, SYSTEM[] = {
        { "GetCurrentAmmoType", system_ammo }, { "IsInTargetList", system_fires_at },
        { "IsTryingToFire", system_tries }, { "IsFiring", system_tries }, { "GetMode", not_so }, { "SetMode", none },
        { "StartFiring", system_start }, { "StopFiring", system_stop }, { "StopFiringAtTarget", system_stop_at },
        { "GetPowerLevel", system_level }, { "SetPowerLevel", system_set_level }, { "GetNumReady", system_ready },
        { "SetAmmoType", system_load }, { "GetAmmoTypeNumber", system_ammo_number }, { "GetAmmoType", system_ammo_of },
        { "GetNumAvailableTorpsToType", system_left },
        { "GetNumAmmoTypes", system_kinds }, { "FillAmmoType", system_refill },
    };
    py_val v = FIND(LIST);
    part_t p;
    if (v.kind || !part_at(bc_script_ship_by_id(py_host_id(self)), py_host_more(self), &p)) return v;
    if (is_weapon(p.type)) return p.whole ? FIND(SYSTEM) : FIND(WEAPON);
    if (!p.whole) return v;
    /* cloaked from the start, in the game; here it is seen to cloak */
    if (bc_script_story_on() && !strcmp(p.type, "cloak") && !strcmp(name, "InstantCloak"))
        return py_native(vm, "InstantCloak", cloak_start, self);
    return !strcmp(p.type, "impulse_engine") ? FIND(ENGINE) : !strcmp(p.type, "shield") ? FIND(SHIELD)
         : !strcmp(p.type, "power") ? FIND(POWER) : !strcmp(p.type, "cloak") ? FIND(CLOAK)
         : !strcmp(p.type, "warp_engine") ? FIND(WARP) : v;
}
static const py_type PART = { "ShipSubsystem", part_attr };

/* What the data says of one, and of the whole ship (more: -1). */
FN(property_forward) { WITH_PART; return bc_script_point(vm, p.def ? p.def->forward : (bc_vec3_t){ 0.0f, 1.0f, 0.0f }); }
FN(property_up) { WITH_PART; return bc_script_point(vm, p.def ? p.def->up : (bc_vec3_t){ 0.0f, 0.0f, 1.0f }); }
FN(property_species)
{
    IDLE;
    const bc_ship_class_t *cls;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    return py_int(s && bc_script_ship_state(s, &cls) && cls->species_known ? cls->species : 0);
}
FN(property_stationary)
{
    IDLE;
    const bc_ship_class_t *cls;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    return py_int(s && bc_script_ship_state(s, &cls) && cls->stationary);
}
FN(property_attack)
{
    IDLE;
    const bc_ship_class_t *cls;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    return py_str(vm, s && bc_script_ship_state(s, &cls) ? cls->attack_script : "");
}
static py_val property_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry OF_PART[] = { { "GetOrientationForward", property_forward }, { "GetOrientationUp", property_up } },
                       OF_SHIP[] = { { "GetSpecies", property_species }, { "IsStationary", property_stationary },
                                     { "GetAIString", property_attack } };
    return py_host_more(self) < 0 ? FIND(OF_SHIP) : FIND(OF_PART);
}
static const py_type PROPERTY = { "Property", property_attr };

/* The kind of torpedo a ship has loaded */
FN(ammo_speed)
{
    IDLE;
    const bc_ship_class_t *cls;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    const bc_ship_state_t *state = s ? bc_script_ship_state(s, &cls) : NULL;
    const i32 slot = py_host_more(self);
    const bc_projectile_def_t *kind = state && slot >= 0 && slot < BC_MAX_AMMO_TYPES
                                    ? bc_registry_get_torpedo(&g_registry, cls, (u8)slot) : NULL;
    return py_float(kind ? kind->launch_speed : 0.0f);
}
static py_val ammo_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetLaunchSpeed", ammo_speed } };
    return FIND(LIST);
}
static const py_type AMMO = { "TorpedoAmmoType", ammo_attr };

/* --- the ship's list of them --- */

#define WITH_SHIP const bc_script_ship_t *s = bc_script_ship_of(vm, self); IDLE; if (!s) return nothing()

static py_val nothing_attr(py_vm *vm, py_val self, const char *name) { (void)vm; (void)self; (void)name; return nothing(); }
FN(ship_destroy)                                    /* DestroySystem(one of its systems) */
{
    WITH_SHIP;
    part_t p;
    if (n && py_host_type(arg[0]) == &PART && py_host_id(arg[0]) == s->id && part_at(s, py_host_more(arg[0]), &p)) change(&p, 0.0f);
    return py_none();
}
static const py_type MATCH = { "MatchIterator", nothing_attr };
typedef struct { i32 kind; int at; } match_t;
FN(match_start)
{
    WITH_SHIP;
    const match_t m = { whole(arg, n, 0), 0 };
    return py_host_data(vm, &MATCH, &m, sizeof(m));
}
FN(match_next)
{
    WITH_SHIP;
    match_t *m = n ? py_data(arg[0], &MATCH) : NULL;
    const bc_ship_class_t *cls;
    part_t p;
    if (!m || !bc_script_ship_state(s, &cls)) return py_none();
    while (m->at < cls->ser_list.count)
        if (part_at(s, cls->ser_list.entries[m->at++].hp_index, &p) && part_is(&p, m->kind)) return a_part(vm, s, p.hp);
    return py_none();
}
FN(systems)
{
    WITH_SHIP;
    const bc_ship_class_t *cls;
    py_val v[BC_SS_MAX_ENTRIES];
    int count = 0;
    if (bc_script_ship_state(s, &cls))
        for (int i = 0; i < cls->ser_list.count; i++) v[count++] = a_part(vm, s, cls->ser_list.entries[i].hp_index);
    return py_tuple(vm, v, count);
}
FN(ship_property) { WITH_SHIP; return py_host_obj(vm, &PROPERTY, s->id, -1); }

static py_val system_named(py_vm *vm, py_val self, i32 number)
{
    const bc_script_ship_t *s = bc_script_ship_of(vm, self);
    const int hp = s ? system_of(s, number) : -1;
    return !s ? nothing() : hp < 0 ? py_none() : a_part(vm, s, hp);
}
#define SYSTEM_FN(fn, number) FN(fn) { IDLE; return system_named(vm, self, number); }
SYSTEM_FN(its_phasers, 105) SYSTEM_FN(its_cannons, 106) SYSTEM_FN(its_tubes, 107) SYSTEM_FN(its_tractors, 108)
SYSTEM_FN(its_sensors, 113) SYSTEM_FN(its_engines, 114) SYSTEM_FN(its_warp, 115) SYSTEM_FN(its_cloak, 116)
SYSTEM_FN(its_shields, 117) SYSTEM_FN(its_reactor, 118) SYSTEM_FN(its_repairs, 119) SYSTEM_FN(its_hull, 120)

/* ship.DamageSystem(system, amount), of a campaign mission: that much of it is gone. As in the
 * game a hull at 0 does not end the ship, the next hit does. */
FN(damage_system)
{
    part_t p;
    IDLE;
    if (n < 2 || py_host_type(arg[0]) != &PART) return py_raise(vm, "TypeError", "a system and an amount");
    if (!part_of(vm, arg[0], &p)) return nothing();
    const double amount = py_number(arg[1], 0.0);
    if (!(amount > 0.0)) return py_none();
    const f32 has = p.state->subsystem_hp[p.hp], now = amount < (double)has ? has - (f32)amount : 0.0f;
    if (!strcmp(p.type, "hull")) bc_ship_set_hull_hp(p.state, p.cls, now);
    else p.state->subsystem_hp[p.hp] = now;
    return py_none();
}

/* MissionLib.DamageShip(name, least, most, disable nothing, disable weapons, engines, special):
 * each system of that ship keeps 1 - (a share between the two) of itself, as the game's does.
 * One of a kind that may not be disabled is left just above where it would be. */
py_val bc_script_damage_ship(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self;
    static const struct { const char *type; int kind; } KINDS[] = {
        { "hull", 0 }, { "shield", 0 }, { "power", 0 }, { "sensor", 0 },
        { "torpedo_tube", 1 }, { "phaser", 1 }, { "pulse_weapon", 1 }, { "tractor_beam", 1 },
        { "impulse_engine", 2 }, { "warp_engine", 2 }, { "repair", 3 }, { "cloak", 3 },
    };
    const bc_script_ship_t *s = n ? bc_script_ship_named(py_text(arg[0])) : NULL;
    const double least = n > 1 ? py_number(arg[1], 0.25) : 0.25, most = n > 2 ? py_number(arg[2], 0.75) : 0.75;
    const bool spare = n > 3 && py_number(arg[3], 0.0) != 0.0;
    for (int hp = 0; s && hp < BC_MAX_SUBSYSTEMS; hp++) {
        part_t p;
        f32 all = 0.0f;
        if (!part_at(s, hp, &p) || !p.def || !bc_ship_part(p.cls, hp, &all)) continue;
        size_t k = 0;
        while (k < sizeof(KINDS) / sizeof(KINDS[0]) && strcmp(KINDS[k].type, p.type)) k++;
        if (k == sizeof(KINDS) / sizeof(KINDS[0])) continue;
        const int kind = KINDS[k].kind;
        double left = 1.0 - ((double)(rand() % 100 + 1) / 100.0 * (most - least) + least);
        /* the game's rule, as it is written there: asked per kind for all but the main ones */
        const bool may = n > 3 + kind && kind && py_number(arg[3 + kind], 0.0) != 0.0;
        if ((kind == 0 ? spare : spare || !may) && left <= (double)p.def->disabled_pct)
            left = (double)p.def->disabled_pct + 0.1;
        change(&p, (f32)(left * (double)all));
    }
    return py_none();
}

/* MissionLib.SetConditionPercentage(system, share): of a system of several, each of them. */
py_val bc_script_set_share(py_vm *vm, py_val self, const py_val *arg, int n)
{
    part_t p;
    (void)self;
    if (n < 2 || py_host_type(arg[0]) != &PART) return py_raise(vm, "TypeError", "a system and a share");
    if (!part_of(vm, arg[0], &p)) return nothing();
    const double share_left = py_number(arg[1], 1.0);
    const int count = p.whole ? p.whole->child_count : 0;
    for (int i = 0; i < (count ? count : 1); i++) {
        part_t one = p;
        f32 all = 0.0f;
        if (count && !part_at(bc_script_ship_by_id(p.ship->id), p.whole->child_hp_index[i], &one)) continue;
        if (bc_ship_part(one.cls, one.hp, &all)) change(&one, (f32)(share_left * (double)all));
    }
    return py_none();
}

py_val bc_script_parts_attr(py_vm *vm, py_val self, const char *name)
{
    if (bc_script_story_on() && !strcmp(name, "DamageSystem"))
        return py_native(vm, "DamageSystem", damage_system, self);
    static const entry LIST[] = {
        { "GetPhaserSystem", its_phasers }, { "GetPulseWeaponSystem", its_cannons },
        { "GetTorpedoSystem", its_tubes }, { "GetTractorBeamSystem", its_tractors },
        { "GetSensorSubsystem", its_sensors }, { "GetImpulseEngineSubsystem", its_engines },
        { "GetWarpEngineSubsystem", its_warp }, { "GetCloakingSubsystem", its_cloak },
        { "GetShields", its_shields }, { "GetPowerSubsystem", its_reactor },
        { "GetRepairSubsystem", its_repairs }, { "GetHull", its_hull },
        { "GetSubsystems", systems }, { "GetShipProperty", ship_property },
        { "StartGetSubsystemMatch", match_start }, { "GetNextSubsystemMatch", match_next },
        { "EndGetSubsystemMatch", none }, { "DestroySystem", ship_destroy },
    };
    return FIND(LIST);
}

/* --- what is said of them: looked at each tick, as whoever changes one does not say so --- */

static struct {
    i32 ship;
    bool tubes;                                     /* they were looked at */
    u8 down[PARTS / 8 + 1], loaded[BC_MAX_TORPEDO_TUBES];
    u32 shots[BC_MAX_TORPEDO_TUBES], loads[BC_MAX_TORPEDO_TUBES];
} g_seen[BC_SCRIPT_SHIPS];

void bc_script_parts_clear(void) { memset(g_seen, 0, sizeof(g_seen)); g_apart.id = g_changed_count = 0; }

void bc_script_parts_look(py_vm *vm)
{
    const bool systems_heard = bc_script_event_heard("ET_SUBSYSTEM_DISABLED") || bc_script_event_heard("ET_SUBSYSTEM_OPERATIONAL");
    const bool tubes_heard = bc_script_event_heard("ET_TORPEDO_FIRED") || bc_script_event_heard("ET_TORPEDO_RELOAD");
    if (!systems_heard && !tubes_heard) return;
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        const bc_ship_class_t *cls;
        const bc_ship_state_t *state = s->state == HERE ? bc_script_ship_state(s, &cls) : NULL;
        if (!state) continue;
        const bool first = g_seen[i].ship != s->id;
        if (first) memset(&g_seen[i], 0, sizeof(g_seen[i]));
        g_seen[i].ship = s->id;
        for (int e = 0; e < cls->ser_list.count; e++) {
            const bc_ss_entry_t *entry_ = &cls->ser_list.entries[e];
            for (int c = -1; c < entry_->child_count; c++) {
                const int hp = c < 0 ? entry_->hp_index : entry_->child_hp_index[c];
                if (hp < 0 || hp >= PARTS) continue;
                const u8 bit = (u8)(1 << hp % 8);
                const bool down = bc_ship_part_disabled(state, cls, hp), was = (g_seen[i].down[hp / 8] & bit) != 0;
                if (down == was) continue;
                g_seen[i].down[hp / 8] ^= bit;
                if (!first) bc_script_event_post(down ? "ET_SUBSYSTEM_DISABLED" : "ET_SUBSYSTEM_OPERATIONAL",
                                                 a_part(vm, s, hp), bc_script_a_ship(vm, s));
            }
        }
        const bool tubes = g_seen[i].tubes;
        g_seen[i].tubes = tubes_heard;
        for (int hp = 0; tubes_heard && hp < cls->subsystem_count; hp++) {
            const int tube = count_to(cls, hp, true);
            if (tube < 0) continue;
            const int ready = bc_script_guns_ready(s, tube);
            const u8 loaded = ready >= 0 ? (u8)ready : state->torpedo_cooldown[tube] <= 0.0f;
            int has = g_seen[i].loaded[tube];
            u32 shots = loaded < has, loads = loaded > has, all_shots, all_loads;
            /* Of the server's own each one counts: it may load and fire between two looks. */
            if (bc_script_guns_counts(s, tube, &all_shots, &all_loads)) {
                shots = all_shots - g_seen[i].shots[tube];
                loads = all_loads - g_seen[i].loads[tube];
                g_seen[i].shots[tube] = all_shots;
                g_seen[i].loads[tube] = all_loads;
            }
            g_seen[i].loaded[tube] = loaded;
            while (tubes && (shots || loads)) {
                const bool fired = shots && (has > 0 || !loads);
                has += fired ? -1 : 1;
                *(fired ? &shots : &loads) -= 1;
                bc_script_event_post(fired ? "ET_TORPEDO_FIRED" : "ET_TORPEDO_RELOAD", bc_script_a_ship(vm, s), a_part(vm, s, hp));
            }
        }
    }
}

/* --- App --- */

FN(cast)                                            /* self: the class's number */
{
    IDLE;
    part_t p;
    if (!n || py_host_type(arg[0]) != &PART) return py_none();
    return part_at(bc_script_ship_by_id(py_host_id(arg[0])), py_host_more(arg[0]), &p) &&
           part_is(&p, (i32)py_number(self, 0.0)) ? arg[0] : py_none();
}
FN(cast_property) { IDLE; return n && py_host_type(arg[0]) == &PROPERTY ? arg[0] : py_none(); }

/* A part by its own number, the ships' as they are told to everybody; None if there is none. */
py_val bc_script_part_by_id(py_vm *vm, i32 id)
{
    for (int i = 0; id && i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        const bc_ship_class_t *cls;
        if (s->state == FREE || s->state == LEAVING || id <= s->id || id > s->id + 4096) continue;
        const bc_ship_state_t *state = bc_script_ship_state(s, &cls);
        part_t p;
        for (int hp = 0; state && hp < PARTS; hp++)
            if (state->subsys_obj_id[hp] == id && part_at(s, hp, &p)) return a_part(vm, s, hp);
    }
    return py_none();
}

static py_val names_attr(py_vm *vm, py_val self, const char *name)
{
    static const number LIST[] = {
        { "FRONT_SHIELDS", 0 }, { "REAR_SHIELDS", 1 }, { "TOP_SHIELDS", 2 }, { "BOTTOM_SHIELDS", 3 },
        { "LEFT_SHIELDS", 4 }, { "RIGHT_SHIELDS", 5 }, { "NUM_SHIELDS", FACES },
        { "WES_NOT_WARPING", 0 }, { "WES_WARP_INITIATED", 1 }, { "WES_WARP_BEGINNING", 2 },
        { "WES_WARP_ENDING", 3 }, { "WES_WARPING", 4 }, { "WES_DEWARP_INITIATED", 5 },
        { "WES_DEWARP_BEGINNING", 6 }, { "WES_DEWARP_ENDING", 7 },
        { "TBS_HOLD", 0 }, { "TBS_TOW", 1 }, { "TBS_PULL", 2 }, { "TBS_PUSH", 3 }, { "TBS_DOCK_STAGE_1", 4 },
        { "TBS_DOCK_STAGE_2", 5 },
    };
    (void)vm; (void)self;
    return find_number(LIST, COUNT(LIST), name);
}
static const py_type NAMES = { "class", names_attr };

py_val bc_script_parts_app(py_vm *vm, const char *name)
{
    static const char *const NAMED[] = { "ShieldClass", "WarpEngineSubsystem", "TractorBeamSystem" };
    for (size_t i = 0; i < COUNT(CLASSES); i++) {
        if (!strcmp(name, CLASSES[i].name)) return py_int(CLASSES[i].number);
        if (!strcmp(name, CLASSES[i].cast)) return py_native_named(vm, CLASSES[i].cast, cast, py_int(CLASSES[i].number));
    }
    for (size_t i = 0; i < COUNT(NAMED); i++) if (!strcmp(name, NAMED[i])) return py_host_obj(vm, &NAMES, 0, 0);
    if (!strcmp(name, "PulseWeaponProperty_Cast")) return py_native(vm, "PulseWeaponProperty_Cast", cast_property, py_none());
    return nothing();
}
