#include "bot/bot_orders.h"
#include "openbc/telemetry.h"

#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ANY_RANGE 1.0e9f        /* a held key fires whenever a weapon can */

void bot_orders_new_ship(bot_orders_t *o)
{
    bot_orders_t was = *o;
    memset(o, 0, sizeof(*o));
    /* A "do" stands: the pilot goes by it for every ship it has. */
    if (was.doing[0]) {
        memcpy(o->doing, was.doing, sizeof(o->doing));
        memcpy(o->target, was.target, sizeof(o->target));
        o->nearest = was.nearest;
    }
}

static const char *nearest(const bot_ship_t *s, const bot_seen_t *seen, int count)
{
    const bot_seen_t *best = NULL;
    for (int i = 0; i < count; i++)
        if (!best || bc_vec3_dist(s->st.pos, seen[i].ship.pos) <
                     bc_vec3_dist(s->st.pos, best->ship.pos))
            best = &seen[i];
    return best ? best->name : "";
}

/* A system's name is written with _ for its spaces. Pods and nacelles are found too. */
static int part_named(const bc_ship_class_t *cls, const char *word)
{
    for (int i = 0; cls && i < BC_MAX_SUBSYSTEMS; i++) {
        const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
        if (!ss) continue;
        const char *a = ss->name, *b = word;
        while (*a && (*a == ' ' ? '_' : *a) == *b) { a++; b++; }
        if (!*a && !*b) return i;
    }
    return -1;
}

static const bot_target_t *ship_of(const bot_seen_t *seen, int count, const char *name)
{
    for (int i = 0; name[0] && i < count; i++)
        if (strcmp(seen[i].name, name) == 0) return &seen[i].ship;
    /* An order's words have no spaces: "_" stands for one, as in the server's lab. */
    for (int i = 0; name[0] && i < count; i++) {
        const char *a = seen[i].name, *b = name;
        while (*a && (*a == *b || (*a == ' ' && *b == '_'))) { a++; b++; }
        if (!*a && !*b) return &seen[i].ship;
    }
    return NULL;
}

/* The object id of the shield generator, or of the group of a kind of weapon. */
static i32 system_id(const bot_ship_t *s, const char *type)
{
    for (int i = 0; i < s->cls->subsystem_count; i++) {
        if (strcmp(s->cls->subsystems[i].type, type) != 0) continue;
        if (strcmp(type, "shield") == 0) return s->st.subsys_obj_id[i];
        int group = s->cls->subsystems[i].parent_idx;
        return group >= 0 && group < BC_MAX_SUBSYSTEMS ? s->st.subsys_obj_id[group] : -1;
    }
    return -1;
}

/* The place of a system in the list that is switched and given power. */
static int entry_of(const bot_ship_t *s, i32 id)
{
    for (int i = 0; i < s->cls->ser_list.count && i < BC_SS_MAX_ENTRIES; i++) {
        int hp = s->cls->ser_list.entries[i].hp_index;
        if (hp >= 0 && hp < BC_MAX_SUBSYSTEMS && s->st.subsys_obj_id[hp] == id) return i;
    }
    return -1;
}

static bool switched_on(const bot_ship_t *s, const char *type)
{
    int e = entry_of(s, system_id(s, type));
    return e < 0 || s->st.subsys_enabled[e];
}

static void set_switch(bot_ship_t *s, const char *type, bool on, bot_emit_fn emit,
                       void *ctx)
{
    i32 id = system_id(s, type);
    int e = id > 0 ? entry_of(s, id) : -1;
    if (e < 0 || s->st.subsys_enabled[e] == on) return;
    if (bc_ship_switch_system(&s->st, s->cls, id, on) < 0) return;
    u8 msg[32];
    int len = bc_build_system_switch(msg, sizeof(msg), id, on);
    if (len > 0) emit(ctx, msg, len);
}

/* Red: shields and weapons; yellow: shields; green: neither. */
static void set_alert(bot_ship_t *s, int level, bot_emit_fn emit, void *ctx)
{
    set_switch(s, "shield", level > 0, emit, ctx);
    set_switch(s, "torpedo_tube", level == 2, emit, ctx);
    set_switch(s, "phaser", level == 2, emit, ctx);
    set_switch(s, "pulse_weapon", level == 2, emit, ctx);
}

static bool set_slider(bot_ship_t *s, const char *word, int percent, bot_emit_fn emit,
                       void *ctx)
{
    int part = part_named(s->cls, word);
    int e = part >= 0 ? entry_of(s, s->st.subsys_obj_id[part]) : -1;
    if (e < 0 || percent < 0 || percent > 125 ||
        !bc_ship_set_power(&s->st, s->cls, e, (u8)percent)) return false;
    u8 pair[2] = { (u8)e, (u8)((percent * 255 + 124) / 125) }, msg[64];
    int len = bc_build_state_update(msg, sizeof(msg), s->st.object_id, 0.0f,
                                    BC_DIRTY_POWER, pair, 2);
    if (len > 0) emit(ctx, msg, len);
    return true;
}

