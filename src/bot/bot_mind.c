#include "bot/bot_mind.h"

#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/ship_power.h"
#include "openbc/telemetry.h"
#include "openbc/tractor.h"

#include <math.h>
#include <string.h>

#define MOVE_AT_LEAST 1.05f   /* seconds */
#define CHOICE_SEC       12.0f   /* between two things of choice, on average */
#define THREAT_SEC       4.0f
#define BREAK_HULL       0.35f   /* of the most careful; a hothead never does */
#define HOTHEAD          0.7f
#define BREAK_AGAIN_SEC  90.0f
#define RAM_HULL         0.12f
#define WEAK_SHIELD      0.2f
#define GOOD_SHIELD      0.6f
#define TRACTOR_RANGE    40.0f
/* Real players fight at range: a quarter of the time under 58, half under 83, a
 * quarter over 130. */
/* A player keeps the trigger down a while after the last bank stops bearing. */
#define TRIGGER_SEC      7.0f
#define PHASER_RANGE_MOST 240.0f
#define TORPEDO_REACH_LEAST 100.0f
#define TORPEDO_REACH_MOST  260.0f
#define CROWD_RANGE      57.0f   /* 10 km */
#define HARD_HIT         0.3f    /* of one shield's worth, lost at once */

static u32 next(bot_mind_t *m)
{
    u32 x = m->chance;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return m->chance = x;
}

int bot_mind_roll(bot_mind_t *m, int n)
{
    return n > 1 ? (int)(next(m) % (u32)n) : 0;
}

/* Between low and high. */
static f32 some(bot_mind_t *m, f32 low, f32 high)
{
    return low + (high - low) * (f32)(next(m) % 1000u) / 999.0f;
}

void bot_mind_init(bot_mind_t *m, u32 seed, f32 rate)
{
    memset(m, 0, sizeof(*m));
    m->chance = seed * 2654435761u + 1u;
    if (m->chance == 0) m->chance = 1;
    m->rate = rate;
    m->daring = some(m, 0.0f, 1.0f);
    m->style = bot_mind_roll(m, 2);
    bot_mind_new_ship(m);
}

void bot_mind_new_ship(bot_mind_t *m)
{
    m->move = MOVE_RUN;
    m->move_sec = 0.0f;
    m->choice_sec = some(m, 1.0f, CHOICE_SEC);
    m->threat_sec = m->broke_off_sec = m->tractor_sec = m->shields_off_sec = 0.0f;
    m->target_id = 0;
    m->look_sec = 0.0f;
    m->range = 70.0f;
    m->close = some(m, 0.0f, 1.0f);
    m->away = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    m->powered = false;
    m->pace = 0.5f;
    m->shields_were = 6.0f;
    memset(m->known, 0, sizeof(m->known));
    m->known_next = 0;
}

void bot_mind_threat(bot_mind_t *m, bc_vec3_t from)
{
    /* The careful dodge more salvoes; the rest are taken on the shields. */
    if (m->threat_sec > 0.0f || some(m, 0.0f, 1.0f) > 0.5f * (1.0f - m->daring)) return;
    m->threat_sec = THREAT_SEC;
    m->threat = from;
}

void bot_mind_tell(const bot_mind_t *m, int slot, const char *who, int before)
{
    if (m->move_count > before)
        TEL("bot.move", slot, TEL_WHO("bot", who), TEL_N("move", m->move),
            TEL_S("name", bot_move_name(m->move)), TEL_N("seconds", m->move_sec));
}

const char *bot_move_name(bot_move_t move)
{
    static const char *const names[] = {
        "attack run", "pass", "sweep", "evade", "shield away", "break off", "ambush",
        "ram", "hold", "open out",
    };
    return move <= MOVE_OPEN ? names[move] : "?";
}

/* --- Systems --- */

/* The first subsystem of a type, or -1. */
static int part_of(const bc_ship_class_t *cls, const char *type)
{
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].type, type) == 0) return i;
    return -1;
}

/* The object id of the group a weapon of this type belongs to, or -1. */
static i32 group_id(const bot_ship_t *s, const char *type)
{
    int i = part_of(s->cls, type);
    int parent = i >= 0 ? s->cls->subsystems[i].parent_idx : -1;
    return parent >= 0 && parent < BC_MAX_SUBSYSTEMS ? s->st.subsys_obj_id[parent] : -1;
}

static void emit_switch(i32 id, bool on, bot_emit_fn emit, void *ctx)
{
    u8 msg[32];
    int len = id > 0 ? bc_build_system_switch(msg, sizeof(msg), id, on) : -1;
    if (len > 0) emit(ctx, msg, len);
}

/* The event messages of a client's menus: class, event, source, destination, then
 * one byte or another object. */
