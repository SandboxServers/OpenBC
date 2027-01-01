#include "bot/bot_ship.h"
#include "openbc/telemetry.h"

#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/hull.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define COLLISION_CLASS_ID 0x00008124
#define COLLISION_EVENT  0x00800050
#define CONTACT_DISTANCE 180     /* of 255, for a ship whose hull is not surveyed */
/* An original Akira and Galaxy touch, bow to stern, 5.5 apart: hulls are that much
 * smaller than the spheres around them. */
#define HULL_PART        0.77f
#define CONTACT_SLACK    0.5f
#define CIRCLE_RADIUS    40.0f
#define COME_GAP         8.0f    /* space left between hulls */
#define ATTACK_GAP       25.0f
#define DODGE_GAP        12.0f   /* nearer than this to any ship, a bot turns away */
#define DODGE_CLEAR      6.0f    /* that much farther off it goes on */
#define DODGE_LOOK_SEC   1.5f    /* two ships that close in are seen as nearer */
#define TUBE_GAP_SEC     0.5f    /* between two tubes of a ship */
#define TUBE_ARC         0.5235984f /* 30 degrees to each side, and up or down */
#define PILOT_COS        0.98480775f /* 10 degrees, the game's own AI (FireScript) */
#define TORPEDO_RANGE    100.0f
#define PULSE_LIFETIME   8.0f    /* of a bolt whose script names none */
/* A stock ship looks at what its cannons and tubes can do this often. */
#define WEAPON_UPDATE_SEC 0.33f

/* The class's tubes, as subsystem indices; returns how many. */
static int tubes_of(const bc_ship_class_t *cls, int at[BC_MAX_TORPEDO_TUBES])
{
    int n = 0;
    for (int i = 0; i < cls->subsystem_count && n < BC_MAX_TORPEDO_TUBES; i++)
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0) at[n++] = i;
    return n;
}

static int tube_holds(const bc_subsystem_def_t *tube)
{
    if (tube->max_ready < 1) return 1;
    return tube->max_ready < BOT_MAX_READY ? tube->max_ready : BOT_MAX_READY;
}

/* Puts a torpedo in a tube that has room, if one of the kind is left that is in no
 * tube. The place that has reloaded longest stops. */
static void load_tube(bot_ship_t *s, int tube, int holds)
{
    bot_tube_t *t = &s->tube[tube];
    int left = s->store[s->st.torpedo_type], in_tubes = 0;
    for (int i = 0; i < BC_MAX_TORPEDO_TUBES; i++) in_tubes += s->tube[i].ready;
    if (t->ready >= holds || (left >= 0 && left - in_tubes <= 0)) return;
    t->ready++;
    int longest = -1;
    for (int i = 0; i < holds; i++)
        if (t->reload[i] > (longest < 0 ? -1.0f : t->reload[longest])) longest = i;
    if (longest >= 0) t->reload[longest] = -1.0f;
}

/* A new ship's tubes are full, as far as what it carries goes. */
static void fill_tubes(bot_ship_t *s)
{
    int at[BC_MAX_TORPEDO_TUBES];
    int n = tubes_of(s->cls, at);
    for (int i = 0; i < BC_MAX_AMMO_TYPES; i++) s->store[i] = s->cls->torpedo_store[i];
    for (int k = 0; k < n; k++) {
        int holds = tube_holds(&s->cls->subsystems[at[k]]);
        for (int i = 0; i < BOT_MAX_READY; i++) s->tube[k].reload[i] = -1.0f;
        s->tube[k].fired = -1000.0f;
        for (int i = 0; i < holds; i++) load_tube(s, k, holds);
    }
    s->torpedo_fired = -1000.0f;
    s->tube_last = -1;
}

/* Each emptied place reloads by itself, at the power the torpedo system gets. */
static void reload_tubes(bot_ship_t *s, f32 dt)
{
    int at[BC_MAX_TORPEDO_TUBES];
    int n = tubes_of(s->cls, at);
    for (int k = 0; k < n; k++) {
        const bc_subsystem_def_t *ss = &s->cls->subsystems[at[k]];
        int holds = tube_holds(ss);
        f32 power = bc_ship_power_to(&s->st, s->cls, at[k]);
        for (int i = 0; i < holds && s->tube[k].ready < holds; i++) {
            if (s->tube[k].reload[i] < 0.0f) continue;
            s->tube[k].reload[i] += power * dt;
            if (s->tube[k].reload[i] > ss->reload_delay) load_tube(s, k, holds);
        }
    }
}

/* Has a tube a torpedo in it that it could launch, but for the time? */
static bool tube_loaded(const bot_ship_t *s, int tube)
{
    return s->tube[tube].ready > 0 && bc_combat_can_fire_torpedo(&s->st, s->cls, tube);
}

void bot_ship_init(bot_ship_t *s, const bc_ship_class_t *cls, int class_index,
                   i32 object_id, u8 slot, u8 team, bc_vec3_t pos)
{
    bot_behavior_t behavior = s->behavior;
    int weapons = s->weapons;
    const bc_world_t *world = s->world;
    memset(s, 0, sizeof(*s));
    s->world = world;
    s->behavior = behavior;
    s->weapons = weapons;
    s->cls = cls;
    bc_ship_init(&s->st, cls, class_index, object_id, slot, team);
    bc_ship_assign_subsystem_ids(&s->st, cls);
    bc_ship_place(&s->st, pos.x, pos.y, pos.z);
    s->home = pos;
    s->sent_abs = pos;
    s->aim_sub = -1;
    s->weapon_due = WEAPON_UPDATE_SEC;        /* the first update is at once */
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) s->pulse_fired[i] = -1000.0f;
    s->pulse_last = -1;
    fill_tubes(s);
    s->phaser_range = 60.0f;
    s->torpedo_range = TORPEDO_RANGE;
}

int bot_ship_next_kind(const bot_ship_t *s)
{
    for (int step = 1; step < BC_MAX_AMMO_TYPES; step++) {
        int kind = (s->st.torpedo_type + step) % BC_MAX_AMMO_TYPES;
        if (s->cls->torpedo_types[kind] && s->store[kind] != 0) return kind;
    }
    return -1;
}

void bot_ship_load_kind(bot_ship_t *s, int kind)
{
    int at[BC_MAX_TORPEDO_TUBES];
    int n = tubes_of(s->cls, at);
    if (kind < 0 || kind >= BC_MAX_AMMO_TYPES || kind == s->st.torpedo_type) return;
    s->st.torpedo_type = (u8)kind;
    for (int k = 0; k < n; k++) {
        s->tube[k].ready = 0;
        for (int i = 0; i < tube_holds(&s->cls->subsystems[at[k]]); i++)
            s->tube[k].reload[i] = 0.0f;
    }
    /* What flies, and at what speed, is the new kind's from here on. */
    if (s->kinds[kind]) s->torpedo = s->kinds[kind];
}

/* --- Spawn message --- */

/* A top-level system's kind: its own type, or its first child's when it is
 * only a container for weapons. */
int bot_build_power(bot_ship_t *s, f32 game_time, int percent, u8 *buf,
                    int size)
{
    u8 pairs[2 * BC_SS_MAX_ENTRIES];
    int len = 0;
    for (int i = 0; i < s->cls->ser_list.count; i++) {
        int format = s->cls->ser_list.entries[i].format;
        if (format != BC_SS_FORMAT_POWERED && format != BC_SS_FORMAT_SHIELD) continue;
        /* Its own reckoning goes by what it tells. */
        bc_ship_set_power(&s->st, s->cls, i, (u8)percent);
        pairs[len++] = (u8)i;
        pairs[len++] = (u8)((percent * 255 + 124) / 125);
    }
    return bc_build_state_update(buf, size, s->st.object_id, game_time, BC_DIRTY_POWER,
                                 pairs, len);
}

const char *bot_region(const bc_world_t *map, int number)
{
    static const char *const STOCK[] = {
        "Multi1", "Multi2", "Multi3", "Multi4", "Multi5", "Multi6", "Multi7",
        "Albirea3", "Poseidon2",
    };
    if (map->name[0]) return map->name;
    if (number < 1 || number > (int)(sizeof(STOCK) / sizeof(STOCK[0]))) number = 1;
    return STOCK[number - 1];
}

int bot_build_spawn(const bot_ship_t *s, const char *name, const char *system,
                    u8 *buf, int size)
{
    return bc_ship_build_create(&s->st, s->cls, NULL, true, name, system, buf, size);
}

/* --- Movement message --- */

