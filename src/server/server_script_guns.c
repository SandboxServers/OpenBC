/* The weapons of the ships a mission's scripts fly. A weapon system holds a list of targets as
 * long as it is trying to fire; each of its weapons looks three times a second whether it may
 * fire and whom of them it reaches. The orders say who is on the list (server_script_native.c);
 * the phasers' beams are the server's own gunnery. */
#include "server_script_inside.h"
#include "server_gunnery.h"

#include "openbc/combat.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"

enum { MANY_TARGETS = 8, MOST_READY = 8 };

#define STEP_EVERY    0.33f                         /* a ship's weapon systems are stepped this often */
#define TUBES_APART   0.5f                          /* between two torpedoes of one ship */
#define TUBE_ARC      0.5235984f                    /* to each side, and up and down: 30 degrees */
#define PULSE_LASTS   8.0f                          /* where its script does not say */
#define PULSE_REACH  30.0f                          /* times its speed */

typedef struct { i32 id; bc_vec3_t at; } aim_t;     /* a point in the target's own frame */
typedef struct { aim_t at[MANY_TARGETS]; int count; bool trying; int last; f32 since; } battery_t;
static struct {
    i32 ship;
    bc_gunnery_t phasers;
    battery_t tubes, cannons;
    f32 torpedo_at;                                 /* when the ship's last one left */
    /* loads: below 0 it is in; shots, loaded: how often, ever */
    struct { f32 fired, loads[MOST_READY]; int ready; u32 shots, loaded; } tube[BC_MAX_TORPEDO_TUBES];
    struct { f32 fired; bool has; } cannon[BC_MAX_PHASER_BANKS];
    i32 left[BC_MAX_AMMO_TYPES];                    /* torpedoes of each kind; below 0: no end to them */
} g_guns[BC_SCRIPT_SHIPS];
static f32 g_ticked;

void bc_script_guns_clear(void)
{
    memset(g_guns, 0, sizeof(g_guns));
    g_ticked = 0.0f;
}

static bool is_ours(const bc_script_ship_t *s)
{
    return bc_script_ships_in_play() && s->state == HERE && s->slot >= BC_BASE_SLOT &&
           g_peers.peers[s->slot].ship.object_id == s->id;
}
static int most_ready(const bc_subsystem_def_t *tube)
{
    return tube->max_ready < 1 ? 1 : tube->max_ready > MOST_READY ? MOST_READY : tube->max_ready;
}
/* Its tubes with torpedoes of this kind: in them at once, as far as there are any, or loading. */
static void fill(int i, const bc_ship_class_t *cls, int kind, bool at_once)
{
    const i32 left = g_guns[i].left[kind];
    int all = 0;
    for (int hp = 0, tube = 0; hp < cls->subsystem_count && tube < BC_MAX_TORPEDO_TUBES; hp++) {
        if (strcmp(cls->subsystems[hp].type, "torpedo_tube")) continue;
        const int most = at_once ? most_ready(&cls->subsystems[hp]) : 0;
        g_guns[i].tube[tube].shots += (u32)g_guns[i].tube[tube].ready;      /* emptied: the game says fired, too */
        g_guns[i].tube[tube].ready = 0;
        for (int k = 0; k < MOST_READY; k++) {
            const bool has = k < most && (left < 0 || left > all);
            g_guns[i].tube[tube].loads[k] = has ? -1.0f : 0.0f;
            g_guns[i].tube[tube].ready += has;
            g_guns[i].tube[tube].loaded += has;
            all += has;
        }
        tube++;
    }
}
/* A weapon system of a new ship begins anywhere in its step: ships made together don't fire together. */
static f32 step_begun(void) { return STEP_EVERY * (f32)bc_script_random(1000) / 1000.0f; }
/* The ship's own, loaded if it is new; -1: it is not the server's. */
static int guns_of(const bc_script_ship_t *s)
{
    const int i = (int)(s - g_script_ships);
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = is_ours(s) ? bc_script_ship_state(s, &cls) : NULL;
    if (!ship) return -1;
    if (g_guns[i].ship == s->id) return i;
    memset(&g_guns[i], 0, sizeof(g_guns[i]));
    g_guns[i].ship = s->id;
    g_guns[i].torpedo_at = -TUBES_APART;
    g_guns[i].tubes.since = step_begun();
    g_guns[i].cannons.since = step_begun();
    for (int tube = 0; tube < BC_MAX_TORPEDO_TUBES; tube++) g_guns[i].tube[tube].fired = -1000.0f;
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) g_guns[i].cannon[bank].fired = -1000.0f;
    memcpy(g_guns[i].left, cls->torpedo_store, sizeof(g_guns[i].left));
    fill(i, cls, ship->torpedo_type < BC_MAX_AMMO_TYPES ? ship->torpedo_type : 0, true);
    return i;
}