static void emit_event(u8 opcode, u32 kind, u32 event, i32 source, i32 dest,
                       i32 extra, bool byte, bot_emit_fn emit, void *ctx)
{
    u8 msg[32];
    bc_buffer_t b;
    bc_buf_init(&b, msg, sizeof(msg));
    bool ok = bc_buf_write_u8(&b, opcode) && bc_buf_write_i32(&b, (i32)kind) &&
              bc_buf_write_i32(&b, (i32)event) && bc_buf_write_i32(&b, source) &&
              bc_buf_write_i32(&b, dest) &&
              (byte ? bc_buf_write_u8(&b, (u8)extra) : bc_buf_write_i32(&b, extra));
    if (ok) emit(ctx, msg, (int)b.pos);
}

/* The sliders, each between low and high percent. */
static void set_power(bot_mind_t *m, bot_ship_t *s, int weapons, int engines,
                      int shields, bot_emit_fn emit, void *ctx)
{
    u8 pairs[2 * BC_SS_MAX_ENTRIES], msg[128];
    int len = 0;
    for (int i = 0; i < s->cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &s->cls->ser_list.entries[i];
        if (e->format != BC_SS_FORMAT_POWERED && e->format != BC_SS_FORMAT_SHIELD)
            continue;
        const char *type = e->hp_index >= 0 && e->hp_index < s->cls->subsystem_count
                         ? s->cls->subsystems[e->hp_index].type : "";
        /* A player's sensors have a slider of their own, and are left alone. */
        if (strcmp(type, "sensor") == 0) continue;
        int want = e->format == BC_SS_FORMAT_SHIELD ? shields
                 : strstr(type, "engine") ? engines : weapons;
        want += bot_mind_roll(m, 11) - 5;
        if (want > 125) want = 125;
        bc_ship_set_power(&s->st, s->cls, i, (u8)want);
        pairs[len++] = (u8)i;
        pairs[len++] = (u8)((want * 255 + 124) / 125);
    }
    int n = bc_build_state_update(msg, sizeof(msg), s->st.object_id, 0.0f,
                                  BC_DIRTY_POWER, pairs, len);
    if (n > 0) emit(ctx, msg, n);
}

static void set_cloak(bot_ship_t *s, bool on)
{
    if (!s->cls->can_cloak || s->cloak_on == on) return;
    if (on && !bc_cloak_start(&s->st, s->cls)) return;
    if (!on) bc_cloak_stop(&s->st);
    s->cloak_on = on;
}

/* One thing of choice: what a player does now and then in the middle of a fight. */
static void choose(bot_mind_t *m, bot_ship_t *s, const bot_contact_t *target,
                   bot_emit_fn emit, void *ctx)
{
    switch (bot_mind_roll(m, 8)) {
    case 0:                                 /* somebody else */
        if (!m->finishes) m->target_id = 0;
        break;
    case 1:                                 /* another part of the target */
        s->aim_sub = -1;
        if (target && bot_mind_roll(m, 4)) {
            const bc_ship_class_t *cls = target->ship.cls;
            int i = bot_mind_roll(m, cls->subsystem_count);
            if (cls->subsystems[i].is_targetable) s->aim_sub = i;
        }
        break;
    case 2: {                               /* power to weapons, engines or shields */
        int which = bot_mind_roll(m, 3);
        set_power(m, s, which == 0 ? 125 : 100, which == 1 ? 125 : 100,
                  which == 2 ? 125 : 100, emit, ctx);
        break;
    }
    case 3: {                               /* phasers high, medium or low */
        i32 id = group_id(s, "phaser");
        if (id > 0) {
            s->st.phaser_level = (u8)(bot_mind_roll(m, 4) ? 2 : bot_mind_roll(m, 2));
            emit_event(BC_OP_SET_PHASER_LEVEL, 0x105, 0x008000E0, 0, id,
                       s->st.phaser_level, true, emit, ctx);
        }
        break;
    }
    case 4: {                               /* the other torpedoes */
        i32 id = group_id(s, "torpedo_tube");
        int kind = bot_ship_next_kind(s);
        if (id > 0 && kind >= 0) {
            u8 slot = (u8)kind;
            bot_ship_load_kind(s, kind);
            emit_event(BC_OP_TORP_TYPE_CHANGE, 0x105, 0x008000FE, id, id, slot, true,
                       emit, ctx);
        }
        break;
    }
    case 5: {                               /* the worst damaged system first */
        int repair = part_of(s->cls, "repair"), worst = -1;
        f32 least = 0.99f;
        for (int i = 0; i < s->cls->subsystem_count; i++) {
            const bc_subsystem_def_t *ss = &s->cls->subsystems[i];
            if (ss->max_condition <= 0.0f || s->st.subsystem_hp[i] <= 0.0f) continue;
            f32 part = s->st.subsystem_hp[i] / ss->max_condition;
            if (part < least) { least = part; worst = i; }
        }
        if (repair >= 0 && worst >= 0)
            emit_event(BC_OP_REPAIR_PRIORITY, 0x10C, 0x00800076, 0,
                       s->st.subsys_obj_id[repair], s->st.subsys_obj_id[worst], false,
                       emit, ctx);
        break;
    }
    case 6:                                 /* the tractor beam */
        if (target && s->cls->has_tractor && m->tractor_sec <= 0.0f &&
            bc_vec3_dist(s->st.pos, target->ship.pos) < TRACTOR_RANGE) {
            i32 id = bc_tractor_system_id(&s->st, s->cls);
            u8 msg[32];
            int len = bc_build_start_firing(msg, sizeof(msg), id, target->ship.object_id);
            if (id > 0 && len > 0 && !s->cloak_on) {
                emit(ctx, msg, len);
                m->tractor_sec = some(m, 3.0f, 9.0f);
            }
        }
        break;
    default: {                              /* shields down for a moment */
        int i = part_of(s->cls, "shield");
        if (i >= 0 && m->shields_off_sec <= 0.0f && bot_mind_roll(m, 3) == 0) {
            emit_switch(s->st.subsys_obj_id[i], false, emit, ctx);
            m->shields_off_sec = some(m, 1.0f, 3.0f);
        }
        break;
    }
    }
}