int bot_build_update(bot_ship_t *s, f32 game_time, bool full, u8 *buf, int size)
{
    u8 fields[64];
    bc_buffer_t b;
    const bc_ship_state_t *st = &s->st;
    u8 dirty = BC_DIRTY_ORIENT_FWD | BC_DIRTY_ORIENT_UP | BC_DIRTY_SPEED;
    bool ok;

    bc_buf_init(&b, fields, sizeof(fields));
    if (full) {
        dirty |= BC_DIRTY_POSITION_ABS;
        s->sent_abs = st->pos;
        ok = bc_buf_write_f32(&b, st->pos.x) &&
             bc_buf_write_f32(&b, st->pos.y) &&
             bc_buf_write_f32(&b, st->pos.z) &&
             bc_buf_write_bit(&b, false);     /* no file-integrity hash */
    } else {
        bc_vec3_t off = bc_vec3_sub(st->pos, s->sent_abs);
        dirty |= BC_DIRTY_POSITION_DELTA;
        ok = bc_buf_write_cv4(&b, off.x, off.y, off.z);
    }
    ok = ok && bc_buf_write_cv3(&b, st->fwd.x, st->fwd.y, st->fwd.z) &&
         bc_buf_write_cv3(&b, st->up.x, st->up.y, st->up.z) &&
         bc_buf_write_cf16(&b, st->speed);
    if (full && s->cls->can_cloak) {
        dirty |= BC_DIRTY_CLOAK_STATE;
        ok = ok && bc_buf_write_bit(&b, s->cloak_on);
    }
    if (!ok) return -1;
    return bc_build_state_update(buf, size, st->object_id, game_time, dirty,
                                 fields, (int)b.pos);
}

/* --- Flying --- */

f32 bot_ship_engines(const bot_ship_t *s)
{
    return bc_ship_engine_power(&s->st, s->cls);
}

/* How much the speed can change in `dt`. */
static f32 engine_step(const bot_ship_t *s, f32 engines, f32 dt)
{
    if (engines > 0.0f) return s->cls->max_accel * engines * dt;
    return bc_ship_engines_starved(&s->st, s->cls) ? 0.0f : BC_DRIFT_SLOWING * dt;
}

/* `wanted` is what the helm asks of whole engines at the normal setting; damage and
 * the engine slider scale what they give, and how fast they get there. */
static void approach_speed(bot_ship_t *s, f32 wanted, f32 dt)
{
    f32 engines = bot_ship_engines(s);
    wanted *= engines;
    /* Without engines it drifts to a stop, as the server has it follow. Engines that
     * are only out of power for the moment change nothing: the speed stays. */
    f32 step = engine_step(s, engines, dt);
    f32 diff = wanted - s->st.speed;
    if (diff > step) diff = step;
    if (diff < -step) diff = -step;
    s->st.speed = fmaxf(s->st.speed + diff, 0.0f);      /* at 125 % past class speed */
}

/* The way from this ship to another and how much of it is the other: the sphere it is
 * met as. A station's sphere is far larger than the station, which hangs in the middle
 * of it (the Starbase: 139 across the radius, its hull as near as 22), so there it is
 * the way to the nearest of its hull. */
/* Looking through a station's hull costs some 250 microseconds, so the place found is
 * kept until the ship has gone this far from where it looked, or the station moved. */
#define LOOK_AGAIN  2.0f

static bc_vec3_t way_to(bot_ship_t *s, const bot_obstacle_t *o, f32 *body)
{
    if (o->cls && o->cls->max_speed <= 0.0f && o->cls->hull.known) {
        if (!s->near_known || bc_vec3_dist(s->near_from, s->st.pos) > LOOK_AGAIN ||
            bc_vec3_dist(s->near_station, o->pos) > 0.0f) {
            bc_hull_pose_t its = { o->cls, o->pos, o->fwd, o->up };
            bc_hull_nearest(&its, s->st.pos, &s->near_point);
            s->near_from = s->st.pos;
            s->near_station = o->pos;
            s->near_known = true;
        }
        *body = 0.0f;
        return bc_vec3_sub(s->near_point, s->st.pos);
    }
    *body = o->radius;
    return bc_vec3_sub(o->pos, s->st.pos);
}

#define START_ROOM  5.0f        /* between a new ship and what it appears beside */
#define START_STEP  4.0f        /* of the search outward from a station */
#define START_RINGS 5           /* how far to look for a place no ship is at */

/* How far from its origin a hull's cells can be. A station's is not in the middle of
 * it, and reaches far past what two ships are taken to touch at. */
static f32 hull_extent(const bc_hull_shape_t *h)
{
    bc_vec3_t corner = { fmaxf(fabsf(h->low.x), fabsf(h->high.x)),
                         fmaxf(fabsf(h->low.y), fabsf(h->high.y)),
                         fmaxf(fabsf(h->low.z), fabsf(h->high.z)) };
    return bc_vec3_len(corner);
}

/* How far a hull's solid can reach from the middle of one of its cells, by which the
 * nearest of it is told: the rest of the cell, and a cube of the solid beyond that. A
 * starbase's cells and cubes are both several units. */
static f32 solid_past_middle(const bc_hull_shape_t *h)
{
    bc_vec3_t past = {
        (h->high.x - h->low.x) / (f32)h->cells[0] * 0.5f + h->solid_cube,
        (h->high.y - h->low.y) / (f32)h->cells[1] * 0.5f + h->solid_cube,
        (h->high.z - h->low.z) / (f32)h->cells[2] * 0.5f + h->solid_cube };
    return bc_vec3_len(past);
}

static bc_vec3_t out_of_stations(bc_vec3_t start, f32 reach,
                                 const bot_obstacle_t *others, int count)
{
    for (int i = 0; i < count; i++) {
        const bot_obstacle_t *o = &others[i];
        if (!o->cls || o->cls->max_speed > 0.0f || !o->cls->hull.known) continue;
        bc_vec3_t off = bc_vec3_sub(start, o->pos);
        f32 at = bc_vec3_len(off);
        bc_vec3_t out = at > 0.01f ? bc_vec3_scale(off, 1.0f / at)
                                   : (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
        /* From beyond all of the hull inward: a hull has hollows, and a place in one
         * is clear of it without being a way out. */
        f32 room = reach + START_ROOM + solid_past_middle(&o->cls->hull);
        f32 t = hull_extent(&o->cls->hull) + room;
        bc_hull_pose_t its = { o->cls, o->pos, o->fwd, o->up };
        bool moved = false;
        while (t > at) {
            f32 next = fmaxf(t - START_STEP, at);
            bc_vec3_t point;
            if (bc_hull_nearest(&its, bc_vec3_add(o->pos, bc_vec3_scale(out, next)),
                                &point) < room) {
                moved = true;
                break;
            }
            t = next;
        }
        if (!moved) continue;
        for (int j = 0; j < count; j++) {
            bc_vec3_t place = bc_vec3_add(o->pos, bc_vec3_scale(out, t));
            if (j == i || bc_vec3_dist(place, others[j].pos) >=
                          reach + others[j].radius + START_ROOM) continue;
            t += reach + others[j].radius + START_ROOM;
            j = -1;                     /* from there, past all of them again */
        }
        start = bc_vec3_add(o->pos, bc_vec3_scale(out, t));
    }
    return start;
}

/* The room a new ship of this reach would have at a place: how far it is beyond what it
 * must keep from the nearest of the others that move. Below zero, too close. */
static f32 room_at(bc_vec3_t place, f32 reach, const bot_obstacle_t *others, int count)
{
    f32 least = 1.0e9f;
    for (int i = 0; i < count; i++) {
        const bot_obstacle_t *o = &others[i];
        if (o->cls && o->cls->max_speed <= 0.0f && o->cls->hull.known) continue;
        f32 spare = bc_vec3_dist(place, o->pos) - reach - o->radius - START_ROOM;
        least = fminf(least, spare);
    }
    return least;
}

bool bot_start_free(bc_vec3_t place, f32 reach, const bot_obstacle_t *others, int count)
{
    return bc_vec3_dist(place, out_of_stations(place, reach, others, count)) <= 0.01f &&
           room_at(place, reach, others, count) >= 0.0f;
}

bc_vec3_t bot_start_clear(bc_vec3_t start, f32 reach, const bot_obstacle_t *others,
                          int count)
{
    /* The ways to look for another place: the six faces and eight corners of a cube. */
    static const bc_vec3_t ways[] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, 1, 0 }, { 0, -1, 0 },
        { 0.577f, 0.577f, 0.577f }, { -0.577f, 0.577f, 0.577f },
        { 0.577f, -0.577f, 0.577f }, { -0.577f, -0.577f, 0.577f },
        { 0.577f, 0.577f, -0.577f }, { -0.577f, 0.577f, -0.577f },
        { 0.577f, -0.577f, -0.577f }, { -0.577f, -0.577f, -0.577f } };

    start = out_of_stations(start, reach, others, count);
    bc_vec3_t best = start;
    f32 most = room_at(start, reach, others, count);
    const f32 step = 2.0f * reach + START_ROOM;
    for (int ring = 1; ring <= START_RINGS && most < 0.0f; ring++) {
        for (size_t w = 0; w < sizeof(ways) / sizeof(ways[0]) && most < 0.0f; w++) {
            bc_vec3_t place = bc_vec3_add(start, bc_vec3_scale(ways[w], step * (f32)ring));
            if (bc_vec3_dist(place, out_of_stations(place, reach, others, count)) > 0.01f)
                continue;                   /* within a station */
            f32 room = room_at(place, reach, others, count);
            if (room > most) {
                most = room;
                best = place;
            }
        }
    }
    return best;
}