/* --- what is asked of a system --- */

static battery_t *battery(int i, bc_guns_t which)
{
    return which == BC_GUNS_TUBES ? &g_guns[i].tubes : which == BC_GUNS_CANNONS ? &g_guns[i].cannons : NULL;
}
static const char *const TYPES[BC_GUNS_KINDS] = { "phaser", "torpedo_tube", "pulse_weapon" };

/* Its group among the systems, or -1 */
static int group_of(const bc_ship_class_t *cls, bc_guns_t which)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        f32 most;
        const bc_subsystem_def_t *def = bc_ship_part(cls, e->hp_index, &most);
        if (!strcmp(def ? def->type : e->weapons, TYPES[which])) return i;
    }
    return -1;
}
/* A weapon of a system by its number among those of its kind */
static int weapon_at(const bc_ship_class_t *cls, bc_guns_t which, int number, int *count)
{
    int seen = 0, found = -1;
    for (int hp = 0; hp < cls->subsystem_count; hp++) {
        if (strcmp(cls->subsystems[hp].type, TYPES[which])) continue;
        if (seen++ == number) found = hp;
    }
    if (count) *count = seen;
    return found;
}
static bool can_work(const bc_ship_state_t *ship, const bc_ship_class_t *cls, bc_guns_t which)
{
    const int group = group_of(cls, which);
    return group >= 0 && ship->subsys_enabled[group] &&
           !bc_ship_part_disabled(ship, cls, cls->ser_list.entries[group].hp_index);
}

void bc_script_guns_fire_at(const bc_script_ship_t *s, bc_guns_t which, i32 target, bc_vec3_t at)
{
    const int i = guns_of(s);
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    if (i < 0 || !target || !isfinite(bc_vec3_len(at)) || !can_work(ship, cls, which)) return;
    if (which == BC_GUNS_PHASERS) {
        bc_gunnery_aim(&g_guns[i].phasers, s->slot, target, at);
        return;
    }
    battery_t *b = battery(i, which);
    int k = 0;
    while (k < b->count && b->at[k].id != target) k++;
    if (k == MANY_TARGETS) return;
    if (k == b->count) b->count++;
    b->at[k] = (aim_t){ target, at };
    b->trying = true;
}
void bc_script_guns_cease(const bc_script_ship_t *s, bc_guns_t which, i32 target)
{
    const int i = guns_of(s);
    if (i < 0) return;
    if (which == BC_GUNS_PHASERS) {
        if (target) bc_gunnery_drop(&g_guns[i].phasers, s->slot, target);
        else bc_gunnery_stop(&g_guns[i].phasers, s->slot);
        return;
    }
    battery_t *b = battery(i, which);
    int kept = 0;
    for (int k = 0; k < b->count; k++) if (target && b->at[k].id != target) b->at[kept++] = b->at[k];
    b->count = kept;
    b->trying = kept > 0;
}
bool bc_script_guns_aims_at(const bc_script_ship_t *s, bc_guns_t which, i32 target)
{
    const int i = guns_of(s);
    if (i < 0) return false;
    if (which == BC_GUNS_PHASERS) {
        for (int k = 0; k < g_guns[i].phasers.count; k++)
            if (!target || g_guns[i].phasers.targets[k] == target) return true;
        return false;
    }
    const battery_t *b = battery(i, which);
    for (int k = 0; k < b->count; k++) if (!target || b->at[k].id == target) return true;
    return false;
}
int bc_script_guns_ready(const bc_script_ship_t *s, int tube)
{
    const int i = guns_of(s);
    return i < 0 || tube < 0 || tube >= BC_MAX_TORPEDO_TUBES ? -1 : g_guns[i].tube[tube].ready;
}
bool bc_script_guns_counts(const bc_script_ship_t *s, int tube, u32 *shots, u32 *loaded)
{
    if (bc_script_guns_ready(s, tube) < 0) return false;
    const int i = guns_of(s);
    *shots = g_guns[i].tube[tube].shots;
    *loaded = g_guns[i].tube[tube].loaded;
    return true;
}
i32 bc_script_guns_left(const bc_script_ship_t *s, int kind)
{
    const int i = guns_of(s);
    return i < 0 || kind < 0 || kind >= BC_MAX_AMMO_TYPES ? -1 : g_guns[i].left[kind];
}
/* As many of a kind as the ship carries at most. A player's own game counts that player's. */
void bc_script_guns_refill(const bc_script_ship_t *s, int kind)
{
    const int i = guns_of(s);
    const bc_ship_class_t *cls;
    if (i >= 0 && kind >= 0 && kind < BC_MAX_AMMO_TYPES && bc_script_ship_state(s, &cls))
        g_guns[i].left[kind] = cls->torpedo_store[kind];
}