static void let_go(bot_mind_t *m, bot_ship_t *s, f32 dt, bot_emit_fn emit, void *ctx)
{
    if (m->tractor_sec > 0.0f && (m->tractor_sec -= dt) <= 0.0f) {
        u8 msg[32];
        i32 id = bc_tractor_system_id(&s->st, s->cls);
        int len = id > 0 ? bc_build_stop_firing(msg, sizeof(msg), id) : -1;
        if (len > 0) emit(ctx, msg, len);
    }
    if (m->shields_off_sec > 0.0f && (m->shields_off_sec -= dt) <= 0.0f) {
        int i = part_of(s->cls, "shield");
        /* Not while cloaked: the switch would be refused. */
        if (s->cloak_on) m->shields_off_sec = dt;
        else if (i >= 0) emit_switch(s->st.subsys_obj_id[i], true, emit, ctx);
    }
}

/* --- Flying --- */

/* A direction at right angles to `way`, by the dice. */
static bc_vec3_t across(bot_mind_t *m, bc_vec3_t way)
{
    bc_vec3_t any = { some(m, -1.0f, 1.0f), some(m, -1.0f, 1.0f), some(m, -0.6f, 0.6f) };
    bc_vec3_t side = bc_vec3_cross(way, any);
    if (bc_vec3_len(side) < 0.05f) side = bc_vec3_cross(way, (bc_vec3_t){ 0, 0, 1 });
    return bc_vec3_normalize(side);
}

/* The shield that faces a ship lying in direction `to`. */
static int facing(const bot_ship_t *s, bc_vec3_t to)
{
    return bc_combat_shield_facing(&s->st, to);
}

static int strongest(const f32 shields[6])
{
    int best = 0;
    for (int f = 1; f < 6; f++)
        if (shields[f] > shields[best]) best = f;
    return best;
}

/* Turn about the line of flight until the ship's `up` is as near `want` as it gets. */
static void roll_toward(bot_ship_t *s, bc_vec3_t want, f32 dt)
{
    bc_vec3_t fwd = s->st.fwd, up = s->st.up;
    want = bc_vec3_sub(want, bc_vec3_scale(fwd, bc_vec3_dot(want, fwd)));
    if (bc_vec3_len(want) < 0.05f) return;
    want = bc_vec3_normalize(want);
    f32 angle = atan2f(bc_vec3_dot(bc_vec3_cross(up, want), fwd), bc_vec3_dot(up, want));
    f32 most = s->cls->max_angular_velocity * bot_ship_engines(s) * dt;
    angle = fminf(fmaxf(angle, -most), most);
    s->st.up = bc_vec3_normalize(
        bc_vec3_add(bc_vec3_scale(up, cosf(angle)),
                    bc_vec3_scale(bc_vec3_cross(fwd, up), sinf(angle))));
}

static void begin(bot_mind_t *m, bot_move_t move, f32 sec)
{
    m->move = move;
    m->move_sec = sec;
    m->age_sec = 0.0f;
    m->move_count++;
}

/* --- Range --- */

/* The mean distance its banks or cannons of a type keep their full strength to,
 * or 0 with none. */
static f32 rated(const bc_ship_class_t *cls, const char *type)
{
    f32 sum = 0.0f;
    int n = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, type) != 0) continue;
        sum += cls->subsystems[i].max_damage_distance;
        n++;
    }
    return n ? sum / (f32)n : 0.0f;
}

/* A beam has half its strength at twice the distance it is rated for. */
static f32 phaser_reach(const bc_ship_class_t *cls)
{
    return fminf(2.0f * rated(cls, "phaser"), PHASER_RANGE_MOST);
}