/* A station reaches out in arms: the way straight from its nearest part may lead into
 * another. So the helm also looks along the way it is going, as wide as the ship. */
#define STATION_ROOM  3.0f     /* kept to either side of the ship */
#define STATION_STOP  5.0f     /* and ahead of it, at rest */
#define STATION_AHEAD 15.0f    /* looked beyond what it needs to stop */

/* How far the ship can go along u (of length 1) before it meets this hull; `look` if
 * that far or farther. */
static f32 hull_ahead(const bot_ship_t *s, const bot_obstacle_t *o, bc_vec3_t u, f32 look)
{
    const bc_vec3_t right = bc_vec3_cross(o->fwd, o->up);
    const bc_vec3_t a = bc_vec3_normalize(bc_vec3_cross(
        u, fabsf(u.z) < 0.9f ? (bc_vec3_t){ 0.0f, 0.0f, 1.0f }
                             : (bc_vec3_t){ 1.0f, 0.0f, 0.0f }));
    const bc_vec3_t b = bc_vec3_cross(u, a);
    const f32 wide = bot_hull_reach(s->cls) + STATION_ROOM;
    const bc_vec3_t off[5] = { { 0.0f, 0.0f, 0.0f }, bc_vec3_scale(a, wide),
        bc_vec3_scale(a, -wide), bc_vec3_scale(b, wide), bc_vec3_scale(b, -wide) };
    f32 far = look;
    for (int i = 0; i < 5; i++) {
        const bc_vec3_t from = bc_vec3_sub(bc_vec3_add(s->st.pos, off[i]), o->pos);
        const bc_vec3_t to = bc_vec3_add(from, bc_vec3_scale(u, look));
        bc_vec3_t hit;
        const bc_vec3_t p = { bc_vec3_dot(from, right), bc_vec3_dot(from, o->fwd),
                              bc_vec3_dot(from, o->up) };
        const bc_vec3_t q = { bc_vec3_dot(to, right), bc_vec3_dot(to, o->fwd),
                              bc_vec3_dot(to, o->up) };
        if (bc_hull_trace(o->cls, p, q, &hit))
            far = fminf(far, bc_vec3_dist(p, hit));
    }
    return far;
}

static void look_at_station(bot_ship_t *s, const bot_obstacle_t *o, bool was)
{
    /* Right, above, left, below */
    static const f32 sides[][2] = {
        { 1.0f, 0.0f }, { 0.0f, 1.0f }, { -1.0f, 0.0f }, { 0.0f, -1.0f },
    };
    const f32 engines = bot_ship_engines(s);
    if (engines <= 0.0f) return;
    const f32 accel = fmaxf(s->cls->max_accel * engines, 0.05f);
    const bc_vec3_t drift = bc_vec3_add(bc_vec3_scale(s->st.fwd, s->st.speed),
                                        bc_vec3_add(s->push, s->apart));
    const f32 pace = fmaxf(bc_vec3_len(drift), s->cls->max_speed * engines * 0.5f);
    const f32 look = pace * pace / (2.0f * accel) + STATION_STOP + STATION_AHEAD;
    if (bc_vec3_dist(s->st.pos, o->pos) > look + o->cls->radius) return;

    f32 far = hull_ahead(s, o, s->st.fwd, look);
    if (bc_vec3_len(drift) > 0.5f)
        far = fminf(far, hull_ahead(s, o, bc_vec3_normalize(drift), look));
    if (far >= look) return;

    const f32 speed = sqrtf(2.0f * accel * fmaxf(far - STATION_STOP, 0.0f)) / engines;
    if (s->held && s->held_speed <= speed) return;      /* another station is nearer */
    s->held = true;
    s->held_speed = speed;
    if (was && s->held_turn && hull_ahead(s, o, s->held_way, look) >= look) return;

    /* It keeps to the way it chose while that stays clear. Else each side half way
     * round, then square to it, then back past it: the first that is clear, else the
     * one clear the farthest. */
    const bc_vec3_t up = s->st.up, right = bc_vec3_cross(s->st.fwd, up);
    f32 clear = -1.0f;
    for (int turn = 0; turn < 3 && clear < look; turn++) {
        for (int i = 0; i < 4 && clear < look; i++) {
            const bc_vec3_t side = bc_vec3_add(bc_vec3_scale(right, sides[i][0]),
                                               bc_vec3_scale(up, sides[i][1]));
            const bc_vec3_t way = bc_vec3_normalize(bc_vec3_add(
                bc_vec3_scale(s->st.fwd, 1.0f - 0.9f * (f32)turn), side));
            const f32 open = hull_ahead(s, o, way, look);
            if (open > clear) {
                clear = open;
                s->held_way = way;
            }
        }
    }
    s->held_turn = true;
}

void bot_ship_look_out(bot_ship_t *s, const bot_obstacle_t *others, int count)
{
    bool was = s->dodging;
    f32 nearest = 0.0f;
    s->dodging = false;
    const bool was_held = s->held;
    s->held = false;
    if (s->behavior != BOT_ATTACK) return;
    for (int i = 0; i < count; i++) {
        if (others[i].cls && others[i].cls->max_speed <= 0.0f && others[i].cls->hull.known)
            look_at_station(s, &others[i], was_held);
        f32 body;
        bc_vec3_t way = way_to(s, &others[i], &body);
        f32 dist = bc_vec3_len(way);
        if (dist < 0.01f) continue;
        bc_vec3_t vel = bc_vec3_sub(bc_vec3_scale(s->st.fwd, s->st.speed), others[i].vel);
        f32 closing = bc_vec3_dot(vel, way) / dist;
        f32 gap = dist - body - bot_hull_reach(s->cls) -
                  fmaxf(closing, 0.0f) * DODGE_LOOK_SEC;
        f32 least = DODGE_GAP + (was ? DODGE_CLEAR : 0.0f);
        if (gap >= least || (s->dodging && gap >= nearest)) continue;
        s->dodging = true;
        nearest = gap;
        /* Past it rather than back: ships turn slowly. One dead ahead is passed below. */
        bc_vec3_t to = bc_vec3_scale(way, 1.0f / dist);
        bc_vec3_t past = bc_vec3_sub(s->st.fwd,
                                     bc_vec3_scale(to, bc_vec3_dot(s->st.fwd, to)));
        if (bc_vec3_len(past) < 0.1f) past = bc_vec3_scale(s->st.up, -1.0f);
        s->dodge = bc_vec3_normalize(bc_vec3_sub(bc_vec3_normalize(past),
                                                 bc_vec3_scale(to, 0.7f)));
        s->dodge_ahead = bc_vec3_dot(s->st.fwd, to) > 0.5f;
    }
    if (s->dodging != was)
        TEL("bot.dodge", -1, TEL_N("object", s->st.object_id), TEL_N("on", s->dodging),
            TEL_N("gap", nearest));
}