/* Another kind of torpedo: the tubes are emptied, and load it from the start or have it at once. */
void bc_script_guns_load(const bc_script_ship_t *s, int kind, bool at_once)
{
    const int i = guns_of(s);
    const bc_ship_class_t *cls;
    bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    if (i < 0 || kind < 0 || kind >= BC_MAX_AMMO_TYPES || !cls->torpedo_types[kind]) return;
    fill(i, cls, kind, at_once);
    if (ship->torpedo_type == kind) return;
    ship->torpedo_type = (u8)kind;
    const int group = group_of(cls, BC_GUNS_TUBES);
    if (group >= 0) bc_ship_tells_torpedo_type(s->slot, cls->ser_list.entries[group].hp_index, (u8)kind);
}

/* --- firing --- */

static bc_vec3_t turned(const bc_ship_state_t *ship, bc_vec3_t v)
{
    return bc_vec3_sub(bc_combat_ship_to_world(ship, v), ship->pos);
}
/* Within these angles of a weapon's own axes */
static bool in_reach(const bc_ship_state_t *ship, const bc_subsystem_def_t *w, bc_vec3_t ahead, bc_vec3_t right,
                     bc_vec3_t up, const f32 width[2], const f32 height[2], bc_vec3_t at)
{
    const bc_vec3_t off = bc_vec3_sub(at, bc_combat_ship_to_world(ship, w->damage_point));
    const f32 x = bc_vec3_dot(off, turned(ship, ahead));
    if (x <= 0.0f) return false;
    const f32 across = atan2f(bc_vec3_dot(off, turned(ship, right)), x), above = atan2f(bc_vec3_dot(off, turned(ship, up)), x);
    return across >= width[0] && across <= width[1] && above >= height[0] && above <= height[1];
}
static bool tube_reaches(const bc_ship_state_t *ship, const bc_subsystem_def_t *w, bc_vec3_t at)
{
    static const f32 ARC[2] = { -TUBE_ARC, TUBE_ARC };
    const bc_vec3_t ahead = bc_vec3_normalize(w->direction);
    bc_vec3_t right = bc_vec3_normalize(w->right);
    if (bc_vec3_len(right) < 0.5f)                  /* the data names none */
        right = bc_vec3_normalize(bc_vec3_cross(ahead, fabsf(ahead.z) < 0.9f ? (bc_vec3_t){ 0.0f, 0.0f, 1.0f }
                                                                            : (bc_vec3_t){ 0.0f, 1.0f, 0.0f }));
    return in_reach(ship, w, ahead, right, bc_vec3_cross(right, ahead), ARC, ARC, at);
}
/* The way a cannon's bolt has to go to meet the target; false: it cannot. */
static bool pulse_reaches(const bc_ship_state_t *ship, const bc_subsystem_def_t *w, const bc_ship_state_t *target,
                          bc_vec3_t at, bc_vec3_t *way)
{
    const bc_projectile_def_t *kind = bc_registry_find_projectile(&g_registry, w->projectile);
    if (!kind) return false;
    const bc_vec3_t from = bc_combat_ship_to_world(ship, w->damage_point), off = bc_vec3_sub(at, from);
    const f32 away = bc_vec3_len(off);
    if (away <= 0.0f) return false;
    const bc_vec3_t toward = bc_vec3_scale(off, 1.0f / away);
    const f32 speed = kind->launch_speed + bc_vec3_dot(ship->vel, toward) - bc_vec3_dot(target->vel, toward);
    if (speed <= 0.0f) return false;
    const f32 time = away / speed;
    if (time > (kind->lifetime > 0.0f ? kind->lifetime : PULSE_LASTS)) return false;
    const bc_vec3_t then = bc_vec3_sub(bc_predicted(at, target->vel, target->accel, time), bc_vec3_scale(ship->vel, time));
    const bc_vec3_t right = bc_vec3_cross(w->forward, w->up);
    if (bc_vec3_dist(then, from) > speed * PULSE_REACH ||
        !in_reach(ship, w, w->forward, right, w->up, w->arc_width, w->arc_height, then)) return false;
    *way = bc_vec3_normalize(bc_vec3_sub(then, from));
    return true;
}