/* A torpedo steers for so long and flies straight after that. */
static f32 torpedo_reach(const bot_ship_t *s)
{
    f32 steered = s->torpedo
                ? 1.6f * s->torpedo->launch_speed * s->torpedo->guidance_lifetime : 0.0f;
    return fminf(fmaxf(steered, TORPEDO_REACH_LEAST), TORPEDO_REACH_MOST);
}

/* A ship with cannons, or one that turns fast, is a dogfighter more often. */
static bool brawls(const bot_mind_t *m, const bc_ship_class_t *cls)
{
    f32 chance = rated(cls, "pulse_weapon") > 0.0f ? 0.6f
               : cls->max_angular_velocity >= 0.36f ? 0.5f : 0.2f;
    return m->close < chance;
}

/* The distance for one move: a draw from the ones people fired at (a game of two:
 * half beyond 17 km, a quarter beyond 31, a tenth beyond 46), a dogfighter's from
 * the near half of them, scaled by how far this ship's beams carry. */
static f32 draw_range(bot_mind_t *m, const bc_ship_class_t *cls)
{
    static const f32 people[9] = {
        30.0f, 45.0f, 60.0f, 80.0f, 100.0f, 135.0f, 180.0f, 220.0f, 260.0f };
    f32 pick = some(m, 0.0f, 1.0f);
    pick = brawls(m, cls) ? 0.45f * pick : 0.2f + 0.8f * pick;
    f32 at = fminf(pick, 0.999f) * 8.0f;
    int k = (int)at;
    f32 range = people[k] + (people[k + 1] - people[k]) * (at - (f32)k);
    f32 beams = rated(cls, "phaser");
    f32 scale = beams > 0.0f ? fminf(fmaxf(beams / 70.0f, 0.8f), 1.25f) : 0.9f;
    return range * scale;
}

/* Which move now: what presses first, else one of the ways of attacking. */
static void plan(bot_mind_t *m, bot_ship_t *s, const bot_self_t *self,
                 const bot_contact_t *target)
{
    /* A hard hit: most of the time another face is shown within a few seconds. */
    f32 sum = 0.0f;
    for (int i = 0; i < 6; i++) sum += self->shields[i] < 0.0f ? 1.0f : self->shields[i];
    bool hit = sum < m->shields_were - HARD_HIT;
    m->shields_were = sum;
    bc_vec3_t to = bc_vec3_sub(target->ship.pos, s->st.pos);
    f32 dist = bc_vec3_len(to);
    bc_vec3_t way = dist > 0.01f ? bc_vec3_scale(to, 1.0f / dist) : s->st.fwd;
    bool over = m->move_sec <= 0.0f;
    /* A move just begun is not cut short by where the ships are, only by danger:
     * a loaded volley and a run that has arrived would otherwise undo each other
     * from one tick to the next. */
    bool under_way = m->age_sec >= MOVE_AT_LEAST;

    if (self->hull >= 0.0f && self->hull < RAM_HULL && m->daring > 0.5f) {
        if (m->move != MOVE_RAM) begin(m, MOVE_RAM, 60.0f);
        return;
    }
    if (self->hull >= 0.0f && m->daring < HOTHEAD && m->broke_off_sec <= 0.0f &&
        self->hull < BREAK_HULL * (1.0f - m->daring)) {
        begin(m, MOVE_BREAK_OFF, some(m, 8.0f, 18.0f));
        m->broke_off_sec = m->move_sec + BREAK_AGAIN_SEC;
        m->side = across(m, way);
        return;
    }
    if (m->move == MOVE_BREAK_OFF && !over) return;
    if (m->threat_sec > 0.0f && m->move != MOVE_EVADE) {
        m->threat_sec = 0.0f;
        begin(m, MOVE_EVADE, some(m, 2.0f, 5.0f));
        m->side = across(m, bc_vec3_normalize(bc_vec3_sub(m->threat, s->st.pos)));
        return;
    }
    int f = facing(s, way);
    if (((hit && bot_mind_roll(m, 2)) || (under_way &&
         (m->daring < HOTHEAD && self->shields[f] >= 0.0f && self->shields[f] < WEAK_SHIELD &&
          self->shields[strongest(self->shields)] > GOOD_SHIELD))) &&
        m->move != MOVE_SHIELD && m->move != MOVE_AMBUSH && m->move != MOVE_EVADE) {
        begin(m, MOVE_SHIELD, some(m, 3.0f, 7.0f));
        m->side = across(m, way);
        return;
    }
    bool loaded = (s->weapons & BOT_TORPEDOES) && bot_ship_volley_ready(s);
    /* An attack run that has arrived turns away rather than closing further, once
     * it has no volley left to fire. */
    if (m->move == MOVE_RUN && under_way && dist < m->range * 0.7f &&
        (s->in_volley || !loaded)) over = true;                 /* fire first */
    /* A loaded volley brings the nose round. */
    if ((m->move == MOVE_SWEEP || m->move == MOVE_PASS) && under_way &&
        dist < torpedo_reach(s) &&
        !s->in_volley && loaded)
        begin(m, MOVE_RUN, some(m, 6.0f, 12.0f));
    if (!over) return;

    m->range = draw_range(m, s->cls);
    m->pace = some(m, 0.0f, 1.0f);
    bool dogfight = brawls(m, s->cls);
    if (dogfight && m->move == MOVE_RUN && dist < 35.0f) {
        begin(m, MOVE_PASS, some(m, 3.0f, 6.0f));
    } else if (m->move != MOVE_OPEN && dist < 0.6f * m->range) {
        begin(m, MOVE_OPEN, some(m, 8.0f, 20.0f));      /* out, and in from elsewhere */
    } else if (s->cls->can_cloak && dist > 40.0f && bot_mind_roll(m, 6) == 0) {
        begin(m, MOVE_AMBUSH, some(m, 8.0f, 20.0f));
    } else if (bot_mind_roll(m, 100) < (m->style ? 24 : 18)) {
        begin(m, MOVE_HOLD, some(m, 4.0f, 18.0f));
    } else if (dist < 1.5f * m->range && bot_mind_roll(m, 3)) {
        begin(m, MOVE_SWEEP, some(m, 8.0f, 20.0f));
    } else {
        begin(m, MOVE_RUN, some(m, 6.0f, 16.0f));
    }
    m->side = across(m, way);
}