void bot_ship_fly(bot_ship_t *s, const bot_obstacle_t *target, f32 dt)
{
    f32 wanted = 0.0f;
    bc_vec3_t aim = s->st.pos;

    switch (s->behavior) {
    case BOT_IDLE:
        break;
    case BOT_CIRCLE: {
        /* Chase a point a little further round the circle. */
        bc_vec3_t off = bc_vec3_sub(s->st.pos, s->home);
        f32 angle = atan2f(off.y, off.x) + 0.5f;
        aim.x = s->home.x + CIRCLE_RADIUS * cosf(angle);
        aim.y = s->home.y + CIRCLE_RADIUS * sinf(angle);
        aim.z = s->home.z;
        wanted = s->cls->max_speed * 0.5f;
        break;
    }
    case BOT_RAM: {
        if (!target) break;
        aim = target->pos;
        wanted = s->cls->max_speed;
        /* Facing elsewhere: slow enough to turn inside the distance left,
         * or the ship circles its target for ever. */
        bc_vec3_t to = bc_vec3_sub(aim, s->st.pos);
        f32 dist = bc_vec3_len(to);
        if (bc_vec3_dot(to, s->st.fwd) < 0.9f * dist)
            wanted = fminf(wanted, 0.25f * dist * s->cls->max_angular_velocity);
        break;
    }
    case BOT_COME:
    case BOT_ATTACK: {
        if (!target) break;
        aim = target->pos;
        /* Never faster than the ship can still brake from. */
        f32 body;
        bc_vec3_t way = way_to(s, target, &body);
        f32 left = bc_vec3_len(way) - body - bot_hull_reach(s->cls) -
                   (s->behavior == BOT_COME ? COME_GAP : ATTACK_GAP);
        if (left > 0.0f)
            wanted = fminf(s->cls->max_speed, sqrtf(2.0f * s->cls->max_accel * left));
        break;
    }
    }

    bot_ship_steer(s, aim, wanted,
                   wanted > 0.0f || (s->behavior == BOT_ATTACK && target), dt);
}

/* How far off a planet's or a sun's surface a ship means to stay, and how much farther
 * ahead than it needs to turn and to brake it looks for one. */
#define BODY_ROOM  8.0f
#define BODY_AHEAD 15.0f

/* How far along the way u (of length 1) a ship comes within `keep` of what lies `to`
 * from it; -1 if it does not. */
static f32 comes_within(bc_vec3_t to, bc_vec3_t u, f32 keep)
{
    const f32 along = bc_vec3_dot(to, u);
    if (along <= 0.0f) return -1.0f;
    const f32 miss2 = bc_vec3_dot(to, to) - along * along;
    if (miss2 >= keep * keep) return -1.0f;
    return fmaxf(along - sqrtf(keep * keep - miss2), 0.0f);
}

/* The part of v across the way `toward`, of length 1; false if v runs along it. */
static bool across(bc_vec3_t v, bc_vec3_t toward, bc_vec3_t *out)
{
    bc_vec3_t side = bc_vec3_sub(v, bc_vec3_scale(toward, bc_vec3_dot(v, toward)));
    if (bc_vec3_len(side) < 0.1f) return false;
    *out = bc_vec3_normalize(side);
    return true;
}

/* How far along u the ship comes within its room of this body; -1 if it does not, or if
 * it is none that ends a ship. Within its room already, only a way nearer to it counts. */
static f32 body_along(const bot_ship_t *s, const bc_body_t *b, bc_vec3_t u)
{
    if (b->kind == BC_BODY_ASTEROID || !bc_places_meet(b->place, s->st.place)) return -1.0f;
    const bc_vec3_t to = bc_vec3_sub(b->pos, s->st.pos);
    const f32 keep = b->radius + s->cls->radius + BODY_ROOM;
    if (bc_vec3_len(to) < keep) return bc_vec3_dot(to, u) > 0.0f ? 0.0f : -1.0f;
    return comes_within(to, u, keep);
}

/* The nearest body along u within `look`, and how far to it; NULL, and `look`. */
static const bc_body_t *body_ahead(const bot_ship_t *s, bc_vec3_t u, f32 look, f32 *far)
{
    const bc_body_t *found = NULL;
    *far = look;
    for (int i = 0; i < s->world->body_count; i++) {
        const f32 at = body_along(s, &s->world->bodies[i], u);
        if (at >= 0.0f && at < *far) {
            *far = at;
            found = &s->world->bodies[i];
        }
    }
    return found;
}

/* A planet or a sun is the end of a ship that touches it. Where the way the ship heads,
 * drifts or means to turn leads into one that is near enough to matter, the helm goes
 * past its edge instead, on a side clear of the others, and no faster toward any than
 * it can still stop. Anything else is left to the pilot: a body a ship only flies past
 * changes nothing. */
static void round_bodies(const bot_ship_t *s, bc_vec3_t *aim, f32 *wanted, bool *turn)
{
    /* Round the edge, the side first thought of first, then ever farther from it */
    static const f32 sides[][2] = {
        { 1.0f, 0.0f }, { 0.707f, 0.707f }, { 0.707f, -0.707f }, { 0.0f, 1.0f },
        { 0.0f, -1.0f }, { -0.707f, 0.707f }, { -0.707f, -0.707f }, { -1.0f, 0.0f },
    };
    const f32 engines = bot_ship_engines(s);
    if (!s->world || engines <= 0.0f) return;
    const f32 accel = fmaxf(s->cls->max_accel * engines, 0.05f);
    const f32 rate = fmaxf(s->cls->max_angular_velocity * engines, 0.02f);
    const bc_vec3_t drift = bc_vec3_add(bc_vec3_scale(s->st.fwd, s->st.speed),
                                        bc_vec3_add(s->push, s->apart));
    const f32 pace = fmaxf(bc_vec3_len(drift), s->cls->max_speed * engines * 0.5f);
    const f32 look = pace / rate + pace * pace / (2.0f * accel) + BODY_AHEAD;

    bc_vec3_t ways[3] = { s->st.fwd, s->st.fwd, s->st.fwd };
    if (bc_vec3_len(drift) > 0.1f) ways[1] = bc_vec3_normalize(drift);
    if (*turn && bc_vec3_dist(*aim, s->st.pos) > 0.01f)
        ways[2] = bc_vec3_normalize(bc_vec3_sub(*aim, s->st.pos));

    /* The body that is nearest along any of them */
    const bc_body_t *first = NULL;
    f32 nearest = look;
    for (int w = 0; w < 3; w++) {
        f32 far;
        const bc_body_t *b = body_ahead(s, ways[w], look, &far);
        if (b && far < nearest) {
            nearest = far;
            first = b;
        }
    }
    if (!first) return;

    const bc_vec3_t to = bc_vec3_sub(first->pos, s->st.pos);
    const f32 dist = fmaxf(bc_vec3_len(to), 0.01f);
    const f32 keep = first->radius + s->cls->radius + BODY_ROOM;
    const bc_vec3_t toward = bc_vec3_scale(to, 1.0f / dist);
    bc_vec3_t side;
    if (!across(ways[2], toward, &side) && !across(s->st.fwd, toward, &side) &&
        !across(s->st.up, toward, &side))
        side = s->st.up;
    const bc_vec3_t other = bc_vec3_cross(toward, side);

    /* The first side that is clear of every body, else the one clear the farthest */
    bc_vec3_t way = side;
    f32 clear = -1.0f;
    for (size_t i = 0; i < sizeof(sides) / sizeof(sides[0]) && clear < look; i++) {
        const bc_vec3_t edge = bc_vec3_add(bc_vec3_scale(side, sides[i][0]),
                                           bc_vec3_scale(other, sides[i][1]));
        bc_vec3_t round;
        if (dist <= keep) {
            round = bc_vec3_sub(bc_vec3_scale(edge, 0.5f), toward);
        } else {
            /* Along the edge of its room, a little outside it */
            const f32 sine = fminf(keep * 1.05f / dist, 1.0f);
            round = bc_vec3_add(bc_vec3_scale(toward, sqrtf(1.0f - sine * sine)),
                                bc_vec3_scale(edge, sine));
        }
        round = bc_vec3_normalize(round);
        f32 far;
        body_ahead(s, round, look, &far);
        if (far > clear) {
            clear = far;
            way = round;
        }
    }
    *aim = bc_vec3_add(s->st.pos, bc_vec3_scale(way, 100.0f));
    *turn = true;

    f32 ahead;
    if (body_ahead(s, s->st.fwd, look, &ahead))     /* nose on one: it must be able to stop */
        *wanted = fminf(*wanted, sqrtf(2.0f * accel * fmaxf(ahead - 2.0f, 0.0f)) / engines);
    else if (bc_vec3_dot(drift, toward) > 0.1f || dist <= keep)
        *wanted = s->cls->max_speed;          /* drifting or pushed in: pull clear */
}