/* The bow on the other ship, the top as near the map's up as that allows. */
static void face(bot_ship_t *s, bc_vec3_t at)
{
    bc_vec3_t ahead = bc_vec3_normalize(bc_vec3_sub(at, s->st.pos));
    bc_vec3_t up = fabsf(ahead.z) > 0.9f ? (bc_vec3_t){ 0, 1, 0 }
                                         : (bc_vec3_t){ 0, 0, 1 };
    up = bc_vec3_sub(up, bc_vec3_scale(ahead, bc_vec3_dot(ahead, up)));
    s->st.fwd = ahead;
    s->st.up = bc_vec3_normalize(up);
}

static bool number(const char *word, f32 *out)
{
    char *end;
    *out = strtof(word, &end);
    return end != word && *end == '\0' && isfinite(*out);
}

static bool do_order(bot_orders_t *o, bot_ship_t *s, const char *words,
                   const bot_seen_t *seen, int count, i32 sender,
                   bot_emit_fn emit, void *ctx)
{
    /* 33 letters, the longest name a server gives. */
    char what[16] = "", a[34] = "", b[34] = "", c[34] = "", d[34] = "", more[2] = "";
    int n = sscanf(words, "%15s %33s %33s %33s %33s %1s", what, a, b, c, d, more);
    f32 x, y, z;

    if (strcmp(what, "chat") == 0 || strcmp(what, "teamchat") == 0) {
        const char *text = words + strlen(what);
        while (*text == ' ') text++;
        u8 msg[200];
        int len = *text ? bc_build_chat(msg, sizeof(msg), sender, what[0] == 't', text)
                        : -1;
        if (len > 0) emit(ctx, msg, len);
        return len > 0;
    }
    if (strcmp(what, "selfdestruct") == 0 && n == 1) {
        u8 msg = BC_OP_SELF_DESTRUCT;
        emit(ctx, &msg, 1);
        return true;
    }
    if (strcmp(what, "fly") == 0 && n == 2) {
        if (!number(a, &x) || x < 0.0f || x > 100.0f) return false;  /* no astern */
        o->throttle = x / 100.0f;
        return true;
    }
    if (strcmp(what, "turn") == 0 && n == 4) {
        /* Pitch and roll are in no scene, and are not done. */
        if (!number(a, &x) || !number(b, &y) || !number(c, &z) ||
            x != 0.0f || y != 0.0f || fabsf(z) > 100.0f) return false;
        o->turn = z / 100.0f;
        s->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };   /* a helm order, straight too */
        return true;
    }
    if (strcmp(what, "target") == 0 && n == 2) {
        if (!ship_of(seen, count, a)) return false;
        snprintf(o->target, sizeof(o->target), "%s", a);
        s->aim_sub = -1;
        return true;
    }
    if (strcmp(what, "aim") == 0 && n == 2) {
        const bot_target_t *t = ship_of(seen, count, o->target);
        int part = t ? part_named(t->cls, a) : -1;
        if (part < 0) return false;
        s->aim_sub = part;
        return true;
    }
    if (strcmp(what, "face") == 0 && n == 2) {
        const bot_target_t *t = ship_of(seen, count, a);
        if (!t || bc_vec3_dist(t->pos, s->st.pos) < 0.01f) return false;
        face(s, t->pos);
        o->turn = o->yaw = 0.0f;
        return true;
    }
    if (strcmp(what, "beside") == 0 && n == 5) {
        const bot_target_t *t = ship_of(seen, count, a);
        if (!t || !number(b, &x) || !number(c, &y) || !number(d, &z)) return false;
        s->st.pos = bc_vec3_add(t->pos, (bc_vec3_t){ x, y, z });
        return true;
    }
    if (strcmp(what, "fire") == 0 && n == 3) {
        bool down = strcmp(b, "1") == 0;
        if (!down && strcmp(b, "0") != 0) return false;
        /* A stock ship fires ahead with nobody selected; this one cannot. */
        if (down && !ship_of(seen, count, o->target)) return false;
        if (strcmp(a, "primary") == 0) o->primary = down;
        else if (strcmp(a, "secondary") == 0) o->secondary = down;
        else return false;
        return true;
    }
    if (strcmp(what, "alert") == 0 && n == 2) {
        if (!number(a, &x) || (x != 0.0f && x != 1.0f && x != 2.0f)) return false;
        set_alert(s, (int)x, emit, ctx);
        return true;
    }
    if (strcmp(what, "power") == 0 && n == 3)
        return number(b, &x) && x >= 0.0f && x <= 125.0f &&
               set_slider(s, a, (int)x, emit, ctx);
    /* A target named with "hold" means nothing. */
    if (strcmp(what, "do") == 0 && (n == 2 || n == 3) && strcmp(a, "hold") == 0) {
        o->doing[0] = '\0';
        o->nearest = false;
        return true;
    }
    if (strcmp(what, "do") == 0 && n == 3 &&
        (strcmp(a, "attack") == 0 || strcmp(a, "phasers") == 0 ||
         strcmp(a, "torpedoes") == 0 || strcmp(a, "pulse") == 0 ||
         strcmp(a, "ram") == 0)) {
        /* It stands until there is such a ship, and "nearest" is whoever is nearest
         * at the time, as the pilot looks each tick. */
        snprintf(o->doing, sizeof(o->doing), "%s", a);
        o->nearest = strcmp(b, "nearest") == 0;
        const char *who = o->nearest ? nearest(s, seen, count) : b;
        if ((!o->nearest || who[0]) && strcmp(who, o->target) != 0) {
            snprintf(o->target, sizeof(o->target), "%s", who);
            s->aim_sub = -1;        /* a system is picked on one ship */
        }
        return true;
    }
    return false;
}