/* How fast people fly while under way, as a part of their ship's top speed: the
 * eighths of five players (a recorded battle of three, a game of two against
 * captains), by where their way led past the nearest other ship. Standing still
 * is a move of its own, MOVE_HOLD. */
typedef enum { TOWARDS_FAR, TOWARDS_NEAR, ACROSS, AWAY } bot_way_t;

static f32 share_of_speed(bot_way_t way, f32 pace)
{
    static const f32 share[4][9] = {
        { 0.11f, 0.54f, 0.78f, 0.91f, 0.99f, 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.10f, 0.67f, 0.89f, 0.96f, 0.99f, 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.10f, 0.53f, 0.80f, 0.91f, 0.98f, 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.10f, 0.62f, 0.86f, 0.97f, 1.00f, 1.0f, 1.0f, 1.0f, 1.0f },
    };
    f32 at = fminf(fmaxf(pace, 0.0f), 1.0f) * 8.0f;
    int k = at >= 8.0f ? 7 : (int)at;
    return share[way][k] + (share[way][k + 1] - share[way][k]) * (at - (f32)k);
}

#define NEAR_RANGE     60.0f
#define TOWARDS_COS    0.342f      /* 70 degrees */

static void fly(bot_mind_t *m, bot_ship_t *s, const bot_self_t *self,
                const bot_contact_t *target, f32 dt)
{
    bc_vec3_t to = bc_vec3_sub(target->ship.pos, s->st.pos);
    f32 dist = bc_vec3_len(to);
    bc_vec3_t way = dist > 0.01f ? bc_vec3_scale(to, 1.0f / dist) : s->st.fwd;
    f32 ahead = bc_vec3_dot(s->st.fwd, way);
    bot_way_t going = ahead >= TOWARDS_COS ? (dist > NEAR_RANGE ? TOWARDS_FAR
                                                              : TOWARDS_NEAR)
                    : ahead >= -TOWARDS_COS ? ACROSS : AWAY;
    f32 full = s->cls->max_speed * share_of_speed(going, m->pace);
    bc_vec3_t head = way;                 /* where to point */
    f32 wanted = full;
    bc_vec3_t up = s->st.up;              /* and which way up */
    bool roll = false;

    switch (m->move) {
    case MOVE_RUN: {
        /* At where a torpedo would meet it, as the game's pilot turns. */
        f32 sec = s->torpedo && s->torpedo->launch_speed > 0.0f
                ? dist / s->torpedo->launch_speed : 2.0f;
        head = bc_vec3_add(way, bc_vec3_scale(target->ship.vel,
                                              dist > 1.0f ? sec / dist : 0.0f));
        /* From well out, not straight down the line it left by. */
        if (dist > 1.5f * m->range)
            head = bc_vec3_add(head, bc_vec3_add(bc_vec3_scale(m->side, 0.35f), m->away));
        break;
    }
    case MOVE_OPEN:
        head = bc_vec3_add(bc_vec3_add(bc_vec3_scale(way, -1.0f),
                                       bc_vec3_scale(m->side, 0.6f)), m->away);
        if (dist >= m->range) m->move_sec = 0.0f;
        break;
    case MOVE_HOLD:
        wanted = 0.0f;
        break;
    case MOVE_RAM:
        head = way;
        s->dodging = false;
        break;
    case MOVE_PASS:
        head = bc_vec3_add(bc_vec3_add(bc_vec3_scale(way, -0.4f), m->side), m->away);
        break;
    case MOVE_SWEEP: {
        /* Round the target, and in or out to keep the distance. */
        f32 off = (dist - m->range) / (0.5f * m->range);
        off = fminf(fmaxf(off, -1.0f), 1.0f);
        bc_vec3_t round = bc_vec3_sub(m->side,
                                      bc_vec3_scale(way, bc_vec3_dot(m->side, way)));
        head = bc_vec3_add(bc_vec3_add(bc_vec3_normalize(round), bc_vec3_scale(way, off)),
                           m->away);
        /* One captain banks over and under the target, the other stays flat. */
        if (m->style) {
            up = way;
            roll = true;
        }
        break;
    }
    case MOVE_EVADE:
        wanted = s->cls->max_speed;
        /* Across their path, weaving. */
        head = bc_vec3_add(m->side,
                           bc_vec3_scale(s->st.up, sinf(m->move_sec * 3.0f) * 0.6f));
        break;
    case MOVE_SHIELD: {
        int f = strongest(self->shields);
        bc_vec3_t round = bc_vec3_sub(m->side,
                                      bc_vec3_scale(way, bc_vec3_dot(m->side, way)));
        round = bc_vec3_normalize(round);
        if (f == 0) { head = way; wanted = full * 0.3f; }
        else if (f == 1) head = bc_vec3_scale(way, -1.0f);
        else {
            head = round;
            up = f == 2 ? way : f == 3 ? bc_vec3_scale(way, -1.0f)
               : f == 5 ? bc_vec3_cross(way, s->st.fwd)
                        : bc_vec3_cross(s->st.fwd, way);
            roll = true;
        }
        break;
    }
    case MOVE_BREAK_OFF:
        head = bc_vec3_add(bc_vec3_scale(way, -1.0f), bc_vec3_scale(m->side, 0.5f));
        break;
    case MOVE_AMBUSH: {
        bc_vec3_t behind = bc_vec3_sub(target->ship.pos,
                                       bc_vec3_scale(target->ship.fwd, 18.0f));
        bc_vec3_t there = bc_vec3_sub(behind, s->st.pos);
        if (bc_vec3_len(there) < 8.0f || dist < 22.0f) {
            begin(m, MOVE_RUN, some(m, 6.0f, 14.0f));
            set_cloak(s, false);
        }
        head = there;
        break;
    }
    }
    bot_ship_steer(s, bc_vec3_add(s->st.pos, bc_vec3_scale(bc_vec3_normalize(head),
                                                          100.0f)),
                   wanted, true, dt);
    if (roll) roll_toward(s, up, dt);
}