static bool is_place(bc_vec3_t v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

/* A ship whose place is no number stays so: every step is taken from it, the server
 * drops all it says, and it stands for everyone else until the server takes it. */
static void keep_a_place(bot_ship_t *s, bc_vec3_t was)
{
    if (is_place(s->st.pos) && is_place(s->st.fwd) && is_place(s->st.up) &&
        is_place(s->push) && is_place(s->apart) && is_place(s->spin) &&
        isfinite(s->st.speed))
        return;
    s->st.pos = is_place(was) ? was : is_place(s->sent_abs) ? s->sent_abs : s->home;
    if (!is_place(s->st.fwd) || !is_place(s->st.up)) {
        s->st.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
        s->st.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    }
    s->push = s->apart = s->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    s->st.speed = 0.0f;
    bc_ship_place(&s->st, s->st.pos.x, s->st.pos.y, s->st.pos.z);
}

void bot_ship_drift(bot_ship_t *s, f32 dt)
{
    const bc_vec3_t was = s->st.pos;
    const bc_vec3_t vel = bc_vec3_add(bc_vec3_scale(s->st.fwd, s->st.speed), s->push);
    s->st.pos = bc_vec3_add(s->st.pos, bc_vec3_scale(bc_vec3_add(vel, s->apart), dt));
    s->apart = bc_vec3_scale(s->apart, powf(0.5f, dt));
    /* The others are told a speed along the heading: all of it that can be goes there. */
    s->st.speed = bc_vec3_dot(vel, s->st.fwd);
    s->push = bc_vec3_sub(vel, bc_vec3_scale(s->st.fwd, s->st.speed));
    keep_a_place(s, was);
}

void bot_ship_steer(bot_ship_t *s, bc_vec3_t aim, f32 wanted, bool turn, f32 dt)
{
    const bc_vec3_t was = s->st.pos;
    /* Each tick is steered once: what the systems get of it is settled here. */
    s->st.cloak_requested = s->cloak_on;
    bc_ship_power_own_tick(&s->st, s->cls, dt);
    if (s->dodging) {
        aim = bc_vec3_add(s->st.pos, bc_vec3_scale(s->dodge, 100.0f));
        wanted = s->dodge_ahead ? 0.0f : s->cls->max_speed;
        turn = true;
    }
    if (s->held) {                              /* over dodging: a hull is the end */
        if (s->held_turn) {
            aim = bc_vec3_add(s->st.pos, bc_vec3_scale(s->held_way, 100.0f));
            turn = true;
        }
        wanted = fminf(wanted, s->held_speed);
    } else {
        s->held_turn = false;
    }
    round_bodies(s, &aim, &wanted, &turn);      /* over the rest: a body is the end */
    if (turn && bot_ship_engines(s) > 0.0f) {
        s->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };      /* the helm has it */
        bc_ship_turn_toward(&s->st, s->cls, aim, dt * bot_ship_engines(s));
    }
    approach_speed(s, wanted, dt);
    bc_ship_move_tick(&s->st, 1.0f, dt);

    /* A push is speed the engines did not ask for, and they take it back as they take
     * any other change: at their acceleration, or a drift's slowing without them. */
    s->st.pos = bc_vec3_add(s->st.pos, bc_vec3_scale(bc_vec3_add(s->push, s->apart), dt));
    s->apart = bc_vec3_scale(s->apart, powf(0.5f, dt));
    f32 engines = bot_ship_engines(s);
    f32 step = engine_step(s, engines, dt);
    f32 size = bc_vec3_len(s->push);
    s->push = size > step ? bc_vec3_scale(s->push, (size - step) / size)
                          : (bc_vec3_t){ 0.0f, 0.0f, 0.0f };

    /* The spin of a blow goes on until the helm is used: in the original's runs a rammed
     * ship left alone is still turning half a minute later. */
    size = bc_vec3_len(s->spin);
    if (size > 0.0f) {
        bc_vec3_t by = bc_vec3_scale(s->spin, dt);
        s->st.fwd = bc_vec3_normalize(bc_vec3_turned(s->st.fwd, by));
        s->st.up = bc_vec3_turned(s->st.up, by);
        s->st.up = bc_vec3_normalize(bc_vec3_sub(
            s->st.up, bc_vec3_scale(s->st.fwd, bc_vec3_dot(s->st.up, s->st.fwd))));
    }
    keep_a_place(s, was);
}

typedef enum { APART, BARELY_APART, MEETING } bot_contact_t;

/* Do the two meet, and where, as a direction from this ship? The other's place is a
 * little uncertain: ships that were touching are not taken apart for a small gap. */
static bot_contact_t contact(const bot_ship_t *s, const bot_obstacle_t *other,
                             bool touching, bc_vec3_t *toward, f32 *far)
{
    bc_vec3_t way = bc_vec3_sub(other->pos, s->st.pos);
    f32 dist = bc_vec3_len(way);
    *toward = dist > 0.01f ? bc_vec3_scale(way, 1.0f / dist)
                           : bc_vec3_scale(s->st.up, -1.0f);
    *far = s->cls->radius * (f32)CONTACT_DISTANCE / 255.0f;
    if (!other->cls || !other->cls->hull.known || !s->cls->hull.known) {
        f32 reach = bot_hull_reach(s->cls) + other->radius;
        if (dist <= reach) return MEETING;
        return touching && dist <= reach + CONTACT_SLACK ? BARELY_APART : APART;
    }

    bc_hull_pose_t own = { s->cls, s->st.pos, s->st.fwd, s->st.up };
    bc_hull_pose_t its = { other->cls, other->pos, other->fwd, other->up };
    bc_vec3_t point;
    if (bc_hulls_touch(&own, &its, &point)) {
        bc_vec3_t at = bc_vec3_sub(point, s->st.pos);
        if (bc_vec3_len(at) > 0.01f) {
            *toward = bc_vec3_normalize(at);
            *far = bc_vec3_len(at);
        }
        return MEETING;
    }
    if (!touching) return APART;
    its.pos = bc_vec3_sub(its.pos, bc_vec3_scale(*toward, CONTACT_SLACK));
    return bc_hulls_touch(&own, &its, NULL) ? BARELY_APART : APART;
}

/* A stock client's frame: what one report's push is worth at most. */
#define CONTACT_FRAME_SEC (1.0f / 60.0f)
/* The most one tick eases apart, so that a bot that stood still is not thrown out. */
#define MAX_EASE_SEC      0.1f

bool bot_ship_bump(bot_ship_t *s, const bot_obstacle_t *other, bool *touching,
                   f32 dt, bot_impact_t *hit)
{
    bc_vec3_t apart = bc_vec3_sub(s->st.pos, other->pos);
    f32 dist = bc_vec3_len(apart);
    bc_vec3_t toward;
    f32 far;
    bot_contact_t now = contact(s, other, *touching, &toward, &far);
    if (now == APART) *touching = false;
    if (now != MEETING) return false;

    f32 total = s->cls->mass + other->mass;
    f32 share = total > 0.0f ? 2.0f * other->mass / total : 1.0f;
    bc_vec3_t away = s->st.up, change;
    if (dist > 0.01f) away = bc_vec3_scale(apart, 1.0f / dist);
    else dist = 0.01f;

    f32 told = 1.0f;            /* the part of the change the report speaks of */
    if (*touching) {
        f32 ease = dt < MAX_EASE_SEC ? dt : MAX_EASE_SEC;
        if (ease > CONTACT_FRAME_SEC) told = CONTACT_FRAME_SEC / ease;
        change = bc_vec3_scale(away, (s->cls->radius + other->size) * ease / dist *
                                     0.25f * share);
    } else {
        /* A Galaxy hitting a resting Akira at 7.85 reported 694.55; this gives
         * 693.8. */
        bc_vec3_t vel = bc_vec3_add(bc_vec3_scale(s->st.fwd, s->st.speed),
                                    bc_vec3_add(s->push, s->apart));
        change = bc_vec3_scale(bc_vec3_sub(other->vel, vel), share);
    }
    if (!is_place(change)) return false;    /* the other's figures are no numbers */
    const bool was_touching = *touching;
    /* The blow is the engines' to take back. The easing apart of two ships that still
     * overlap is not: it is smaller than what they take back each tick, and a ship would
     * stay in the other and be ground to pieces. */
    if (*touching) s->apart = bc_vec3_add(s->apart, change);
    else s->push = bc_vec3_add(s->push, change);
    *touching = true;
    /* A push off the middle turns the ship too, as the server's bounce has it. */
    if (s->cls->rotational_inertia > 0.0f)
        s->spin = bc_vec3_add(s->spin, bc_vec3_scale(
            bc_vec3_cross(bc_vec3_scale(toward, far), change),
            s->cls->mass / s->cls->rotational_inertia));
    hit->force = s->cls->mass * bc_vec3_len(change) * told;
    hit->toward = toward;
    hit->reach = far;
    if (!was_touching)          /* one row as they meet, not one each tick of it */
        TEL("bot.bump", -1, TEL_N("object", s->st.object_id), TEL_N("force", hit->force));
    return true;
}