/* The verb alone: what follows it names ships and players, and a chat line is a
 * player's own words. */
bool bot_orders_do(bot_orders_t *o, bot_ship_t *s, const char *words,
                   const bot_seen_t *seen, int count, i32 sender,
                   bot_emit_fn emit, void *ctx)
{
    const bool done = do_order(o, s, words, seen, count, sender, emit, ctx);
    if (bc_tel_on) {
        char verb[16] = "";
        sscanf(words, "%15s", verb);
        TEL("bot.order", -1, TEL_N("object", s->st.object_id), TEL_DATA("verb", verb),
            TEL_N("done", done));
    }
    return done;
}

void bot_orders_tick(bot_orders_t *o, bot_ship_t *s, const bot_seen_t *seen, int count,
                     f32 dt, bot_emit_fn emit, void *ctx)
{
    const char *near = o->nearest && o->doing[0] ? nearest(s, seen, count) : "";
    if (near[0] && strcmp(near, o->target) != 0) {
        snprintf(o->target, sizeof(o->target), "%s", near);
        s->aim_sub = -1;            /* a system is picked on one ship */
    }
    const bot_target_t *t = ship_of(seen, count, o->target);
    const char *doing = t ? o->doing : "";
    f32 engines = bot_ship_engines(s), throttle = o->throttle;

    if ((doing[0] || o->turn != 0.0f || o->yaw != 0.0f) && engines > 0.0f)
        s->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };      /* the helm has it */
    if (doing[0]) {
        bc_ship_turn_toward(&s->st, s->cls, t->pos, dt * engines);
        if (strcmp(doing, "attack") == 0 && bc_vec3_dist(s->st.pos, t->pos) > 40.0f)
            throttle = 0.5f;
        /* All the engines give, as the pilot's "ram" does. */
        if (strcmp(doing, "ram") == 0) throttle = 1.0f;
        o->yaw = 0.0f;
    } else {
        f32 wanted = o->turn * s->cls->max_angular_velocity * engines;
        f32 step = s->cls->max_angular_accel * engines * dt;
        o->yaw += fminf(fmaxf(wanted - o->yaw, -step), step);
        /* To the right is against the right-hand sense about the ship's up. */
        f32 angle = -o->yaw * dt;
        s->st.fwd = bc_vec3_normalize(bc_vec3_add(
            bc_vec3_scale(s->st.fwd, cosf(angle)),
            bc_vec3_scale(bc_vec3_cross(s->st.up, s->st.fwd), sinf(angle))));
    }
    bot_ship_steer(s, s->st.pos, throttle * s->cls->max_speed, false, dt);

    bool all = strcmp(doing, "attack") == 0;
    bool primary = o->primary || all, secondary = o->secondary || all;
    /* The primary key is the phasers, or a ship's cannons if it has none. */
    bool has_phasers = system_id(s, "phaser") > 0;
    int weapons = 0;
    if (((primary && has_phasers) || strcmp(doing, "phasers") == 0) &&
        switched_on(s, "phaser"))
        weapons |= BOT_PHASERS;
    if (((primary && (all || !has_phasers)) || strcmp(doing, "pulse") == 0) &&
        switched_on(s, "pulse_weapon"))
        weapons |= BOT_PULSES;
    if ((secondary || strcmp(doing, "torpedoes") == 0) &&
        switched_on(s, "torpedo_tube"))
        weapons |= BOT_TORPEDOES;
    s->weapons = weapons;
    s->phaser_range = s->torpedo_range = ANY_RANGE;
    s->volley = 0;
    bot_ship_fire(s, weapons ? t : NULL, dt, emit, ctx);
}