/* A player's sensors identify a ship that stays four seconds behind them once it has
 * been within half their range, and then show it at any distance outside a nebula. */
#define IDENTIFY_SEC  4.0f

static int entry_of(const bot_mind_t *m, i32 id)
{
    for (int k = 0; k < BOT_KNOWN; k++)
        if (m->known[k].id == id) return k;
    return -1;
}

static void identify(bot_mind_t *m, const bot_ship_t *s, const bot_contact_t *others,
                     int count, f32 dt)
{
    f32 near = 0.5f * bc_ship_sensor_range(&s->st, s->cls);
    for (int k = 0; k < BOT_KNOWN; k++)
        if (m->known[k].id) m->known[k].sec += dt;
    for (int i = 0; i < count; i++) {
        const bot_contact_t *c = &others[i];
        if (c->ship.cloaked || entry_of(m, c->ship.object_id) >= 0) continue;
        if (bc_vec3_dist(s->st.pos, c->ship.pos) + c->nebula_far > near) continue;
        m->known[m->known_next].id = c->ship.object_id;
        m->known[m->known_next].sec = 0.0f;
        m->known_next = (m->known_next + 1) % BOT_KNOWN;
    }
}

static bool shows(const bot_mind_t *m, const bot_ship_t *s, const bot_contact_t *c)
{
    bc_ship_state_t it = { 0 };
    it.pos = c->ship.pos;
    it.cloak_state = c->ship.cloaked ? BC_CLOAK_CLOAKED : BC_CLOAK_DECLOAKED;
    if (bc_ship_sees_target(&s->st, s->cls, &it, c->in_nebula,
                            bc_vec3_dist(s->st.pos, it.pos) + c->nebula_far))
        return true;
    if (c->ship.cloaked || c->in_nebula || !bc_ship_sees(&s->st, s->cls)) return false;
    int k = entry_of(m, c->ship.object_id);
    return k >= 0 && m->known[k].sec >= IDENTIFY_SEC;
}

/* What makes a captain who finishes a target leave it all the same: it keeps out of
 * reach while another is close, or another is nearly down and close. */