f32 bot_hull_reach(const bc_ship_class_t *cls)
{
    return cls->radius * HULL_PART;
}

int bot_build_collision(const bot_ship_t *s, const bot_impact_t *hit, int points,
                        u8 *buf, int size)
{
    bc_vec3_t right = bc_vec3_cross(s->st.fwd, s->st.up);
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)size);
    bool ok = bc_buf_write_u8(&b, BC_OP_COLLISION_EFFECT) &&
              bc_buf_write_i32(&b, COLLISION_CLASS_ID) &&
              bc_buf_write_i32(&b, COLLISION_EVENT) &&
              bc_buf_write_i32(&b, 0) &&
              bc_buf_write_i32(&b, s->st.object_id) &&
              bc_buf_write_u8(&b, (u8)points);
    /* Two points lie to either side of the line between the ships. */
    bc_vec3_t side = bc_vec3_cross(hit->toward, s->st.up);
    /* The point goes out as a direction and a part of the ship's radius. */
    f32 part = s->cls->radius > 0.0f ? hit->reach / s->cls->radius * 255.0f : 0.0f;
    u8 reach = (u8)fminf(fmaxf(part + 0.5f, 1.0f), 255.0f);
    for (int i = 0; i < points; i++) {
        f32 off = points < 2 ? 0.0f : i == 0 ? 0.3f : -0.3f;
        bc_vec3_t at = bc_vec3_normalize(
            bc_vec3_add(hit->toward, bc_vec3_scale(side, off)));
        i8 x = (i8)(bc_vec3_dot(at, right) * 126.0f);
        i8 y = (i8)(bc_vec3_dot(at, s->st.fwd) * 126.0f);
        i8 z = (i8)(bc_vec3_dot(at, s->st.up) * 126.0f);
        ok = ok && bc_buf_write_u8(&b, (u8)x) && bc_buf_write_u8(&b, (u8)y) &&
             bc_buf_write_u8(&b, (u8)z) && bc_buf_write_u8(&b, reach);
    }
    ok = ok && bc_buf_write_f32(&b, hit->force);
    return ok ? (int)b.pos : -1;
}

/* --- Orders --- */

bool bot_same_word(const char *a, const char *b)
{
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
    return *a == *b;
}

bool bot_parse_behavior(const char *word, bot_behavior_t *out)
{
    static const struct { const char *word; bot_behavior_t behavior; } words[] = {
        { "idle", BOT_IDLE }, { "stop", BOT_IDLE }, { "circle", BOT_CIRCLE },
        { "ram", BOT_RAM }, { "come", BOT_COME }, { "attack", BOT_ATTACK },
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (bot_same_word(word, words[i].word)) {
            *out = words[i].behavior;
            return true;
        }
    }
    return false;
}

bool bot_parse_weapons(const char *word, int *out)
{
    /* "all" stays without the pulses: recorded scenes are flown with it. */
    static const struct { const char *word; int weapons; } words[] = {
        { "all", BOT_PHASERS | BOT_TORPEDOES },
        { "full", BOT_PHASERS | BOT_TORPEDOES | BOT_PULSES },
        { "phasers", BOT_PHASERS }, { "torpedoes", BOT_TORPEDOES }, { "none", 0 },
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (bot_same_word(word, words[i].word)) {
            *out = words[i].weapons;
            return true;
        }
    }
    return false;
}

bool bot_parse_order(const char *text, const char *own_name, bot_behavior_t *behavior,
                     char whom[34])
{
    char word[32], arg[32];         /* whom: the longest name a server gives */
    whom[0] = '\0';
    /* What follows the order is a player's name, which may have spaces in it. */
    int words;
    /* A name of several words, as "Captain Arden", stands whole before its order. */
    const size_t named = strlen(own_name);
    char start[34] = "";
    if (named < sizeof(start)) strncpy(start, text, named);
    if (named && named < sizeof(start) && bot_same_word(start, own_name) &&
        text[named] == ' ' && sscanf(text + named, "%31s %33[^\r\n]", arg, whom) >= 1) {
        words = 2;
    } else {
        words = sscanf(text, "%31s %31s %33[^\r\n]", word, arg, whom);
        if (words < 1 || (words > 1 && !bot_same_word(word, own_name))) return false;
    }
    for (size_t end = strlen(whom); end > 0 && isspace((unsigned char)whom[end - 1]); )
        whom[--end] = '\0';
    return bot_parse_behavior(words > 1 ? arg : word, behavior);
}

/* --- Weapons --- */

/* The system aimed at, a pod or nacelle too; else the hull. NULL if there is neither. */
static const bc_subsystem_def_t *aimed_part(const bc_ship_class_t *cls, int sub)
{
    const bc_subsystem_def_t *part = sub >= 0 ? bc_ship_own_part(cls, sub) : NULL;
    int hull = bc_ship_hull_index(cls);
    return part ? part : hull >= 0 ? &cls->subsystems[hull] : NULL;
}

/* The middle of a ship's hull, which is what a client aims at, as packed on the
 * wire. */
static bc_hull_point_t hull_aim(const bc_ship_class_t *cls, int sub)
{
    bc_hull_point_t aim = { 0, 0, 0, 0 };
    const bc_subsystem_def_t *part = aimed_part(cls, sub);
    if (!part || cls->radius <= 0.0f) return aim;
    bc_vec3_t at = part->position;
    f32 len = bc_vec3_len(at);
    if (len < 1e-3f) return aim;
    aim.dir_x = (i8)(at.x / len * 127.0f);
    aim.dir_y = (i8)(at.y / len * 127.0f);
    aim.dir_z = (i8)(at.z / len * 127.0f);
    aim.distance = (u8)(fminf(len / cls->radius, 1.0f) * 255.0f);
    return aim;
}

/* Object id of the group the ship's phasers belong to, or -1. */
static i32 phaser_group(const bot_ship_t *s)
{
    for (int i = 0; i < s->cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &s->cls->subsystems[i];
        if (strcmp(ss->type, "phaser") == 0 && ss->parent_idx >= 0 &&
            ss->parent_idx < BC_MAX_SUBSYSTEMS)
            return s->st.subsys_obj_id[ss->parent_idx];
    }
    return -1;
}

/* A client's StartFiring, or its StopFiring without a target. */
static void emit_firing(i32 group, const bot_target_t *target, int sub,
                        bot_emit_fn emit, void *ctx)
{
    u8 msg[32];
    bc_buffer_t b;
    bc_buf_init(&b, msg, sizeof(msg));
    bool ok = bc_buf_write_u8(&b, target ? 0x07 : 0x08) &&
              bc_buf_write_i32(&b, target ? 0x00008128 : 0x00000101) &&
              bc_buf_write_i32(&b, target ? 0x008000D8 : 0x008000DA) &&
              bc_buf_write_i32(&b, 0) && bc_buf_write_i32(&b, group);
    if (target) {
        bc_hull_point_t aim = hull_aim(target->cls, sub);
        ok = ok && bc_buf_write_i32(&b, target->object_id) &&
             bc_buf_write_u8(&b, (u8)aim.dir_x) &&
             bc_buf_write_u8(&b, (u8)aim.dir_y) &&
             bc_buf_write_u8(&b, (u8)aim.dir_z) &&
             bc_buf_write_u8(&b, aim.distance);
    }
    if (ok) emit(ctx, msg, (int)b.pos);
}

/* How far off the target is for opening fire. A station is come up to by its hull
 * (way_to), so its range is to the hull too: by its middle, a ship at rest beside it
 * may never be near enough. Whether a shot arrives is the weapon's own range and arc. */
static f32 range_to(const bot_ship_t *s, const bot_target_t *target)
{
    bool station_found = target->cls && target->cls->max_speed <= 0.0f && s->near_known &&
                         bc_vec3_dist(s->near_station, target->pos) <= 0.0f;
    return bc_vec3_dist(s->st.pos, station_found ? s->near_point : target->pos);
}