static bool tube_may(int i, const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp, int tube)
{
    return g_guns[i].tube[tube].ready > 0 && ship->alive && bc_cloak_can_fire(ship) &&
           g_game_time - g_guns[i].torpedo_at >= TUBES_APART &&
           g_game_time - g_guns[i].tube[tube].fired >= cls->subsystems[hp].immediate_delay &&
           !bc_combat_weapon_disabled(ship, cls, hp);
}
static bool cannon_may(int i, const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp, int bank)
{
    const bc_subsystem_def_t *w = &cls->subsystems[hp];
    /* One that has fired once needs no more than what the next bolt takes. */
    return ship->alive && bc_cloak_can_fire(ship) && ship->phaser_charge[bank] >= w->discharge_rate &&
           bc_torpedo_has_room(&g_torpedoes) &&
           (g_guns[i].cannon[bank].has || ship->phaser_charge[bank] >= w->min_firing_charge) &&
           g_game_time - g_guns[i].cannon[bank].fired >= w->cooldown_time && !bc_combat_weapon_disabled(ship, cls, hp);
}

static bool fire_tube(int i, int slot, const bc_ship_state_t *ship, int hp, int tube, i32 target, bc_vec3_t at)
{
    const int kind = ship->torpedo_type < BC_MAX_AMMO_TYPES ? ship->torpedo_type : 0;
    if (!bc_ship_fires_torpedo(slot, hp, target, at)) return false;
    g_guns[i].torpedo_at = g_guns[i].tube[tube].fired = g_game_time;
    g_guns[i].tube[tube].ready--;
    g_guns[i].tube[tube].shots++;
    if (g_guns[i].left[kind] > 0) g_guns[i].left[kind]--;
    /* As in the game: the first place that is not on its way in, be it one still empty. */
    for (int k = 0; k < MOST_READY; k++) {
        if (g_guns[i].tube[tube].loads[k] > 0.0f) continue;
        g_guns[i].tube[tube].loads[k] = 0.0f;
        break;
    }
    return true;
}

/* Phasers and cannons are counted together there. */
static int bank_of(const bc_ship_class_t *cls, int hp)
{
    int bank = 0;
    for (int i = 0; i < hp; i++)
        bank += !strcmp(cls->subsystems[i].type, "phaser") || !strcmp(cls->subsystems[i].type, "pulse_weapon");
    return bank;
}

static bool weapon_fires(int i, const bc_script_ship_t *s, bc_guns_t which, int number, int hp)
{
    const bc_ship_class_t *cls, *its;
    bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    const battery_t *b = battery(i, which);
    const int bank = which == BC_GUNS_CANNONS ? bank_of(cls, hp) : number;
    if (which == BC_GUNS_CANNONS && bank >= BC_MAX_PHASER_BANKS) return false;
    if (which == BC_GUNS_TUBES ? !tube_may(i, ship, cls, hp, number) : !cannon_may(i, ship, cls, hp, bank)) return false;
    for (int k = 0; k < b->count; k++) {
        const bc_script_ship_t *t = bc_script_ship_by_id(b->at[k].id);
        const bc_ship_state_t *target = t ? bc_script_ship_state(t, &its) : NULL;
        if (!target) continue;
        const bc_vec3_t at = bc_combat_ship_to_world(target, b->at[k].at);
        if (which == BC_GUNS_TUBES) {
            if (tube_reaches(ship, &cls->subsystems[hp], at) &&
                fire_tube(i, s->slot, ship, hp, number, t->id, b->at[k].at)) return true;
            continue;
        }
        bc_vec3_t way;
        if (!pulse_reaches(ship, &cls->subsystems[hp], target, at, &way) ||
            !bc_server_fire_pulse(s->slot, ship->subsys_obj_id[hp], t->id, way)) continue;
        ship->phaser_charge[bank] -= cls->subsystems[hp].discharge_rate;
        g_guns[i].cannon[bank].fired = g_game_time;
        g_guns[i].cannon[bank].has = true;
        return true;
    }
    return false;
}