#define FINISH_REACH     300.0f
#define FINISH_FAR_SEC   15.0f
#define FINISH_NEAR      70.0f
#define FINISH_DYING     0.25f
#define FINISH_WHOLE     0.5f

static const bot_contact_t *better_prey(const bot_mind_t *m, const bot_ship_t *s,
                                        const bot_contact_t *now,
                                        const bot_contact_t *others, int count)
{
    for (int i = 0; i < count; i++) {
        const bot_contact_t *c = &others[i];
        if (c == now || !c->enemy || c->held || !c->ship.cls || !shows(m, s, c) ||
            bc_vec3_dist(s->st.pos, c->ship.pos) > FINISH_NEAR) continue;
        if (m->far_sec > FINISH_FAR_SEC &&      /* and is out of reach still */
            bc_vec3_dist(s->st.pos, now->ship.pos) > FINISH_REACH) return c;
        if (c->hull < FINISH_DYING && now->hull > FINISH_WHOLE) return c;
    }
    return NULL;
}

/* The way out of a crowd: from the middle of the ships close by, when there are
 * two or more besides the one gone for. */
static bc_vec3_t out_of_crowd(const bot_ship_t *s, const bot_contact_t *target,
                              const bot_contact_t *others, int count)
{
    bc_vec3_t middle = { 0.0f, 0.0f, 0.0f };
    int n = 0;
    for (int i = 0; i < count; i++) {
        if (&others[i] == target ||
            bc_vec3_dist(others[i].ship.pos, s->st.pos) > CROWD_RANGE) continue;
        middle = bc_vec3_add(middle, others[i].ship.pos);
        n++;
    }
    if (n < 2) return (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    bc_vec3_t out = bc_vec3_sub(s->st.pos, bc_vec3_scale(middle, 1.0f / (f32)n));
    if (bc_vec3_len(out) < 0.01f) return (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    return bc_vec3_scale(bc_vec3_normalize(out), 0.6f);
}

/* The one gone for before; else most often the easiest prey, near and already
 * hurt, so that ships gang up and some die, and now and then anybody. A captain who
 * finishes a target looks for another only once it is down or out of sight, or
 * for better_prey(). */
static const bot_contact_t *pick(bot_mind_t *m, const bot_ship_t *s,
                                 const bot_contact_t *others, int count)
{
    const bot_contact_t *nearest = NULL, *better = NULL, *seen[64];
    int n = 0;
    f32 best = 0.0f;
    for (int i = 0; i < count; i++) {
        const bot_contact_t *c = &others[i];
        if (!c->enemy || c->held || !c->ship.cls || !shows(m, s, c)) continue;
        if (c->ship.object_id == m->target_id) {
            if (m->finishes) better = better_prey(m, s, c, others, count);
            if (m->finishes ? !better : m->look_sec > 0.0f) return c;
        }
        /* Weakness counts for more than distance, so that captains gang up. */
        f32 d = (bc_vec3_dist(s->st.pos, c->ship.pos) + 120.0f) *
                (0.05f + c->hull * c->hull * c->hull) * (0.2f + c->shields * c->shields);
        for (int k = 0; k < count; k++)
            if (k != i && bc_vec3_dist(others[k].ship.pos, c->ship.pos) < CROWD_RANGE)
                d *= 1.35f;
        if (!nearest || d < best) { nearest = c; best = d; }
        if (n < 64) seen[n++] = c;
    }
    const bot_contact_t *chosen = nearest;
    if (n > 1 && bot_mind_roll(m, 4) == 0) chosen = seen[bot_mind_roll(m, n)];
    if (better) chosen = better;
    m->look_sec = some(m, 20.0f, 40.0f);
    m->far_sec = 0.0f;
    m->target_id = chosen ? chosen->ship.object_id : 0;
    return chosen;
}

const bot_contact_t *bot_mind_tick(bot_mind_t *m, bot_ship_t *s, const bot_self_t *self,
                                   const bot_contact_t *others, int count, f32 dt,
                                   bot_emit_fn emit, void *ctx)
{
    identify(m, s, others, count, dt);
    const bot_contact_t *target = pick(m, s, others, count);
    m->far_sec = target && bc_vec3_dist(s->st.pos, target->ship.pos) > FINISH_REACH
               ? m->far_sec + dt : 0.0f;
    m->move_sec -= dt;
    m->age_sec += dt;
    m->threat_sec -= dt;
    m->broke_off_sec -= dt;
    m->look_sec -= dt;
    let_go(m, s, dt, emit, ctx);
    if (!m->powered) {      /* weapons first, as a player in a fight sets them */
        set_power(m, s, 125, 100, 100, emit, ctx);
        m->powered = true;
    }
    /* Also once it is switched off: the decloak and the shields' wait run out. */
    int device = 0;
    while (device < s->cls->subsystem_count &&
           strcmp(s->cls->subsystems[device].type, "cloak") != 0) device++;
    bc_cloak_tick(&s->st, bc_ship_power_to(&s->st, s->cls, device), dt);
    if (s->st.cloak_state == BC_CLOAK_DECLOAKING || s->st.cloak_state == BC_CLOAK_DECLOAKED)
        s->cloak_on = false;    /* also where the power ran out: all are to see it */

    if (target) {
        m->away = out_of_crowd(s, target, others, count);
        plan(m, s, self, target);
        /* Cloaked only to get there or to get away. */
        bool hide = m->move == MOVE_AMBUSH || m->move == MOVE_BREAK_OFF;
        /* The cloak lives on the backup battery: not again until there is some. */
        if (!s->cloak_on && s->st.backup_battery < 0.25f * s->cls->backup_battery_limit)
            hide = false;
        if (hide != s->cloak_on) set_cloak(s, hide);
        fly(m, s, self, target, dt);
    } else {
        bot_ship_steer(s, s->home, s->cls->max_speed * 0.4f,
                       bc_vec3_dist(s->home, s->st.pos) > 30.0f, dt);
    }
    if (m->rate > 0.0f && (m->choice_sec -= dt * m->rate) <= 0.0f) {
        m->choice_sec = some(m, 0.3f * CHOICE_SEC, 1.7f * CHOICE_SEC);
        choose(m, s, target, emit, ctx);
    }
    s->phaser_range = phaser_reach(s->cls);
    s->trigger_sec = TRIGGER_SEC;
    s->torpedo_range = torpedo_reach(s);
    s->volley = 2;        /* the players fired two as often as four */
    s->pilot_gate = true;
    /* Weapons go on while the own cloak is going up, as in the game. */
    bot_ship_fire(s, target && bc_cloak_can_fire(&s->st) ? &target->ship : NULL,
                  dt, emit, ctx);
    return target;
}

/* Can fly and fight. A mod's menu has freighters, escape pods and stations too. */
static bool for_a_captain(const bc_ship_class_t *s)
{
    return s->max_speed > 0.0f && (s->torpedo_tubes || s->phaser_banks || s->pulse_weapons);
}

int bot_menu_ships(const bc_game_registry_t *reg, const char *side0, int side, int *all)
{
    int n = 0;
    for (int i = 0; i < reg->ship_count; i++) {
        const bc_ship_class_t *s = &reg->ships[i];
        if (s->server_only || s->off_menu || !for_a_captain(s)) continue;
        if (side >= 0 && side0 && side0[0] &&
            (strcmp(s->faction, side0) == 0) != (side == 0)) continue;
        all[n++] = i;
    }
    return n;
}

bool bot_is_enemy(const rc_world_t *w, const rc_ship_t *ship, const bc_ship_class_t *cls,
                  int side)
{
    (void)cls;
    if (side < 0) return true;
    /* Only the starbase comes without a side: the defenders', also where a mod's mission
     * makes it of a ship that players may fly. */
    const int its = ship->team != 0xFF ? w->team_of[ship->team] - 1 : 1;
    return its >= 0 && its != side;
}

const char *bot_captain_name(int index)
{
    static const char *const names[] = {
        "Captain Arden",  "Captain Brisco",  "Captain Calloway", "Captain Dray",
        "Captain Ellery", "Captain Farrow",  "Captain Garnet",   "Captain Hollis",
        "Captain Ives",   "Captain Juno",    "Captain Kestrel",  "Captain Larkin",
        "Captain Marlow", "Captain Noor",    "Captain Okafor",   "Captain Pryce",
    };
    return names[(unsigned)index % (sizeof(names) / sizeof(names[0]))];
}

int bot_side(int index, int count, const int people[2])
{
    if (index == count - 1 && count % 2) return people[1] < people[0];
    return index % 2;
}

int bot_deal(bot_mind_t *m, int *deck, const int *all, int n, int *dealt,
             const bool *taken)
{
    const int at = *dealt % n;
    if (at == 0) {
        for (int i = 0; i < n; i++) deck[i] = all[i];
        for (int i = n - 1; i > 0; i--) {
            int j = bot_mind_roll(m, i + 1), t = deck[i];
            deck[i] = deck[j];
            deck[j] = t;
        }
    }
    for (int i = at; i < n; i++) {
        if (taken[deck[i]]) continue;
        const int card = deck[i];
        deck[i] = deck[at];
        deck[at] = card;
        ++*dealt;
        return card;
    }
    int free_ones = 0;
    for (int i = 0; i < n; i++) free_ones += !taken[all[i]];
    if (free_ones > 0) {
        int pick = bot_mind_roll(m, free_ones);
        for (int i = 0; i < n; i++)
            if (!taken[all[i]] && pick-- == 0) return all[i];
    }
    ++*dealt;
    return deck[at];
}