static void fire_phasers(bot_ship_t *s, const bot_target_t *target, f32 dt,
                         bot_emit_fn emit, void *ctx)
{
    static bc_ship_state_t at;       /* only its place and attitude are looked at */
    i32 group = phaser_group(s);
    if (group < 0) return;
    if (s->holding && (!target || s->st.phaser_target_id != target->object_id)) {
        emit_firing(group, NULL, -1, emit, ctx);
        bc_combat_phaser_release(&s->st, NULL, NULL, NULL);
        s->holding = false;
        TEL("bot.fire", -1, TEL_N("object", s->st.object_id), TEL_DATA("weapon", "phasers_off"));
    }
    if (!target) return;

    at.pos = target->pos;
    at.fwd = target->fwd;
    at.up = target->up;
    int hull = target->cls ? bc_ship_hull_index(target->cls) : -1;
    s->st.phaser_aim = hull >= 0 ? target->cls->subsystems[hull].position
                                 : (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    bool lit = false;
    if (s->holding || range_to(s, target) < s->phaser_range) {
        bc_combat_phaser_hold_tick(&s->st, s->cls, &at, dt, NULL);
        lit = bc_combat_phasers_ready(&s->st, s->cls, &at);
    }
    if (lit && !s->holding) {
        emit_firing(group, target, s->aim_sub, emit, ctx);
        emit_firing(group, target, s->aim_sub, emit, ctx);
        s->st.phaser_target_id = target->object_id;
        s->holding = true;
        s->dry_sec = 0.0f;
        s->phasers_held++;
        TEL("bot.fire", -1, TEL_N("object", s->st.object_id), TEL_DATA("weapon", "phasers_on"),
            TEL_N("target", target->object_id));
    } else if (s->holding && (lit ? (s->dry_sec = 0.0f) > 0.0f
                                  : (s->dry_sec += dt) >= s->trigger_sec)) {
        emit_firing(group, NULL, -1, emit, ctx);
        bc_combat_phaser_release(&s->st, NULL, NULL, NULL);
        s->holding = false;
        TEL("bot.fire", -1, TEL_N("object", s->st.object_id), TEL_DATA("weapon", "phasers_off"));
    }
}

/* A world direction in the ship's own frame: right, forward, up. */
static bc_vec3_t in_ship(const bc_ship_state_t *st, bc_vec3_t v)
{
    return (bc_vec3_t){ bc_vec3_dot(v, bc_vec3_cross(st->fwd, st->up)),
                        bc_vec3_dot(v, st->fwd), bc_vec3_dot(v, st->up) };
}

static bc_vec3_t own_velocity(const bot_ship_t *s)
{
    return bc_vec3_add(bc_vec3_scale(s->st.fwd, s->st.speed),
                       bc_vec3_add(s->push, s->apart));
}

/* The point of a target that is aimed at, where it is now: the chosen subsystem,
 * else the hull. */
static bc_vec3_t aim_point(const bot_target_t *target, int sub)
{
    const bc_ship_class_t *cls = target->cls;
    const bc_subsystem_def_t *part = aimed_part(cls, sub);
    if (!part) return target->pos;
    bc_vec3_t at = part->position;
    bc_vec3_t right = bc_vec3_cross(target->fwd, target->up);
    bc_vec3_t world = bc_vec3_add(target->pos, bc_vec3_scale(right, at.x));
    world = bc_vec3_add(world, bc_vec3_scale(target->fwd, at.y));
    return bc_vec3_add(world, bc_vec3_scale(target->up, at.z));
}

/* Is a point, seen from a weapon (in the ship's frame), in front of it and within
 * the angles sideways and up or down of the way it faces? */
static bool in_arc(bc_vec3_t off, bc_vec3_t forward, bc_vec3_t right, bc_vec3_t up,
                   const f32 width[2], const f32 height[2])
{
    f32 ahead = bc_vec3_dot(off, forward);
    if (ahead <= 0.0f) return false;
    f32 side = atan2f(bc_vec3_dot(off, right), ahead);
    f32 above = atan2f(bc_vec3_dot(off, up), ahead);
    return side >= width[0] && side <= width[1] &&
           above >= height[0] && above <= height[1];
}

/* The way a tube faces, in the ship's frame. */
static bc_vec3_t tube_out(const bc_subsystem_def_t *tube)
{
    bc_vec3_t out = { 0.0f, 1.0f, 0.0f };
    if (bc_vec3_len(tube->direction) > 0.5f) out = bc_vec3_normalize(tube->direction);
    return out;
}

/* Is the point aimed at, where it is now, ahead of the tube and within its arc,
 * sideways and up or down each by itself? A tube does not ask where the target
 * will be: the torpedo steers there.
 *
 * Tried and left out: also holding a shot that a tube could only launch more than
 * 30 degrees off the target. Four-bot fights, 48 a side: hits per torpedo 0.469 to
 * 0.485 (p=0.43), hits a fight 22.9 both. 96 mixed fights: 0.412 to 0.433 (p=0.19),
 * 7 % fewer fired. */
static bool tube_bears(const bot_ship_t *s, const bc_subsystem_def_t *tube,
                       bc_vec3_t point)
{
    static const f32 arc[2] = { -TUBE_ARC, TUBE_ARC };
    bc_vec3_t forward = tube_out(tube), right = tube->right;
    if (bc_vec3_len(right) < 0.5f) {
        right = bc_vec3_cross(forward, (bc_vec3_t){ 0.0f, 0.0f, 1.0f });
        if (bc_vec3_len(right) < 0.5f) right = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
        right = bc_vec3_normalize(right);
    }
    bc_vec3_t from = bc_combat_ship_to_world(&s->st, tube->damage_point);
    return in_arc(in_ship(&s->st, bc_vec3_sub(point, from)), forward, right,
                  bc_vec3_cross(right, forward), arc, arc);
}

bool bot_ship_volley_ready(const bot_ship_t *s)
{
    int tubes = 0, ready = 0;
    int at[BC_MAX_TORPEDO_TUBES];
    tubes = tubes_of(s->cls, at);
    for (int k = 0; k < tubes; k++) ready += tube_loaded(s, k) ? 1 : 0;
    /* Half of them bear at most, ahead or astern. */
    int need = tubes > 2 ? tubes / 2 : tubes;
    /* The last ones go as they are: with none outside the tubes, no more will load. */
    int left = s->store[s->st.torpedo_type], in_tubes = 0;
    for (int i = 0; i < BC_MAX_TORPEDO_TUBES; i++) in_tubes += s->tube[i].ready;
    if (left >= 0 && left <= in_tubes && ready > 0) return true;
    return tubes > 0 && ready >= (s->volley && s->volley < need ? s->volley : need);
}

/* The game's own pilot starts its torpedoes only with the point aimed at, carried
 * on for the time a torpedo takes from the ship to the target, within 10 degrees
 * of the way some tube faces, seen from the ship (AI/Preprocessors.py,
 * CheckGoodShot). Each tube still asks for itself, see tube_bears(). */
static bool pilot_would_fire(const bot_ship_t *s, const bot_target_t *target)
{
    f32 speed = s->torpedo->launch_speed;
    if (speed <= 0.0f) return true;
    f32 sec = bc_vec3_dist(s->st.pos, target->pos) / speed;
    bc_vec3_t at = bc_vec3_add(aim_point(target, s->aim_sub),
                               bc_vec3_scale(target->vel, sec));
    bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(at, s->st.pos));
    int tube[BC_MAX_TORPEDO_TUBES];
    int n = tubes_of(s->cls, tube);
    for (int k = 0; k < n; k++) {
        bc_vec3_t out = bc_vec3_sub(
            bc_combat_ship_to_world(&s->st, tube_out(&s->cls->subsystems[tube[k]])),
            s->st.pos);
        if (bc_vec3_dot(way, bc_vec3_normalize(out)) >= PILOT_COS) return true;
    }
    return false;
}