/* Without a target, straight ahead */
void bc_script_guns_fire_ahead(const bc_script_ship_t *s, int hp)
{
    const int i = guns_of(s);
    const bc_ship_class_t *cls;
    const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    int tube = 0;
    if (i < 0 || hp < 0 || hp >= cls->subsystem_count || strcmp(cls->subsystems[hp].type, "torpedo_tube")) return;
    for (int k = 0; k < hp; k++) tube += !strcmp(cls->subsystems[k].type, "torpedo_tube");
    if (tube < BC_MAX_TORPEDO_TUBES && tube_may(i, ship, cls, hp, tube))
        fire_tube(i, s->slot, ship, hp, tube, 0, (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
}

/* --- each tick --- */

static void load_tubes(int i, const bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt)
{
    const int kind = ship->torpedo_type < BC_MAX_AMMO_TYPES ? ship->torpedo_type : 0;
    int all = 0;
    for (int tube = 0; tube < BC_MAX_TORPEDO_TUBES; tube++) all += g_guns[i].tube[tube].ready;
    for (int hp = 0, tube = 0; hp < cls->subsystem_count && tube < BC_MAX_TORPEDO_TUBES; hp++) {
        const bc_subsystem_def_t *w = &cls->subsystems[hp];
        if (strcmp(w->type, "torpedo_tube")) continue;
        f32 *loads = g_guns[i].tube[tube].loads;
        const f32 gets = dt * bc_ship_power_to(ship, cls, hp);
        for (int k = 0; k < most_ready(w) && g_guns[i].tube[tube].ready < most_ready(w); k++) {
            if (loads[k] < 0.0f) continue;
            loads[k] += gets;
            if (loads[k] <= w->reload_delay || (g_guns[i].left[kind] >= 0 && g_guns[i].left[kind] <= all)) continue;
            loads[k] = -1.0f;
            g_guns[i].tube[tube].ready++;
            g_guns[i].tube[tube].loaded++;
            all++;
        }
        tube++;
    }
}

static void run_battery(int i, const bc_script_ship_t *s, bc_guns_t which, bool jumps, f32 dt)
{
    const bc_ship_class_t *cls, *its;
    bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
    battery_t *b = battery(i, which);
    int kept = 0, count;
    /* The step comes round whether there is anything to fire at or not; none is made up for. */
    b->since += dt;
    if (b->since < STEP_EVERY) return;
    b->since = fmodf(b->since, STEP_EVERY);
    if (!b->trying || jumps) return;
    if (!can_work(ship, cls, which)) {
        bc_script_guns_cease(s, which, 0);
        return;
    }
    for (int k = 0; k < b->count; k++) {
        const bc_script_ship_t *t = bc_script_ship_by_id(b->at[k].id);
        const bc_ship_state_t *target = t && t->state != FREE && t->state != LEAVING ? bc_script_ship_state(t, &its) : NULL;
        if (target && target->cloak_state != BC_CLOAK_CLOAKED && bc_same_place(ship, target)) b->at[kept++] = b->at[k];
    }
    b->count = kept;
    weapon_at(cls, which, -1, &count);
    if (which == BC_GUNS_TUBES && count > BC_MAX_TORPEDO_TUBES) count = BC_MAX_TORPEDO_TUBES;
    const bool single = which == BC_GUNS_CANNONS && cls->pulses_single;
    const int first = single ? b->last : b->last + 1;           /* one at a time stays with the same */
    for (int k = 0; k < count; k++) {
        const int number = (first + k) % count, hp = weapon_at(cls, which, number, NULL);
        const int bank = which == BC_GUNS_CANNONS ? bank_of(cls, hp) : number;
        if (which == BC_GUNS_CANNONS && bank >= BC_MAX_PHASER_BANKS) continue;
        if (!weapon_fires(i, s, which, number, hp)) continue;
        b->last = number;
        if (single) break;
    }
}

void bc_script_guns_tick(void)
{
    const f32 dt = g_ticked > 0.0f && g_game_time > g_ticked ? g_game_time - g_ticked : 0.0f;
    g_ticked = g_game_time;
    for (int n = 0; n < BC_SCRIPT_SHIPS; n++) {
        const bc_script_ship_t *s = &g_script_ships[n];
        const bc_ship_class_t *cls;
        if (s->state != HERE || s->station) continue;           /* a station's are the server's own */
        const int i = guns_of(s);
        const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
        if (i < 0 || !ship->alive) continue;
        const bool jumps = bc_script_flight(s)->jumps;
        load_tubes(i, ship, cls, dt);
        run_battery(i, s, BC_GUNS_TUBES, jumps, dt);
        run_battery(i, s, BC_GUNS_CANNONS, jumps, dt);
        bc_gunnery_t *g = &g_guns[i].phasers;
        if (!g->count) continue;
        if (!can_work(ship, cls, BC_GUNS_PHASERS)) bc_gunnery_stop(g, s->slot);
        else if (jumps) bc_phaser_aim_at(s->slot, -1);
        else bc_gunnery_tick(g, s->slot, dt);
    }
}