static void fire_torpedo(bot_ship_t *s, const bot_target_t *target,
                         bot_emit_fn emit, void *ctx)
{
    if (!s->torpedo || range_to(s, target) > s->torpedo_range)
        return;
    if (s->pilot_gate && !pilot_would_fire(s, target)) {
        s->in_volley = false;
        return;
    }
    /* Wait until enough can go at once. */
    if (s->volley && !s->in_volley && !bot_ship_volley_ready(s)) return;
    int at[BC_MAX_TORPEDO_TUBES];
    int n = tubes_of(s->cls, at);
    bool waiting = false;
    /* From the tube after the one that fired last. */
    for (int tried = 0; tried < n; tried++) {
        int tube = (s->tube_last + 1 + tried) % n, i = at[tube];
        const bc_subsystem_def_t *ss = &s->cls->subsystems[i];
        bot_tube_t *t = &s->tube[tube];
        if (!tube_loaded(s, tube) || !tube_bears(s, ss, aim_point(target, s->aim_sub)))
            continue;
        if (s->weapon_time - s->torpedo_fired < TUBE_GAP_SEC ||
            s->weapon_time - t->fired < ss->immediate_delay) {
            waiting = true;
            continue;
        }

        /* It leaves along the tube at the ship's velocity plus its launch speed,
         * and the message says which way that is. */
        bc_vec3_t out = bc_vec3_sub(bc_combat_ship_to_world(&s->st, tube_out(ss)),
                                    s->st.pos);
        bc_vec3_t dir = bc_vec3_normalize(bc_vec3_add(
            bc_vec3_scale(out, s->torpedo->launch_speed), own_velocity(s)));

        u8 msg[32];
        i32 tube_id = s->st.subsys_obj_id[i];
        int len = bc_build_torpedo_fire(msg, sizeof(msg), tube_id,
                                        (u8)(s->st.owner_slot + 2),
                                        dir.x, dir.y, dir.z, true,
                                        target->object_id,
                                        hull_aim(target->cls, s->aim_sub));
        if (len > 0) emit(ctx, msg, len);
        t->ready--;
        t->fired = s->torpedo_fired = s->weapon_time;
        if (s->store[s->st.torpedo_type] > 0) s->store[s->st.torpedo_type]--;
        for (int place = 0; place < tube_holds(ss); place++) {
            if (t->reload[place] >= 0.0f) continue;     /* 0: just begun */
            t->reload[place] = 0.0f;
            break;
        }
        s->tube_last = tube;
        s->in_volley = true;
        s->torpedoes_fired++;
        TEL("bot.fire", -1, TEL_N("object", s->st.object_id), TEL_DATA("weapon", "torpedo"),
            TEL_N("target", target->object_id), TEL_N("tube", tube),
            TEL_N("left", s->store[s->st.torpedo_type]));
        return;
    }
    if (!waiting) s->in_volley = false;
}

/* Can a bolt of this cannon still arrive, and which way is it to be sent? It
 * closes at its launch speed plus both ships' speeds towards each other, and has
 * to get there within its life. The arcs are asked about the place the target
 * will be, less what the ship's own motion adds to the bolt, from the cannon. */
static bool cannon_reaches(const bot_ship_t *s, const bc_subsystem_def_t *ss,
                           const bot_target_t *target, bc_vec3_t *dir)
{
    bc_vec3_t from = bc_combat_ship_to_world(&s->st, ss->damage_point);
    bc_vec3_t at = aim_point(target, s->aim_sub);
    bc_vec3_t to = bc_vec3_sub(at, from), vel = own_velocity(s);
    f32 dist = bc_vec3_len(to);
    if (dist <= 0.0f) return false;
    f32 closing = s->pulse_speed + bc_vec3_dot(bc_vec3_sub(vel, target->vel), to) / dist;
    f32 life = s->pulse_lifetime > 0.0f ? s->pulse_lifetime : PULSE_LIFETIME;
    if (closing <= 0.0f || dist / closing > life) return false;
    bc_vec3_t lead = bc_vec3_add(at, bc_vec3_scale(bc_vec3_sub(target->vel, vel),
                                                   dist / closing));
    bc_vec3_t off = bc_vec3_sub(lead, from);
    if (bc_vec3_len(off) > 30.0f * closing) return false;

    bc_vec3_t forward = { 0.0f, 1.0f, 0.0f }, up = { 0.0f, 0.0f, 1.0f };
    if (bc_vec3_len(ss->forward) > 0.5f) forward = ss->forward;
    if (bc_vec3_len(ss->up) > 0.5f) up = ss->up;
    if (!in_arc(in_ship(&s->st, off), forward, bc_vec3_cross(forward, up), up,
                ss->arc_width, ss->arc_height))
        return false;
    *dir = bc_vec3_normalize(off);
    return true;
}

/* At a weapon update every cannon that is charged, bears and has had its
 * cooldown fires a bolt at where the target will be; a single-fire group only the
 * first such, looking from the one that fired last. A shot takes discharge_rate
 * off the charge; no stock run has measured that, and the server allows four a
 * second. */
static void fire_pulses(bot_ship_t *s, const bot_target_t *target,
                        bot_emit_fn emit, void *ctx)
{
    int cannon[BC_MAX_PHASER_BANKS], banks[BC_MAX_PHASER_BANKS], count = 0, bank = -1;
    for (int i = 0; i < s->cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &s->cls->subsystems[i];
        bool pulse = strcmp(ss->type, "pulse_weapon") == 0;
        if (!pulse && strcmp(ss->type, "phaser") != 0) continue;
        if (++bank >= BC_MAX_PHASER_BANKS) break;
        if (!pulse) continue;
        cannon[count] = i;
        banks[count++] = bank;
    }
    if (!target || s->pulse_speed <= 0.0f || count == 0) return;

    int from = s->cls->pulses_single ? (s->pulse_last < 0 ? 0 : s->pulse_last)
                                     : s->pulse_last + 1;
    for (int n = 0; n < count; n++) {
        int k = (from + n) % count, i = cannon[k];
        const bc_subsystem_def_t *ss = &s->cls->subsystems[i];
        bank = banks[k];
        if (s->pulse_fired[i] + ss->cooldown_time > s->weapon_time ||
            !bc_combat_can_fire_phaser(&s->st, s->cls, bank))
            continue;
        bc_vec3_t dir;
        if (!cannon_reaches(s, ss, target, &dir)) continue;
        u8 msg[32];
        int len = bc_build_pulse_fire(msg, sizeof(msg), s->st.subsys_obj_id[i],
                                      (u8)(s->st.owner_slot + 2), dir.x, dir.y, dir.z,
                                      true, target->object_id);
        if (len > 9) msg[9] |= 0x01;    /* with its sound, as a stock client does */
        if (len > 0) emit(ctx, msg, len);
        s->st.phaser_charge[bank] = fmaxf(0.0f, s->st.phaser_charge[bank] -
                                                ss->discharge_rate);
        s->pulse_fired[i] = s->weapon_time;
        s->pulse_last = k;
        TEL("bot.fire", -1, TEL_N("object", s->st.object_id), TEL_DATA("weapon", "pulse"),
            TEL_N("target", target->object_id), TEL_N("tube", k));
        if (s->cls->pulses_single) break;
    }
}

void bot_ship_fire(bot_ship_t *s, const bot_target_t *target, f32 dt,
                   bot_emit_fn emit, void *ctx)
{
    bc_combat_charge_own_tick(&s->st, s->cls, 1.0f, dt);
    if (target && (target->cloaked || !target->cls)) target = NULL;

    fire_phasers(s, (s->weapons & BOT_PHASERS) ? target : NULL, dt, emit, ctx);
    s->weapon_due += dt;
    if (s->weapon_due < WEAPON_UPDATE_SEC) return;
    f32 step = s->weapon_due - fmodf(s->weapon_due, WEAPON_UPDATE_SEC);
    s->weapon_due -= step;
    s->weapon_time += step;
    fire_pulses(s, (s->weapons & BOT_PULSES) ? target : NULL, emit, ctx);
    if (target && (s->weapons & BOT_TORPEDOES)) fire_torpedo(s, target, emit, ctx);
    reload_tubes(s, step);
}

void bot_cloak_told(bot_cloak_t *c, i32 id, int bit, u32 now_ms)
{
    if (c->id != id) {
        c->id = id;
        c->since_ms = 0;
    } else if (bit == 1 && c->bit == 0) {
        c->since_ms = now_ms ? now_ms : 1;      /* seen going up */
    } else if (bit != 1) {
        c->since_ms = 0;
    }
    c->bit = bit;
}

bool bot_fully_cloaked(const bot_cloak_t *c, u32 now_ms, f32 cloak_time)
{
    if (c->bit != 1) return false;
    if (cloak_time <= 0.0f) cloak_time = BC_CLOAK_TRANSITION_TIME;
    return c->since_ms == 0 || (f32)(now_ms - c->since_ms) >= cloak_time * 1000.0f;
}

bool bot_health_layout(const bc_ship_class_t *cls, char *out, size_t size)
{
    static const char LETTER[] = { [BC_SS_FORMAT_BASE] = 'B', [BC_SS_FORMAT_POWERED] = 'P',
                                   [BC_SS_FORMAT_POWER] = 'R', [BC_SS_FORMAT_SHIELD] = 'S' };
    if (!cls || cls->ser_list.count <= 0 || (size_t)cls->ser_list.count * 2 >= size)
        return false;
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *entry = &cls->ser_list.entries[i];
        *out++ = LETTER[entry->format];
        *out++ = (char)('0' + entry->child_count);
    }
    *out = '\0';
    return true;
}
