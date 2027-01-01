/* openbc-bot: headless players for a Bridge Commander game.
 *
 * Joins an OpenBC server, or a game hosted by a stock install, as one or more
 * ordinary players. The bots can be told what to do from in-game chat, and
 * record what a client is told about every ship. */

#include "bot/bot_client.h"
#include "bot/bot_mind.h"
#include "bot/bot_ship.h"
#include "bot/bot_orders.h"
#include "bot/bot_warp.h"
#include "bot/world_view.h"

#include "openbc/nearest.h"
#include "openbc/player_ids.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/combat.h"
#include "openbc/log.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/ship_data.h"
#include "openbc/client_fix.h"
#include "openbc/track.h"
#include "openbc/telemetry.h"
#include "openbc/world.h"

#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#endif

#define MAX_BOTS          16      /* a full server */
/* Between the start places of more captains than a row takes: past the 10 km they
 * keep from each other. */
#define GRID_SPACING      70.0f
#define TICK_MS           10
#define CAPTURE_QUEUE (1u << 23)     /* bytes of capture that may wait for the disk */
#define UPDATE_MS         125      /* a stock client sends 8 a second */
#define FULL_UPDATE_MS    1000
#define FIRST_SPAWN_MS    1500     /* after the mission starts */
#define TOGETHER_MS       1000u    /* between two maps that are there at once, at most */
#define WARP_MOVED_MS     6000u    /* from here on a ship in warp says where it comes out */
#define WARP_MOST_MS      12000u   /* it is over by then, whatever the host says */
#define NEAR_LEAST        60    /* a captain that starts where somebody is, from them */
#define NEAR_MOST         110
#define RESTART_SPAWN_MS  2000
#define REPORT_MS         125      /* a stock client scraping another ship */
/* The push between ships in contact goes by the length of a frame, and hurts
 * when frames are long. A bot that is held up must not hit harder for it. */
#define WRECK_GONE_MS     500      /* a wreck is gone this long after it burned out */
#define RESPAWN_ID_STEP   BC_SHIP_NUMBER_STEP

typedef struct {
    bot_client_t net;
    rc_world_t   world;
    bot_ship_t   ship;
    int  class_index;
    bc_vec3_t start;
    bool placed;              /* start was asked for, so it stays there */
    bool flying;              /* has a live ship in the game */
    bool round_over;
    bool spawn_due;
    u32  spawn_at_ms;
    int  spawns;
    int  ids;               /* object ids used up, or passed over for being taken */
    u32  update_ms, full_ms;
    u32  report_ms[RC_MAX_SHIPS];   /* last collision reported, per other ship */
    bool touching[RC_MAX_SHIPS];    /* in contact with that ship last time */
    u32  wreck_until_ms;            /* its wreck burns until then; 0 = none */
    int  moves[RC_MAX_SHIPS];       /* its transform_updates when last looked at */
    u32  moved_ms[RC_MAX_SHIPS];    /* when it was last told to be somewhere */
    bot_cloak_t cloaks[RC_MAX_SHIPS];
    u32  died_ms[RC_MAX_SHIPS];     /* 0 = alive */
    int  made[RC_MAX_SHIPS];        /* the ship that is the time of */
    int  follow_id;           /* number of the player who gave the order, or -1 */
    char target[34];          /* only this player's ship, if set */
    int  power;               /* all power sliders, percent; 0 = as they are */
    int  shown_hull;          /* last hull percentage printed */
    bot_state_t shown_state;
    u32  closed_ms;           /* since when out of the game, as a captain; 0 = not */
    int  tries;               /* to get back in, without success */
    bot_mind_t mind;          /* with --mind */
    int  deck[BC_MAX_SHIPS];  /* with --deck: the ships, shuffled */
    int  dealt;               /* of them */
    int  deck_side;           /* the side the deck was made for */
    int  systems[BC_MAX_PLACES];    /* the maps it was told together, its own last: */
    int  system_count;              /* more than one with the server's --all-maps */
    u32  system_ms;
    bot_stay_t stay;
    u32  shields_seen;          /* the sum of its shields when last looked at */
    u32  warp_ms;               /* since when it is in warp, 0 = not */
    u32  warp_due_ms;           /* with --warps: when next, 0 = not set */
    u8   warp_to;
    bc_vec3_t warp_out;         /* where it comes out */
    bool cloak_told;          /* the cloak as the last full update had it */
    int  shown_move;
    u64  died_trace;            /* of the packet that showed its ship lost */
    u32  died_conn;
    u32  told_view[RC_MAX_SHIPS];   /* telemetry: the view of each as last told */
    int          team;           /* -1: none, or not picked yet */
} bot_t;

static bc_game_registry_t g_reg;
static bot_answers_t      g_answers;
static bot_t              g_bots[MAX_BOTS];
static int                g_bot_count = 1;
static const char        *g_data = "data/vanilla-1.1";
static int                g_spacing = 20;       /* between bots without a place */
static int                g_team = -1;
static bool               g_teams;          /* a team mission: each picks its side */
static const char        *g_side0 = "";     /* side 0 flies this faction's ships only */
static int                g_ack_for = 0;        /* seconds; 0 = always */
static int                g_contacts = 1;       /* points in a collision report */
static int                g_respawn_sec = 10;
static volatile sig_atomic_t g_stop = 0;
static const char        *g_orders = NULL;      /* the file a bot is told things in */
#define ORDERS_MS 1000u          /* as often as the stock client's pilot looks */

static bot_orders_t g_order;
static long         g_order_done;    /* the number of the last one carried out */
static u32          g_orders_ms;
static bool               g_mind = false;       /* the bots decide for themselves */
static bool               g_finish = false;     /* captains stay on a target until it is down */
static bool               g_deck = false;       /* and take another ship each time */
static int                g_warps = 0;        /* --warps, in seconds, 0 = off */
static bool               g_captain = false;    /* the server's own, which comes back */
/* A captain that falls out tries again after this long, and the program ends when one
 * has tried so often without getting in: the server is gone, or wants a new one. */
#define REJOIN_MS      10000u
#define REJOIN_TRIES   6
static int                g_seed = 1;
static f32                g_rate = 1.0f;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

static void sleep_ms(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

/* --- Orders --- */

static bool is_our_slot(int slot)
{
    for (int i = 0; i < g_bot_count; i++)
        if (g_bots[i].net.state == BOT_IN_GAME && g_bots[i].net.slot == slot)
            return true;
    return false;
}

static void on_chat(bot_t *b, const u8 *payload, int len)
{
    bc_chat_event_t ev;
    char text[sizeof(ev.message)], whom[34];
    bot_behavior_t behavior;
    if (!bc_parse_chat_message(payload, len, &ev)) return;
    int sender = (int)ev.sender_id;
    for (int i = 0; i < g_bot_count; i++)
        if (g_bots[i].net.state == BOT_IN_GAME && g_bots[i].net.wire_slot == sender) return;
    int n = ev.message_len < (int)sizeof(text) - 1 ? ev.message_len
                                                   : (int)sizeof(text) - 1;
    memcpy(text, ev.message, (size_t)n);
    text[n] = '\0';

    if (!bot_parse_order(text, b->net.name, &behavior, whom)) return;
    snprintf(b->target, sizeof(b->target), "%s", whom);
    b->ship.behavior = behavior;
    b->ship.home = b->ship.st.pos;
    b->follow_id = sender;
    for (int i = 0; text[i]; i++)               /* one order, one line */
        if ((unsigned char)text[i] < ' ' || text[i] == 127) text[i] = ' ';
    LOG_INFO("bot", "%s: order \"%s\" from player %d", b->net.name, text, sender);
}

/* --- World --- */

static rc_ship_t *own_ship(bot_t *b)
{
    return b->spawns > 0 ? rc_find_ship(&b->world, b->ship.st.object_id) : NULL;
}

/* Keep the time of each ship's last position and of its end. */
static void watch_ships(bot_t *b, u32 now)
{
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!s->present || b->moves[i] != s->transform_updates) {
            b->moves[i] = s->transform_updates;
            b->moved_ms[i] = now;
        }
        if (!s->present || !s->exploding || b->made[i] != s->made) b->died_ms[i] = 0;
        b->made[i] = s->made;
        if (s->present && s->exploding && b->died_ms[i] == 0) b->died_ms[i] = now;
    }
}

static bool fully_cloaked(const bot_t *b, const rc_ship_t *s, u32 now)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, s->species);
    return bot_fully_cloaked(&b->cloaks[s - b->world.ships], now,
                             cls ? cls->cloak_time : 0.0f);
}

/* Where a ship is now. Between updates it is taken to fly on, as every client
 * does with the ships of others; two ships would otherwise meet at different
 * times for each of them. */
static bot_obstacle_t as_obstacle(const bot_t *b, const rc_ship_t *s, u32 now)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, s->species);
    bot_obstacle_t o;
    o.pos = (bc_vec3_t){ s->pos[0], s->pos[1], s->pos[2] };
    o.vel = (bc_vec3_t){ s->fwd[0] * s->speed, s->fwd[1] * s->speed,
                         s->fwd[2] * s->speed };
    f32 since = (f32)(now - b->moved_ms[s - b->world.ships]) / 1000.0f;
    if (since > 0.5f) since = 0.5f;
    o.pos = bc_vec3_add(o.pos, bc_vec3_scale(o.vel, since));
    o.radius = cls ? bot_hull_reach(cls) : 1.0f;
    o.size = cls ? cls->radius : 1.0f;
    o.mass = cls ? cls->mass : 100.0f;
    o.cls = cls;
    o.fwd = (bc_vec3_t){ s->fwd[0], s->fwd[1], s->fwd[2] };
    o.up = (bc_vec3_t){ s->up[0], s->up[1], s->up[2] };
    return o;
}

static bc_world_t g_map;         /* of the system being played; empty without data */

/* The region this bot's ship is in, "" without data. */
static const char *here(const bot_t *b)
{
    if (b->warp_ms) return "-";         /* in warp, where nobody else is */
    return bc_world_place_name(&g_map, b->ship.st.place);
}

/* The ship it was told to go for. Otherwise that of whoever gave the order, else
 * the nearest one not ours; a bot that attacks goes for any enemy, ours too. */
static const rc_ship_t *pick_target(const bot_t *b)
{
    const rc_ship_t *best = NULL;
    f32 best_dist = 0.0f;
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!s->present || s->exploding || s->id == b->ship.st.object_id) continue;
        if (rc_elsewhere(s, here(b))) continue;      /* not followed through a warp */
        if (b->target[0]) {
            if (bot_same_word(s->name, b->target)) return s;
            continue;
        }
        if (bot_client_holds(&b->net, s->id)) continue;
        /* s->team is the create message's byte, the player's number. */
        if (s->team == b->follow_id) return s;
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, s->species);
        bool mate = b->team >= 0 ? !bot_is_enemy(&b->world, s, cls, b->team)
                                 : s->team == b->ship.st.team_id;
        if (b->ship.behavior == BOT_ATTACK ? mate : is_our_slot(s->owner)) continue;
        f32 d = bc_vec3_dist(b->ship.st.pos,
                             (bc_vec3_t){ s->pos[0], s->pos[1], s->pos[2] });
        if (!best || d < best_dist) { best = s; best_dist = d; }
    }
    return best;
}

/* A torpedo on its way to us: the captain hears of it from where it came. */
static void on_torpedo(bot_t *b, const u8 *payload, int len)
{
    bc_torpedo_event_t ev;
    if (!b->flying || !bc_parse_torpedo_fire(payload, len, &ev) || !ev.has_target ||
        ev.target_id != b->ship.st.object_id)
        return;
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (s->present && ev.shooter_id > s->id && ev.shooter_id - s->id < RESPAWN_ID_STEP)
            bot_mind_threat(&b->mind, (bc_vec3_t){ s->pos[0], s->pos[1], s->pos[2] });
    }
}

/* A map it was told. Those that come at once are all there together; one that comes
 * later is that of a new round, and the only one. */
static void note_system(bot_t *b, int system, u32 now)
{
    if (b->system_count && now - b->system_ms > TOGETHER_MS) b->system_count = 0;
    b->system_ms = now;
    int n = 0;
    for (int i = 0; i < b->system_count; i++)
        if (b->systems[i] != system) b->systems[n++] = b->systems[i];
    if (n < BC_MAX_PLACES) b->systems[n++] = system;
    b->system_count = n;
}

static void take_message(void *ctx, const u8 *payload, int len)
{
    bot_t *b = (bot_t *)ctx;
    u32 now = bc_ms_now();

    if (payload[0] == BC_MSG_RESTART) {
        LOG_INFO("bot", "%s: game restarted", b->net.name);
        for (int i = 0; i < RC_MAX_SHIPS; i++) b->world.ships[i].present = false;
        /* Everybody is on no side until they say again, as they do with their next
         * ship (the original's RestartGame). */
        memset(b->world.team_of, 0, sizeof(b->world.team_of));
        b->wreck_until_ms = 0;
        b->flying = false;
        b->died_trace = 0;              /* a loss not yet told goes with the ship */
        b->died_conn = 0;
        b->round_over = false;
        b->spawn_due = true;
        /* A seat's stock client has its ship at once, and the game goes by who
         * was there first. */
        b->spawn_at_ms = now + (g_orders ? 0u : RESTART_SPAWN_MS);
        return;
    }
    if (payload[0] == BC_MSG_END_GAME) {
        LOG_INFO("bot", "%s: game over", b->net.name);
        b->round_over = true;
        /* A player's game deletes every ship and torpedo here, its own with them
         * (ClearShips in MissionShared.py): from now until the restart it has
         * nothing to fly, fire, bump or bring back. */
        for (int i = 0; i < RC_MAX_SHIPS; i++) b->world.ships[i].present = false;
        b->flying = false;
        b->died_trace = 0;
        b->died_conn = 0;
        b->wreck_until_ms = 0;          /* deleted with every ship */
        b->spawn_due = false;
        return;
    }
    if (payload[0] == BC_MSG_MISSION_INIT && len >= 3) note_system(b, payload[2], now);
    if (payload[0] == BC_MSG_MISSION_INIT && b->spawns == 0) {
        b->spawn_due = true;
        b->spawn_at_ms = now + FIRST_SPAWN_MS;
    }
    if (payload[0] == BC_MSG_CHAT) on_chat(b, payload, len);
    if (g_mind && payload[0] == BC_OP_TORPEDO_FIRE) on_torpedo(b, payload, len);

    int bad = b->world.malformed;
    rc_on_message(&b->world, payload, len);
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        bot_cloak_told(&b->cloaks[i], s->present ? s->id : -1, s->cloak_bit, now);
    }
    if (b->world.malformed > bad && bad == 0) {
        char hex[3 * 64 + 1] = "";
        for (int i = 0; i < len && i < 64; i++)
            snprintf(hex + 3 * i, sizeof(hex) - (size_t)(3 * i), " %02X", payload[i]);
        LOG_WARN("bot", "%s: could not decode a message (opcode 0x%02X, "
                 "%d bytes):%s", b->net.name, payload[0], len, hex);
    }
}

static void on_message(void *ctx, const u8 *payload, int len)
{
    bot_t *b = (bot_t *)ctx;
    take_message(ctx, payload, len);
    /* The death is told at the bot's next step: keep what showed it. */
    if (b->flying && !b->died_trace) {
        const rc_ship_t *me = own_ship(b);
        if (!me || me->exploding) bc_tel_cause_get(&b->died_trace, &b->died_conn);
    }
}

/* How a mod's ship tells its health: its systems are in the mod's own order. */
static const char *mod_layout(u8 species)
{
    static char layout[2 * BC_SS_MAX_ENTRIES + 1];
    return bot_health_layout(bc_registry_find_ship(&g_reg, species), layout, sizeof(layout))
         ? layout : NULL;
}

/* What a bot knows before a game tells it anything. */
static void world_anew(bot_t *b)
{
    memset(&b->world, 0, sizeof(b->world));
    if (g_reg.modded) b->world.layout = mod_layout;
}

/* --- Tracking --- */

static const f32 (*health_table(const rc_ship_t *s, const bc_ship_class_t *cls,
                                f32 *hull))[1 + BC_SS_MAX_CHILDREN]
{
    static f32 pct[BC_SS_MAX_ENTRIES][1 + BC_SS_MAX_CHILDREN];
    *hull = BC_TRACK_UNKNOWN;
    if (!cls) return NULL;
    for (int e = 0; e < cls->ser_list.count; e++) {
        const bc_ss_entry_t *entry = &cls->ser_list.entries[e];
        bool seen = e < RC_MAX_ENTRIES && s->entry_seen[e];
        for (int c = 0; c <= entry->child_count; c++)
            pct[e][c] = seen && c <= RC_MAX_CHILDREN
                      ? (f32)s->entry_cond[e][c] * 100.0f / 255.0f
                      : BC_TRACK_UNKNOWN;
        if (entry->hp_index == bc_ship_hull_index(cls))
            *hull = pct[e][0];
    }
    return (const f32 (*)[1 + BC_SS_MAX_CHILDREN])pct;
}

static void track_ship(const bot_t *b, const rc_ship_t *s, const char *kind,
                       const char *detail)
{
    char source[48];
    f32 shields[BC_MAX_SHIELD_FACINGS];
    bc_track_row_t row;
    if (!bc_track_active()) return;
    memset(&row, 0, sizeof(row));
    snprintf(source, sizeof(source), "bot:%s", b->net.name);
    row.source = source;
    row.kind = kind;
    row.ship_id = s->id;
    row.name = s->name;
    row.cls = bc_registry_find_ship(&g_reg, s->species);
    row.pos = (bc_vec3_t){ s->pos[0], s->pos[1], s->pos[2] };
    row.speed = s->speed;
    row.systems = health_table(s, row.cls, &row.hull);
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
        shields[f] = (f32)s->shields[f] * 100.0f / 255.0f;
    if (s->shields_seen) row.shields = shields;
    row.detail = detail;
    bc_track_write(&row);
}

/* All bots are told the same things, so one of them speaks for the group. */
static void track_world(void)
{
    static rc_ship_t before[RC_MAX_SHIPS];
    for (int i = 0; i < g_bot_count; i++) {
        bot_t *b = &g_bots[i];
        if (b->net.state != BOT_IN_GAME) continue;
        for (int n = 0; n < RC_MAX_SHIPS; n++) {
            const rc_ship_t *s = &b->world.ships[n];
            const rc_ship_t *old = &before[n];
            bool same = s->present && old->present && s->id == old->id;
            if (old->present && !same && !old->exploding)
                track_ship(b, old, "death", "removed from the game");
            if (s->present && !same) track_ship(b, s, "spawn", NULL);
            if (same && s->exploding && !old->exploding)
                track_ship(b, s, "death", "exploding");
            if (s->present) track_ship(b, s, "ship", NULL);
            before[n] = *s;
        }
        return;
    }
}

/* --- One bot --- */

/* The map to play, its own places first; with every map at once the others' after it. */
static void load_maps(const bot_t *b, int system)
{
    static int loaded, others;
    const int more = b->system_count > 1 ? b->system_count - 1 : 0;
    if (loaded == system && others == more) return;
    loaded = system;
    others = more;
    bool damaged;                       /* it is empty then, as without data */
    if (!bc_world_load(&g_map, g_data, system, &damaged)) return;
    for (int i = 0; i < b->system_count; i++)
        if (b->systems[i] != system &&
            !bc_world_add(&g_map, g_data, b->systems[i] == BC_STATIONS_SYSTEM
                          ? BC_STATION_SYSTEMS : b->systems[i], &damaged) &&
            damaged) {
            bc_world_load(&g_map, g_data, system, &damaged);    /* then only its own */
            return;
        }
}

/* Move a bot that nobody gave a place out of a planet, a sun or a rock. The whole row
 * is the step, so that no two bots end up in one place. */
static void find_start(bot_t *b, const bc_ship_class_t *cls)
{
    if (b->placed) return;
    for (int i = 0; i < 100 && !bc_world_is_free(&g_map, 0, b->start, cls->radius); i++)
        b->start.x -= (f32)(g_bot_count * g_spacing);
}

static bool every_map(const bot_t *b) { return g_mind && !b->placed && b->system_count > 1; }

static bool is_person(const rc_ship_t *s)
{
    return s->present && !s->exploding && s->team != 0xFF && !is_our_slot(s->owner);
}

/* The place a person is in, or with a warp on the way to if that counts; -1 for none. */
static int place_of(const rc_ship_t *s, bool bound)
{
    const char *region = strcmp(s->region, "warp") != 0 ? s->region : bound ? s->bound : "";
    return bc_world_place(&g_map, region, (int)strlen(region));
}

/* This many captains are to stay where everybody starts: who begins again there is to
 * find somebody. */
static int keepers(void) { return g_bot_count / 4; }

static bot_crowd_t crowd_without(const bot_t *me, bool bound)
{
    bot_crowd_t crowd;
    memset(&crowd, 0, sizeof(crowd));
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &me->world.ships[i];
        const int place = is_person(s) ? place_of(s, bound) : -1;
        if (place >= 0) crowd.people[place]++;
    }
    for (int i = 0; i < g_bot_count; i++) {
        const bot_t *b = &g_bots[i];
        const u8 place = b->warp_ms ? b->warp_to : b->ship.st.place;
        if (b != me && b->flying && place < BC_MAX_PLACES) crowd.captains[place]++;
    }
    return crowd;
}

/* Whether a ship can be there: the server refuses one that is not. False for what is no
 * number as well. */
static bool in_bounds(bc_vec3_t at)
{
    return fabsf(at.x) < BC_POS_LIMIT && fabsf(at.y) < BC_POS_LIMIT &&
           fabsf(at.z) < BC_POS_LIMIT;
}

/* A free spot near one of the people in a place: clear of the planets and rocks, of the
 * ships there and of a station's hull. */
static bool spot_near(bot_t *b, const bc_ship_class_t *cls, int place, bc_vec3_t *spot)
{
    const rc_ship_t *there[RC_MAX_SHIPS];
    int count = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++)
        if (is_person(&b->world.ships[i]) && place_of(&b->world.ships[i], true) == place)
            there[count++] = &b->world.ships[i];
    if (!count) return false;
    const rc_ship_t *who = there[bot_mind_roll(&b->mind, count)];
    const f32 *at = strcmp(who->region, "warp") == 0 ? who->arrives : who->pos;
    const u32 now = bc_ms_now();
    bot_obstacle_t ships[RC_MAX_SHIPS];
    int n = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++)
        if (b->world.ships[i].present && place_of(&b->world.ships[i], false) == place)
            ships[n++] = as_obstacle(b, &b->world.ships[i], now);
    for (int i = 0; i < 100; i++) {
        const bc_vec3_t way = {
            (f32)(bot_mind_roll(&b->mind, 201) - 100), (f32)(bot_mind_roll(&b->mind, 201) - 100),
            (f32)(bot_mind_roll(&b->mind, 61) - 30) + 0.5f };
        const f32 away = (f32)(NEAR_LEAST + bot_mind_roll(&b->mind, NEAR_MOST - NEAR_LEAST));
        *spot = bc_vec3_add((bc_vec3_t){ at[0], at[1], at[2] },
                            bc_vec3_scale(bc_vec3_normalize(way), away));
        if (in_bounds(*spot) && bc_world_is_free(&g_map, (u8)place, *spot, cls->radius) &&
            bot_start_free(*spot, bot_hull_reach(cls), ships, n))
            return true;
    }
    return false;
}

/* With every map at once a captain's next ship starts where people are, near one of
 * them. 0 is where everybody starts, and *start is left alone. */
static u8 where_people_are(bot_t *b, const bc_ship_class_t *cls, bc_vec3_t *start)
{
    if (!every_map(b)) return 0;
    const bot_crowd_t crowd = crowd_without(b, true);
    if (crowd.captains[0] < keepers()) return 0;
    const int place = bot_warp_choose(&crowd, g_map.place_count, bot_mind_roll(&b->mind, 1000));
    bc_vec3_t spot;
    if (place <= 0 || !spot_near(b, cls, place, &spot)) return 0;
    *start = spot;
    return (u8)place;
}

/* A captain that was given no place starts as a player's ship does. */
static bool starts_as_a_player(const bot_t *b) { return g_captain && g_mind && !b->placed; }

/* One of the original's numbers about the middle: -100 to 99. */
static f32 about(bot_t *b) { return (f32)(bot_mind_roll(&b->mind, 200) - 100); }

static bool free_start(bc_vec3_t at, const bc_ship_class_t *cls,
                       const bot_obstacle_t *there, int ships)
{
    return bc_world_is_free(&g_map, 0, at, cls->radius * 1.25f) &&
           bot_start_free(at, bot_hull_reach(cls), there, ships);
}

/* The original's place for a new ship (FindGoodLocation in MissionMenusShared.py):
 * anywhere within 100 of the middle on each axis that is free, and when 50 tries find
 * nothing, on from the last by one drawn step until it is free. */
static bc_vec3_t a_players_place(bot_t *b, const bc_ship_class_t *cls,
                                 const bot_obstacle_t *there, int ships)
{
    bc_vec3_t at = { 0.0f, 0.0f, 0.0f };
    for (int i = 0; i < 50; i++) {
        at = (bc_vec3_t){ about(b), about(b), about(b) };
        if (free_start(at, cls, there, ships)) return at;
    }
    bc_vec3_t step;
    do step = bc_vec3_scale((bc_vec3_t){ about(b), about(b), about(b) }, 0.1f);
    while (bc_vec3_len(step) <= 1.0f);
    for (int i = 0; i < 1000 && !free_start(at, cls, there, ships); i++)
        at = bc_vec3_add(at, step);
    return at;          /* if not free even so, bot_start_clear() finds somewhere */
}

/* A player's ship appears turned any way (RandomOrientation). */
static void turn_as_a_player(bot_t *b)
{
    u32 parts[3];
    for (int i = 0; i < 3; i++) parts[i] = (u32)bot_mind_roll(&b->mind, 2000);
    const f32 angle = (f32)bot_mind_roll(&b->mind, 10000) * (6.2831853f / 10000.0f);
    bc_ship_state_t *st = &b->ship.st;
    bc_random_orientation(parts, angle, &st->fwd, &st->up);
    bc_axes_to_quat(st->fwd, st->up, st->quat);
    bc_ship_place(st, st->pos.x, st->pos.y, st->pos.z);      /* told as turned */
}

static bool g_named_only;               /* --deck with --ship: those ships and no others */
static bool g_named[BC_MAX_SHIPS];

/* What is dealt to one side; the count. */
static int deck_ships(int side, int *all)
{
    const int n = bot_menu_ships(&g_reg, g_side0, side, all);
    int kept = 0;
    for (int i = 0; i < n; i++)
        if (!g_named_only || g_named[all[i]]) all[kept++] = all[i];
    return kept;
}

/* The next ship of the captain's deck, not one another of this program's is flying. */
static void deal(bot_t *b)
{
    int all[BC_MAX_SHIPS];
    bool taken[BC_MAX_SHIPS] = { false };
    const int n = deck_ships(b->team, all);
    if (n == 0) return;
    if (b->deck_side != b->team) b->dealt = 0;     /* other ships: a new deck */
    b->deck_side = b->team;
    for (int i = 0; i < g_bot_count; i++)
        if (&g_bots[i] != b && g_bots[i].flying) taken[g_bots[i].class_index] = true;
    b->class_index = bot_deal(&b->mind, b->deck, all, n, &b->dealt, taken);
}

/* This captain's side: by its place among those flown here, and for an odd one out by
 * the people this one has been told of. */
static int side_for(const bot_t *b)
{
    int people[2] = { 0, 0 };
    for (int n = 0; n < 256; n++) {
        if (!b->world.team_of[n]) continue;
        bool ours = false;
        for (int i = 0; i < g_bot_count; i++)
            ours = ours || (g_bots[i].net.state == BOT_IN_GAME &&
                            g_bots[i].net.wire_slot == n);
        if (!ours) people[b->world.team_of[n] - 1]++;
    }
    return bot_side((int)(b - g_bots), g_bot_count, people);
}

static void spawn(bot_t *b, u32 now)
{
    b->team = g_teams ? side_for(b) : g_team;      /* before the ship, which goes by it */
    if (g_deck) deal(b);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, b->class_index);
    u8 msg[512];
    const int sys = b->net.system_index;
    load_maps(b, sys);
    find_start(b, cls);
    bc_vec3_t wanted = b->start;
    const u8 place = where_people_are(b, cls, &wanted);
    const char *region = bc_world_place_name(&g_map, place);

    rc_ship_t *old = own_ship(b);
    if (old) old->present = false;

    /* A stock client ignores an object id it has seen before. */
    i32 id;
    do {        /* until it is nobody's: the starbase has one of the first player's */
        /* A captain goes on where the server says its seat's numbers ended. */
        id = bc_ship_number(b->net.slot, b->net.first_id, b->ids++, RESPAWN_ID_STEP);
    } while (rc_find_ship(&b->world, id));
    /* A place given or found may be where a station is, which in a new round is not
     * where it was. */
    bot_obstacle_t there[RC_MAX_SHIPS + MAX_BOTS];
    int ships = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++)
        if (b->world.ships[i].present && !rc_elsewhere(&b->world.ships[i], region))
            there[ships++] = as_obstacle(b, &b->world.ships[i], now);
    /* The other captains of this program: they make their ships at one time, before
     * any of them is told of another's. */
    for (int i = 0; i < g_bot_count; i++) {
        const bot_t *o = &g_bots[i];
        if (o == b || !o->flying || o->ship.st.place != place) continue;
        const bc_ship_class_t *its = bc_registry_get_ship(&g_reg, o->class_index);
        if (!its) continue;
        there[ships++] = (bot_obstacle_t){ o->ship.st.pos, { 0.0f, 0.0f, 0.0f },
            bot_hull_reach(its), its->radius, its->mass, its, o->ship.st.fwd, o->ship.st.up };
    }
    if (place == 0 && starts_as_a_player(b)) wanted = a_players_place(b, cls, there, ships);
    bc_vec3_t start = bot_start_clear(wanted, bot_hull_reach(cls), there, ships);
    /* The create's third byte is the player's number; a team is told on its own. */
    bot_ship_init(&b->ship, cls, b->class_index, id, b->net.slot, b->net.wire_slot,
                  start);
    b->ship.st.place = place;
    if (starts_as_a_player(b)) turn_as_a_player(b);
    memset(&b->stay, 0, sizeof(b->stay));
    b->shields_seen = 0;
    b->warp_ms = 0;
    if (b->team >= 0) {
        int t = bc_build_team_message(msg, sizeof(msg), b->net.wire_slot, (u8)b->team);
        if (t > 0) bot_client_send(&b->net, msg, t, true);
    }
    for (u8 kind = 0; kind < BC_MAX_AMMO_TYPES; kind++)
        b->ship.kinds[kind] = bc_registry_get_torpedo(&g_reg, cls, kind);
    b->ship.torpedo = b->ship.kinds[0];
    memset(b->touching, 0, sizeof(b->touching));
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "pulse_weapon") != 0) continue;
        const bc_projectile_def_t *bolt =
            bc_registry_find_projectile(&g_reg, cls->subsystems[i].projectile);
        if (bolt) {
            b->ship.pulse_speed = bolt->launch_speed;
            b->ship.pulse_lifetime = bolt->lifetime;
        }
    }
    bot_mind_new_ship(&b->mind);
    b->cloak_told = false;

    int n = bot_build_spawn(&b->ship, b->net.name, region[0] ? region : bot_region(&g_map, sys),
                            msg, sizeof(msg));
    if (n < 0 || !bot_client_send(&b->net, msg, n, true)) {
        LOG_ERROR("bot", "%s: could not send the ship", b->net.name);
        b->spawn_at_ms = now + 1000;
        return;
    }
    rc_on_message(&b->world, msg, n);
    if (b->power > 0) {
        n = bot_build_power(&b->ship, b->net.host_time +
                            (f32)(now - b->net.host_time_ms) / 1000.0f, b->power, msg,
                            sizeof(msg));
        if (n > 0) bot_client_send(&b->net, msg, n, true);
    }
    b->spawn_due = false;
    b->spawns++;
    b->flying = true;
    b->wreck_until_ms = 0;
    bot_orders_new_ship(&g_order);
    b->update_ms = now - UPDATE_MS;
    b->full_ms = now - FULL_UPDATE_MS;
    b->shown_hull = 100;
    LOG_INFO("bot", "%s: %s 0x%08X at (%.0f, %.0f, %.0f)%s%s, player %d, "
             "facing (%.2f, %.2f, %.2f)",
             b->net.name, cls->name, (unsigned)id, (double)start.x,
             (double)start.y, (double)start.z, place ? " in " : "", place ? region : "",
             b->net.slot, (double)b->ship.st.fwd.x, (double)b->ship.st.fwd.y,
             (double)b->ship.st.fwd.z);
}

static void emit(void *ctx, const u8 *msg, int len)
{
    bot_t *b = (bot_t *)ctx;
    u8 timed[128];
    if (msg[0] == BC_OP_STATE_UPDATE && len >= 9 && len <= (int)sizeof(timed)) {
        f32 time = b->net.host_time +
                   (f32)(bc_ms_now() - b->net.host_time_ms) / 1000.0f;
        memcpy(timed, msg, (size_t)len);
        memcpy(timed + 5, &time, sizeof(time));
        msg = timed;
    }
    bot_client_send(&b->net, msg, len, true);
    if (msg[0] == BC_OP_TORPEDO_FIRE)
        LOG_DEBUG("bot", "%s: torpedo %d", b->net.name, b->ship.torpedoes_fired + 1);
}

/* What we were told about our own ship decides which weapons still work. */
static void learn_health(bot_t *b, const rc_ship_t *me)
{
    const bc_ss_list_t *list = &b->ship.cls->ser_list;
    for (int e = 0; e < list->count && e < RC_MAX_ENTRIES; e++) {
        const bc_ss_entry_t *entry = &list->entries[e];
        if (!me->entry_seen[e]) continue;
        for (int c = 0; c <= entry->child_count && c <= RC_MAX_CHILDREN; c++) {
            int slot = c == 0 ? entry->hp_index : entry->child_hp_index[c - 1];
            f32 max;
            if (slot >= 0 && slot < BC_MAX_SUBSYSTEMS &&
                bc_ship_part(b->ship.cls, slot, &max))
                b->ship.st.subsystem_hp[slot] =
                    max * (f32)me->entry_cond[e][c] / 255.0f;
        }
    }
}

static void fight(bot_t *b, const rc_ship_t *me, const rc_ship_t *target, u32 now,
                  f32 dt)
{
    bot_target_t aim;
    if (b->ship.behavior != BOT_ATTACK) target = NULL;
    if (target) {
        aim.object_id = target->id;
        aim.cls = bc_registry_find_ship(&g_reg, target->species);
        bot_obstacle_t at = as_obstacle(b, target, now);
        aim.pos = at.pos;
        aim.vel = at.vel;
        aim.fwd = (bc_vec3_t){ target->fwd[0], target->fwd[1], target->fwd[2] };
        aim.up = (bc_vec3_t){ target->up[0], target->up[1], target->up[2] };
        aim.cloaked = fully_cloaked(b, target, now);
    }
    int held = b->ship.phasers_held;
    learn_health(b, me);
    bot_ship_fire(&b->ship, target ? &aim : NULL, dt, emit, b);
    if (b->ship.phasers_held > held)
        LOG_INFO("bot", "%s: phasers on %s", b->net.name, target->name);
}

/* Let the captain decide, fly and fire. */
static void think(bot_t *b, const rc_ship_t *me, u32 now, f32 dt)
{
    bot_contact_t others[RC_MAX_SHIPS];
    bot_self_t self;
    int count = 0;
    f32 hull;
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!s->present || s == me || s->exploding || rc_elsewhere(s, here(b))) continue;
        bot_obstacle_t at = as_obstacle(b, s, now);
        bot_contact_t *c = &others[count++];
        c->ship.object_id = s->id;
        c->ship.cls = at.cls;
        c->ship.pos = at.pos;
        c->ship.vel = at.vel;
        c->ship.fwd = at.fwd;
        c->ship.up = at.up;
        c->ship.cloaked = fully_cloaked(b, s, now);
        c->radius = at.radius;
        /* The class's radius, as the server has it, not the reach of the hull. */
        c->nebula_far = bc_world_seen_distance(&g_map, b->ship.st.place, b->ship.st.pos, at.pos) -
                        bc_vec3_dist(b->ship.st.pos, at.pos);
        c->in_nebula = bc_world_in_nebula(&g_map, b->ship.st.place, at.pos, at.size) ||
                       bc_world_in_nebula(&g_map, b->ship.st.place, b->ship.st.pos,
                                          b->ship.cls->radius);
        f32 its_hull, sum = 0.0f;
        health_table(s, at.cls, &its_hull);
        c->hull = its_hull >= 0.0f ? its_hull / 100.0f : 1.0f;
        for (int f = 0; f < 6; f++) sum += (f32)s->shields[f];
        c->shields = s->shields_seen ? sum / (6.0f * 255.0f) : 1.0f;
        c->enemy = bot_is_enemy(&b->world, s, at.cls, b->team);
        c->held = bot_client_holds(&b->net, s->id);
    }
    health_table(me, b->ship.cls, &hull);
    self.hull = hull >= 0.0f ? hull / 100.0f : -1.0f;
    for (int f = 0; f < 6; f++)
        self.shields[f] = me->shields_seen ? (f32)me->shields[f] / 255.0f : -1.0f;

    int held = b->ship.phasers_held, moves = b->mind.move_count;
    learn_health(b, me);
    const bot_contact_t *target = bot_mind_tick(&b->mind, &b->ship, &self, others,
                                                count, dt, emit, b);
    bot_mind_tell(&b->mind, b->net.slot, b->net.name, moves);
    if (b->mind.move_count > moves && (int)b->mind.move != b->shown_move) {
        b->shown_move = (int)b->mind.move;
        LOG_DEBUG("bot", "%s: %s", b->net.name, bot_move_name(b->mind.move));
    }
    if (b->ship.phasers_held > held && target)
        LOG_DEBUG("bot", "%s: phasers on 0x%08X", b->net.name,
                  (unsigned)target->ship.object_id);
}

/* --- A scene's orders --- */

static int seen_ships(bot_t *b, u32 now, bot_seen_t *seen)
{
    int count = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!s->present || s->exploding || s->id == b->ship.st.object_id ||
            rc_elsewhere(s, here(b))) continue;
        bot_obstacle_t at = as_obstacle(b, s, now);
        bot_seen_t *x = &seen[count++];
        x->name = s->name;
        x->ship.object_id = s->id;
        x->ship.cls = at.cls;
        x->ship.pos = at.pos;
        x->ship.vel = at.vel;
        x->ship.fwd = at.fwd;
        x->ship.up = at.up;
        x->ship.cloaked = fully_cloaked(b, s, now);
    }
    return count;
}

/* Each line of the file is a number and an order; each new number is done once. */
static void read_orders(bot_t *b, u32 now)
{
    if (now - g_orders_ms < ORDERS_MS) return;
    g_orders_ms = now;
    FILE *f = fopen(g_orders, "r");
    if (!f) return;
    char line[256];
    while (!g_stop && fgets(line, sizeof(line), f)) {
        char *end = strchr(line, '\n'), *words;
        if (!end) {
            if (strlen(line) < sizeof(line) - 1) break;     /* not all written yet */
            /* Longer than any order: passed over, or it would hold up all after it. */
            int ch;
            while ((ch = fgetc(f)) != '\n' && ch != EOF) { }
            if (ch == EOF) break;
            long no = strtol(line, &words, 10);
            if (words == line || no <= g_order_done) continue;
            g_order_done = no;
            printf("order %ld failed\n", no);
            fflush(stdout);
            continue;
        }
        *end = '\0';
        if (end > line && end[-1] == '\r') end[-1] = '\0';
        long n = strtol(line, &words, 10);
        if (words == line || n <= g_order_done) continue;
        g_order_done = n;
        while (*words == ' ') words++;
        bool done = true;
        if (strcmp(words, "quit") == 0) {
            g_stop = 1;
        } else {
            bot_seen_t seen[RC_MAX_SHIPS];
            bool talk = strncmp(words, "chat ", 5) == 0 ||
                        strncmp(words, "teamchat ", 9) == 0;
            bool standing = strncmp(words, "do ", 3) == 0;
            done = (talk || standing || (b->flying && own_ship(b))) &&
                   bot_orders_do(&g_order, &b->ship, words, seen,
                                 seen_ships(b, now, seen), b->net.wire_slot, emit, b);
        }
        printf("order %ld %s\n", n, done ? "done" : "failed");
        fflush(stdout);
        LOG_INFO("bot", "%s: order %ld \"%s\" %s", b->net.name, n, words,
                 done ? "done" : "failed");
    }
    fclose(f);
}

/* Tell the others where our ship is, and what it does. */
static void tell_update(bot_t *b, u32 now)
{
    if ((i32)(now - b->update_ms) < UPDATE_MS) return;
    bool full = (i32)(now - b->full_ms) >= FULL_UPDATE_MS ||
                b->ship.cloak_on != b->cloak_told;
    u8 msg[128];
    f32 time = b->net.host_time + (f32)(now - b->net.host_time_ms) / 1000.0f;
    int n = bot_build_update(&b->ship, time, full, msg, sizeof(msg));
    if (n > 0) bot_client_send(&b->net, msg, n, false);
    b->update_ms = now;
    if (full) {
        b->full_ms = now;
        b->cloak_told = b->ship.cloak_on;
    }
}

/* The way into a warp to a place, out of it at b->warp_out. */
static void start_warp(bot_t *b, int to, u32 now, f32 dt);

/* With --warps: to any other place, people there or not. */
static void warp_about(bot_t *b, u32 now, f32 dt)
{
    bc_ship_state_t *st = &b->ship.st;
    /* A roll has less room than a long wait in ms: it is drawn in tenths of a second. */
    if (!bot_warp_due(&b->warp_due_ms, (u32)g_warps * 1000u,
                      bot_mind_roll(&b->mind, g_warps * 10 + 1) * 100, now) ||
        !bot_warp_able(&b->ship) ||
        bc_world_in_nebula(&g_map, st->place, st->pos, b->ship.cls->radius)) return;
    const int to = (st->place + 1 + bot_mind_roll(&b->mind, g_map.place_count - 1)) %
                   g_map.place_count;
    for (int i = 0; i < 100; i++) {
        b->warp_out = (bc_vec3_t){ about(b), about(b), about(b) };
        if (!bc_world_is_free(&g_map, (u8)to, b->warp_out, b->ship.cls->radius)) continue;
        start_warp(b, to, now, dt);
        return;
    }
}

/* A captain without people around goes to where some are, as a player would: by a warp,
 * which every game shows. */
static void maybe_warp(bot_t *b, const rc_ship_t *me, u32 now, f32 dt)
{
    u32 shields = 0;
    for (int f = 0; f < 6; f++) shields += me->shields[f];
    if (shields < b->shields_seen) b->stay.hurt_ms = now ? now : 1;
    b->shields_seen = shields;

    bc_ship_state_t *st = &b->ship.st;
    bool people_here = false, people = false;
    for (int i = 0; i < RC_MAX_SHIPS && !people_here; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!is_person(s)) continue;
        people = true;
        people_here = place_of(s, false) == st->place;
    }
    if (!people) people_here = true;            /* nobody to go to: it does not wait */
    if (!bot_warp_time_to_go(&b->stay, people_here, bot_mind_roll(&b->mind, 30000), now) ||
        !bot_warp_able(&b->ship) ||
        bc_world_in_nebula(&g_map, st->place, st->pos, b->ship.cls->radius)) return;

    /* Not after somebody who is in warp just now: they may go on at once. */
    const bot_crowd_t crowd = crowd_without(b, false);
    if (st->place == 0 && crowd.captains[0] < keepers()) return;
    const int to = bot_warp_choose(&crowd, g_map.place_count, bot_mind_roll(&b->mind, 1000));
    if (to < 0 || to == st->place || !spot_near(b, b->ship.cls, to, &b->warp_out)) return;
    start_warp(b, to, now, dt);
}

static void start_warp(bot_t *b, int to, u32 now, f32 dt)
{
    bc_ship_state_t *st = &b->ship.st;
    u8 msg[128];
    const char *region = bc_world_place_name(&g_map, (u8)to);
    const int n = bot_build_warp(st->object_id, region, b->warp_out, msg, sizeof(msg));
    if (n <= 0) return;
    bot_ship_fire(&b->ship, NULL, dt, emit, b);          /* lets go of what it holds */
    if (!bot_client_send(&b->net, msg, n, true)) return;
    rc_on_message(&b->world, msg, n);
    b->warp_ms = now ? now : 1;
    b->warp_to = (u8)to;
    st->place = BC_PLACE_WARPING;
    memset(b->touching, 0, sizeof(b->touching));
    LOG_INFO("bot", "%s: warps to %s", b->net.name, region);
}

/* The way through a warp, until the host says where it came out. */
static void go_through_warp(bot_t *b, rc_ship_t *me, u32 now)
{
    bc_ship_state_t *st = &b->ship.st;
    const u32 since = now - b->warp_ms;
    if (since >= WARP_MOVED_MS) {
        st->pos = b->warp_out;
        me->pos[0] = st->pos.x; me->pos[1] = st->pos.y; me->pos[2] = st->pos.z;
        tell_update(b, now);
    }
    if (strcmp(me->region, bc_world_place_name(&g_map, b->warp_to)) != 0 &&
        since < WARP_MOST_MS) return;
    b->warp_ms = 0;
    st->place = b->warp_to;
    memset(&b->stay, 0, sizeof(b->stay));
    b->stay.came_ms = now ? now : 1;
    LOG_INFO("bot", "%s: out of warp in %s", b->net.name, here(b));
}

static void fly(bot_t *b, u32 now, f32 dt)
{
    rc_ship_t *me = own_ship(b);
    if (!me || me->exploding) {
        bc_tel_cause(b->died_trace, b->died_conn);
        LOG_INFO("bot", "%s: destroyed by player %d", b->net.name,
                 me ? (int)me->killer : -1);
        bc_tel_cause(0, 0);
        b->died_trace = 0;
        b->died_conn = 0;
        b->flying = false;
        b->spawn_due = true;
        if (me && me->burn_ms && !b->warp_ms) b->wreck_until_ms = (now + me->burn_ms) | 1u;
        /* Not into its own wreck: the game throws overlapping ships far apart. */
        u32 wait = (u32)g_respawn_sec * 1000u;
        if (me && me->burn_ms + WRECK_GONE_MS > wait) wait = me->burn_ms + WRECK_GONE_MS;
        b->spawn_at_ms = now + wait;
        return;
    }

    watch_ships(b, now);
    if (b->warp_ms) go_through_warp(b, me, now);
    else if (every_map(b) && g_warps) warp_about(b, now, dt);
    else if (every_map(b)) maybe_warp(b, me, now, dt);
    if (b->warp_ms) return;
    const rc_ship_t *target = pick_target(b);
    bot_obstacle_t goal;
    if (target) goal = as_obstacle(b, target, now);
    /* Round the ship it was told to, wherever that goes */
    if (target && b->target[0] && b->ship.behavior == BOT_CIRCLE) b->ship.home = goal.pos;
    bot_obstacle_t around[RC_MAX_SHIPS];
    int count = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        if (!s->present || s == me || rc_elsewhere(s, here(b)) ||
            (s->exploding && now - b->died_ms[i] > s->burn_ms)) continue;
        around[count++] = as_obstacle(b, s, now);
    }
    /* A pilot under orders does not dodge of its own. */
    b->ship.world = g_orders ? NULL : &g_map;
    if (!g_orders) bot_ship_look_out(&b->ship, around, count);
    if (g_orders) {
        bot_seen_t seen[RC_MAX_SHIPS];
        learn_health(b, me);
        bot_orders_tick(&g_order, &b->ship, seen, seen_ships(b, now, seen), dt, emit, b);
    } else if (g_mind) {
        think(b, me, now, dt);
    } else {
        bot_ship_fly(&b->ship, target ? &goal : NULL, dt);
        fight(b, me, target, now, dt);
    }

    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        bool wreck_gone = s->exploding && now - b->died_ms[i] > s->burn_ms;
        if (!s->present || wreck_gone || s == me || rc_elsewhere(s, here(b))) {
            b->touching[i] = false;
            continue;
        }
        bot_obstacle_t other = as_obstacle(b, s, now);
        bot_impact_t hit;
        bool was_touching = b->touching[i];
        if (!bot_ship_bump(&b->ship, &other, &b->touching[i], dt, &hit) ||
            (was_touching && now - b->report_ms[i] < REPORT_MS))
            continue;
        b->report_ms[i] = now;
        u8 report[32];
        int len = bot_build_collision(&b->ship, &hit, g_contacts, report, sizeof(report));
        if (len > 0) bot_client_send(&b->net, report, len, true);
        if (!was_touching)
            LOG_INFO("bot", "%s: hit by %s, force %.2f", b->net.name, s->name,
                     (double)hit.force);
    }

    /* Others learn our position from us, and so does our own view. */
    const bc_ship_state_t *st = &b->ship.st;
    me->pos[0] = st->pos.x; me->pos[1] = st->pos.y; me->pos[2] = st->pos.z;
    me->fwd[0] = st->fwd.x; me->fwd[1] = st->fwd.y; me->fwd[2] = st->fwd.z;
    me->speed = st->speed;

    f32 hull;
    health_table(me, b->ship.cls, &hull);
    if (hull >= 0.0f && (int)hull != b->shown_hull) {
        LOG_INFO("bot", "%s: hull %d%% -> %d%%", b->net.name, b->shown_hull,
                 (int)hull);
        b->shown_hull = (int)hull;
    }

    tell_update(b, now);
}

static void tell_view(bot_t *b);

/* The server's captain, out of the game: in again as a new player. */
static bool rejoin(bot_t *b, const bc_addr_t *host, u32 now)
{
    if (!b->closed_ms) b->closed_ms = now ? now : 1;
    if (now - b->closed_ms < REJOIN_MS) return true;
    if (++b->tries > REJOIN_TRIES) return false;
    bot_client_t was = b->net;
    memset(&b->net, 0, sizeof(b->net));
    snprintf(b->net.name, sizeof(b->net.name), "%s", was.name);
    b->net.answers = was.answers;
    b->net.game_dir = was.game_dir;
    b->net.fix = was.fix;
    b->net.has_fix = was.has_fix;
    b->net.from_ip = was.from_ip;
    b->net.password = was.password;
    b->net.capture = was.capture;
    b->net.on_message = was.on_message;
    b->net.ctx = was.ctx;
    world_anew(b);
    b->flying = b->spawn_due = b->round_over = false;
    b->wreck_until_ms = 0;
    b->spawns = 0;
    b->ids = 0;                       /* the server says where to go on */
    b->closed_ms = 0;
    b->shown_state = BOT_CONNECTING;
    b->net.ack_for_ms = g_ack_for * 1000;
    return bot_client_open(&b->net, host);
}

/* A player's game goes on sending its wreck's place while it burns, stopped or turned
 * back by what it hits, and so does a captain. Without that the server carries the wreck
 * on as it was going, through ships, and a player's game it passes reports a blow with
 * every frame. */
static void drift_wreck(bot_t *b, u32 now, f32 dt)
{
    rc_ship_t *me = own_ship(b);
    if (!me || !me->exploding || (i32)(now - b->wreck_until_ms) >= 0) {
        b->wreck_until_ms = 0;
        return;
    }
    watch_ships(b, now);
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        bool wreck_gone = s->exploding && now - b->died_ms[i] > s->burn_ms;
        if (!s->present || wreck_gone || s == me || rc_elsewhere(s, here(b))) {
            b->touching[i] = false;
            continue;
        }
        bot_obstacle_t other = as_obstacle(b, s, now);
        bot_impact_t hit;
        bot_ship_bump(&b->ship, &other, &b->touching[i], dt, &hit);
    }
    bot_ship_drift(&b->ship, dt);
    const bc_ship_state_t *st = &b->ship.st;
    me->pos[0] = st->pos.x; me->pos[1] = st->pos.y; me->pos[2] = st->pos.z;
    me->speed = st->speed;
    tell_update(b, now);
}

static void bot_tick(bot_t *b, u32 now, f32 dt)
{
    if (b->net.state == BOT_CLOSED && b->shown_state == BOT_CLOSED) return;
    bot_client_update(&b->net, now);
    if (b->net.state != b->shown_state) {
        LOG_INFO("bot", "%s: %s%s%s", b->net.name, bot_state_name(b->net.state),
                 b->net.reason[0] ? ": " : "", b->net.reason);
        b->shown_state = b->net.state;
    }
    if (b->net.state != BOT_IN_GAME) return;
    bc_tel_cause(0, 0);
    if (g_orders) read_orders(b, now);
    if (b->wreck_until_ms && !b->flying) drift_wreck(b, now, dt);
    if (b->flying) fly(b, now, dt);
    else if (b->spawn_due && !b->round_over && (i32)(now - b->spawn_at_ms) >= 0)
        spawn(b, now);
    bot_client_update(&b->net, now);      /* send what was just queued */
    tell_view(b);
}

/* What this bot is and what it believes of every ship, each tick. */
static void tell_view(bot_t *b)
{
    if (!bc_tel_on) return;
    const int slot = b->net.slot;
    bc_tel_cause(0, 0);
    if (b->flying) {
        const bc_ship_state_t *s = &b->ship.st;
        TEL("bot.ship", slot, TEL_WHO("bot", b->net.name), TEL_N("object", s->object_id),
            TEL_N("x", s->pos.x), TEL_N("y", s->pos.y), TEL_N("z", s->pos.z),
            TEL_N("fx", s->fwd.x), TEL_N("fy", s->fwd.y), TEL_N("fz", s->fwd.z),
            TEL_N("ux", s->up.x), TEL_N("uy", s->up.y), TEL_N("uz", s->up.z),
            TEL_N("speed", s->speed), TEL_N("behavior", b->ship.behavior),
            TEL_N("cloak_on", b->ship.cloak_on), TEL_N("move", b->mind.move));
    }
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *s = &b->world.ships[i];
        /* A view changes only when the host says something: told then, and whole. */
        u32 now_is = 2166136261u;       /* of what the row below says, so any change tells */
        const f32 said[] = { (f32)s->present, (f32)s->exploding, (f32)s->cloak_bit,
                             (f32)s->made, (f32)s->health_updates, (f32)s->transform_updates,
                             s->pos[0], s->pos[1], s->pos[2], s->fwd[0], s->fwd[1], s->fwd[2],
                             s->speed };
        for (size_t k = 0; k < sizeof(said); k++)
            now_is = (now_is ^ ((const u8 *)said)[k]) * 16777619u;
        if (b->told_view[i] == now_is) continue;
        b->told_view[i] = now_is;
        if (!s->present) {
            TEL("bot.view", slot, TEL_WHO("bot", b->net.name), TEL_OTHER(s->owner),
                TEL_N("object", s->id), TEL_N("gone", 1));
            continue;
        }
        TEL("bot.view", slot, TEL_WHO("bot", b->net.name), TEL_OTHER(s->owner),
            TEL_N("object", s->id), TEL_N("species", s->species),
            TEL_N("x", s->pos[0]), TEL_N("y", s->pos[1]), TEL_N("z", s->pos[2]),
            TEL_N("fx", s->fwd[0]), TEL_N("fy", s->fwd[1]), TEL_N("fz", s->fwd[2]),
            TEL_N("speed", s->speed), TEL_N("cloak", s->cloak_bit),
            TEL_N("exploding", s->exploding), TEL_N("made", s->made),
            TEL_N("health_updates", s->health_updates),
            TEL_N("transform_updates", s->transform_updates),
            TEL_N("shield.front", s->shields_seen ? s->shields[0] : -1),
            TEL_N("shield.rear", s->shields_seen ? s->shields[1] : -1),
            TEL_N("shield.top", s->shields_seen ? s->shields[2] : -1),
            TEL_N("shield.bottom", s->shields_seen ? s->shields[3] : -1),
            TEL_N("shield.left", s->shields_seen ? s->shields[4] : -1),
            TEL_N("shield.right", s->shields_seen ? s->shields[5] : -1));
    }
}

/* --- Command line --- */

static void usage(void)
{
    printf(
        "Usage: openbc-bot --join HOST[:PORT] [options]\n"
        "\n"
        "Headless players for a Bridge Commander game.\n"
        "\n"
        "  --join HOST[:PORT]   Game to join (default port %d)\n"
        "  --count N            Number of bots, 1-%d (default 1)\n"
        "  --name NAME          Player name; bots after the first get a number\n"
        "  --ship LIST          Ship, or several separated by commas\n"
        "                       (default galaxy)\n"
        "  --team N             0 or 1 in team games (default: free for all)\n"
        "  --teams              A team game: the bots divide evenly over the two sides\n"
        "  --behavior LIST      idle, circle, ram, come or attack; one for all, or\n"
        "                       one for each bot (default idle)\n"
        "  --target LIST        Whose ship to go for, by player name\n"
        "  --weapons LIST       all (phasers and torpedoes), full (pulses too),\n"
        "                       phasers, torpedoes or none (default all)\n"
        "  --power LIST         Where the power sliders stand, 1-125 percent\n"
        "  --no-acks-after S    Acknowledge nothing after S seconds, and go on sending:\n"
        "                       a test of the server\n"
        "  --contacts N         Points in a collision report, 1 or 2 (default 1)\n"
        "  --pos X,Y,Z          Where the first bot appears (default 30,0,0), or a\n"
        "                       place for each, separated by /. All face +Y.\n"
        "  --spacing N          Distance between bots (default 20)\n"
        "  --respawn SEC        Least time from being destroyed to coming back\n"
        "                       (default 10)\n"
        "  --track FILE         Record every ship as the bots are shown it\n"
        "  --capture FILE       Record every message (> <) and packet (} {)\n"
        "  --mind SEED          The bots fight by themselves: whom to go for, how to\n"
        "                       fly and what to do with their ship. Implies attack\n"
        "  --rate X             How often they do something of choice (default 1)\n"
        "  --warps SEC          With --mind, on a server with every map: warp to any\n"
        "                       other place about every SEC seconds\n"
        "  --finish             With --mind: stay on a target until it is down, unless\n"
        "                       it hides or stays far off, or another is nearly down\n"
        "  --deck               Each takes all the ships in turn, one a life; with\n"
        "                       --ship only those named there\n"
        "  --first-side-faction <f>  Side 0 takes this faction's ships only, side 1 the others\n"
        "  --captain            As a server runs its captains: comes back after\n"
        "                       falling out, with the server's secret\n"
        "  --log-file FILE      Write the log to this file as well\n"
        "  --data DIR           Ship data (default data/vanilla-1.1)\n"
        "  --answers FILE       What to answer when the host checks our files\n"
        "                       (default manifests/vanilla-1.1-answers.txt)\n"
        "  --game-dir DIR       Hash this install's files instead\n"
        "  --fix HOW            Asked about the host's own file for players: have (it has\n"
        "                       it, the default), take (lacks it, takes it when sent) or\n"
        "                       refuse (lacks it, leaves when sent)\n"
        "  --from ADDRESS       Own address of the first bot; the others use the ones\n"
        "                       after it. The original server takes one player from\n"
        "                       each address: on the same PC, use 127.0.0.2\n"
        "  --duration SEC       Leave after this long\n"
        "  -v                   More output\n"
        "  --telemetry TO       Tell all the bots see and do to file:PATH or\n"
        "                       http://HOST:PORT (also --telemetry-run,\n"
        "                       --telemetry-machine, --telemetry-scene,\n"
        "                       --telemetry-build, --telemetry-user,\n"
        "                       --telemetry-personal, --telemetry-tag K=V)\n"
        "\n"
        "In the game's chat, any player can type stop, circle, ram, come or\n"
        "attack, \"NAME ram\" to order one bot, or \"NAME attack PLAYER\".\n"
        "With --orders FILE the bot does only what the file says, one \"N WORDS\" line\n"
        "each (see src/bot/bot_orders.h, and \"N quit\"), and prints \"order N done\".\n",
        BC_DEFAULT_PORT, MAX_BOTS);
}

static int find_ship(const char *name)
{
    for (int i = 0; i < g_reg.ship_count; i++)
        if (bot_same_word(g_reg.ships[i].name, name)) return i;
    return -1;
}

/* The nth name of a comma-separated list, starting over at its end. */
static void pick_name(const char *list, int nth, char *out, size_t size)
{
    int items = 1;
    for (const char *p = list; *p; p++) items += *p == ',' ? 1 : 0;
    for (nth %= items; nth > 0; nth--) list = strchr(list, ',') + 1;
    size_t n = strcspn(list, ",");
    if (n >= size) n = size - 1;
    memcpy(out, list, n);
    out[n] = '\0';
}

static bool parse_int(const char *s, int lo, int hi, int *out)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

static void stop_telemetry(void)
{
    bc_tel_stop(1000);
}

/* Every option: a word that is not one of these ends the bot. */
static const char *const OPTIONS[] = {
    "-h", "--help", "-v", "--deck", "--captain", "--log-file", "--finish",
    "--telemetry-personal", "--join",
    "--orders", "--telemetry", "--telemetry-user", "--telemetry-run",
    "--telemetry-machine", "--telemetry-scene", "--telemetry-build", "--telemetry-tag",
    "--name", "--ship", "--track", "--capture", "--data", "--answers", "--game-dir", "--fix",
    "--behavior", "--target", "--weapons", "--power", "--contacts", "--no-acks-after", "--count", "--team",
    "--spacing", "--teams", "--first-side-faction", "--respawn", "--from", "--mind", "--warps", "--rate", "--duration", "--pos",
};
#define OPTION_COUNT (sizeof(OPTIONS) / sizeof(OPTIONS[0]))

int main(int argc, char **argv)
{
    bool named = false;                 /* --name was given */
    const char *join = NULL, *from = NULL, *name = "Bot", *ship_list = "galaxy";
    bool ships_named = false;
    const char *track = NULL, *capture = NULL, *game_dir = NULL, *log_file = NULL;
    const char *answers = "manifests/vanilla-1.1-answers.txt";
    bot_fix_t fix = BOT_FIX_HAVE;
    const char *behaviors = "idle", *targets = "", *weapons = "all", *powers = "0";
    bc_vec3_t places[MAX_BOTS] = { { 30.0f, 0.0f, 0.0f } };
    int placed = 0;
    int duration = 0;
    bc_log_level_t level = LOG_INFO;
    bc_tel_config_t tel = { .source = "bot" };
    tel.run = getenv("OPENBC_TELEMETRY_RUN");
    tel.machine = getenv("OPENBC_TELEMETRY_MACHINE");
    tel.scene = getenv("OPENBC_TELEMETRY_SCENE");
    tel.build = getenv("OPENBC_TELEMETRY_BUILD");
    tel.password = getenv("OPENBC_TELEMETRY_PASSWORD");
    tel.key = getenv("OPENBC_TELEMETRY_KEY");
    tel.tags = getenv("OPENBC_TELEMETRY_TAGS");
    static char tel_tags[400];

    for (int i = 1; i < argc; i++) {
        const char *opt = argv[i];
        if (strcmp(opt, "-h") == 0 || strcmp(opt, "--help") == 0) {
            usage();
            return 0;
        }
        if (strcmp(opt, "-v") == 0) { level = LOG_DEBUG; continue; }
        if (strcmp(opt, "--deck") == 0) { g_deck = true; continue; }
        if (strcmp(opt, "--captain") == 0) { g_captain = true; continue; }
        if (strcmp(opt, "--teams") == 0) { g_teams = true; continue; }
        if (strcmp(opt, "--finish") == 0) { g_finish = true; continue; }
        if (strcmp(opt, "--telemetry-personal") == 0) { tel.personal = true; continue; }
        size_t known = 0;
        while (known < OPTION_COUNT && strcmp(opt, OPTIONS[known]) != 0) known++;
        if (known == OPTION_COUNT) {
            const char *meant = bc_nearest(opt, OPTIONS, OPTION_COUNT);
            fprintf(stderr, "openbc-bot: unknown option %s%s%s%s (see --help)\n", opt,
                    meant ? ", did you mean " : "", meant ? meant : "", meant ? "?" : "");
            return 2;
        }
        const char *val = i + 1 < argc ? argv[++i] : NULL;
        if (val && strncmp(val, "--", 2) == 0) val = NULL;      /* an option, or one misspelt */
        for (size_t o = 0; val && o < OPTION_COUNT; o++)
            if (strcmp(val, OPTIONS[o]) == 0) val = NULL;
        if (!val) {
            fprintf(stderr, "openbc-bot: %s wants a value (see --help)\n", opt);
            return 2;
        }
        bool ok = true;
        if (strcmp(opt, "--join") == 0) join = val;
        else if (strcmp(opt, "--orders") == 0) g_orders = val;
        else if (strcmp(opt, "--telemetry") == 0) tel.sink = val;
        else if (strcmp(opt, "--telemetry-user") == 0) tel.user = val;
        else if (strcmp(opt, "--telemetry-run") == 0) tel.run = val;
        else if (strcmp(opt, "--telemetry-machine") == 0) tel.machine = val;
        else if (strcmp(opt, "--telemetry-scene") == 0) tel.scene = val;
        else if (strcmp(opt, "--telemetry-build") == 0) tel.build = val;
        else if (strcmp(opt, "--telemetry-tag") == 0) {
            bc_tel_add_tag(tel_tags, sizeof(tel_tags), val);
            tel.tags = tel_tags;
        }
        else if (strcmp(opt, "--name") == 0) { name = val; named = true; }
        else if (strcmp(opt, "--first-side-faction") == 0) g_side0 = val;
        else if (strcmp(opt, "--ship") == 0) { ship_list = val; ships_named = true; }
        else if (strcmp(opt, "--track") == 0) track = val;
        else if (strcmp(opt, "--capture") == 0) capture = val;
        else if (strcmp(opt, "--data") == 0) g_data = val;
        else if (strcmp(opt, "--answers") == 0) answers = val;
        else if (strcmp(opt, "--game-dir") == 0) game_dir = val;
        else if (strcmp(opt, "--fix") == 0) {
            ok = strcmp(val, "have") == 0 || strcmp(val, "take") == 0 || strcmp(val, "refuse") == 0;
            fix = val[0] == 't' ? BOT_FIX_TAKE : val[0] == 'r' ? BOT_FIX_REFUSE : BOT_FIX_HAVE;
        }
        else if (strcmp(opt, "--behavior") == 0) behaviors = val;
        else if (strcmp(opt, "--target") == 0) targets = val;
        else if (strcmp(opt, "--weapons") == 0) weapons = val;
        else if (strcmp(opt, "--power") == 0) powers = val;
        else if (strcmp(opt, "--no-acks-after") == 0) ok = parse_int(val, 1, 3600, &g_ack_for);
        else if (strcmp(opt, "--contacts") == 0) ok = parse_int(val, 1, 2, &g_contacts);
        else if (strcmp(opt, "--count") == 0) ok = parse_int(val, 1, MAX_BOTS, &g_bot_count);
        else if (strcmp(opt, "--team") == 0) ok = parse_int(val, 0, 1, &g_team);
        else if (strcmp(opt, "--spacing") == 0) ok = parse_int(val, 0, 10000, &g_spacing);
        else if (strcmp(opt, "--respawn") == 0) ok = parse_int(val, 1, 3600, &g_respawn_sec);
        else if (strcmp(opt, "--from") == 0) from = val;
        else if (strcmp(opt, "--mind") == 0) {
            ok = parse_int(val, 0, 1000000000, &g_seed);
            g_mind = true;
        }
        else if (strcmp(opt, "--warps") == 0) ok = parse_int(val, 1, 3600, &g_warps);
        else if (strcmp(opt, "--rate") == 0) {
            char *end;
            g_rate = strtof(val, &end);
            ok = end != val && *end == '\0' && g_rate >= 0.0f && g_rate <= 100.0f;
        }
        else if (strcmp(opt, "--log-file") == 0) log_file = val;
        else if (strcmp(opt, "--duration") == 0) ok = parse_int(val, 1, 86400, &duration);
        else if (strcmp(opt, "--pos") == 0) {
            for (const char *p = val; ok && p && placed < MAX_BOTS; ) {
                bc_vec3_t *at = &places[placed++];
                ok = sscanf(p, "%f,%f,%f", &at->x, &at->y, &at->z) == 3;
                p = strchr(p, '/');
                if (p) p++;
            }
        }
        else ok = false;
        if (!ok) {
            fprintf(stderr, "openbc-bot: bad option or value: %s %s\n", opt,
                    val ? val : "");
            return 2;
        }
    }
    if (!join) { usage(); return 2; }
    if (g_orders && (g_mind || g_bot_count > 1)) {
        fprintf(stderr, "openbc-bot: --orders is for one bot with no mind of its own\n");
        return 2;
    }

    bc_log_init(level, log_file);
    if (bc_tel_start(&tel)) LOG_INFO("bot", "Telemetry goes to %s", tel.sink);
    atexit(stop_telemetry);             /* also on the exits of a failed start */
    if (!bc_registry_load_dir(&g_reg, g_data)) {
        fprintf(stderr, "openbc-bot: cannot load ship data from %s\n", g_data);
        return 1;
    }
    g_named_only = g_deck && ships_named;
    for (const char *p = ship_list; g_named_only && p; ) {
        char ship[32];
        pick_name(p, 0, ship, sizeof(ship));
        const int found = find_ship(ship);
        if (found < 0) {
            fprintf(stderr, "openbc-bot: unknown ship \"%s\" in --ship\n", ship);
            return 2;
        }
        g_named[found] = true;
        p = strchr(p, ',');
        if (p) p++;
    }
    for (int side = 0; g_deck && side < 2; side++) {
        int all[BC_MAX_SHIPS];
        const int wanted = g_teams ? side : g_team;
        if (deck_ships(wanted, all) == 0) {
            fprintf(stderr, "openbc-bot: no ship to deal for side %d: nothing in %s is of "
                    "the faction \"%s\", or everything is%s\n", wanted, g_data, g_side0,
                    g_named_only ? ", among those of --ship" : "");
            return 1;
        }
    }
    if (!game_dir && !g_captain && !bot_answers_load(&g_answers, answers)) {
        fprintf(stderr, "openbc-bot: cannot load %s\n", answers);
        return 1;
    }
    /* The scanner appends "scripts/..." to the folder as it is. */
    char dir[256];
    if (game_dir) {
        size_t n = strlen(game_dir);
        bool slash = n > 0 && (game_dir[n - 1] == '/' || game_dir[n - 1] == '\\');
        snprintf(dir, sizeof(dir), "%s%s", game_dir, slash ? "" : "/");
    }

    for (int i = 0; i < g_bot_count; i++) {
        bot_t *b = &g_bots[i];
        char ship[32];
        pick_name(ship_list, i, ship, sizeof(ship));
        b->class_index = find_ship(ship);
        if (b->class_index < 0) {
            fprintf(stderr, "openbc-bot: unknown ship \"%s\". Known:", ship);
            for (int s = 0; s < g_reg.ship_count; s++)
                fprintf(stderr, " %s", g_reg.ships[s].name);
            fprintf(stderr, "\n");
            return 2;
        }
        if (!named && g_captain)
            snprintf(b->net.name, sizeof(b->net.name), "%s", bot_captain_name(i));
        else if (i == 0) snprintf(b->net.name, sizeof(b->net.name), "%s", name);
        else snprintf(b->net.name, sizeof(b->net.name), "%.24s%d", name, i + 1);
        b->net.answers = &g_answers;
        b->net.fix = fix;
        b->team = b->deck_side = -1;
        if (g_captain) b->net.password = getenv("OPENBC_CAPTAIN_SECRET");
        b->net.game_dir = game_dir ? dir : NULL;
        b->net.on_message = on_message;
        b->net.ctx = b;
        world_anew(b);
        char word[32];
        pick_name(behaviors, i, word, sizeof(word));
        if (!bot_parse_behavior(word, &b->ship.behavior)) {
            fprintf(stderr, "openbc-bot: unknown behavior \"%s\"\n", word);
            return 2;
        }
        pick_name(weapons, i, word, sizeof(word));
        if (!bot_parse_weapons(word, &b->ship.weapons)) {
            fprintf(stderr, "openbc-bot: unknown weapons \"%s\"\n", word);
            return 2;
        }
        pick_name(targets, i, b->target, sizeof(b->target));
        pick_name(powers, i, word, sizeof(word));
        if (!parse_int(word, 0, 125, &b->power)) {
            fprintf(stderr, "openbc-bot: bad power setting: %s\n", word);
            return 2;
        }
        b->follow_id = -1;
        if (g_mind) {
            /* Captains of one seed differ by their place and name. */
            u32 seed = (u32)g_seed + (u32)i * 7919u;
            for (const char *p = b->net.name; *p; p++) seed = seed * 31u + (u8)*p;
            bot_mind_init(&b->mind, seed, g_rate);
            b->mind.finishes = g_finish;
            b->ship.behavior = BOT_ATTACK;
            b->ship.weapons = b->ship.weapons ? b->ship.weapons | BOT_PULSES : 0;
        } else if (g_deck) {
            bot_mind_init(&b->mind, (u32)i + 1u, 0.0f);
        }
        b->placed = i < placed;
        if (placed == 0 && g_bot_count > 8) {
            /* A square about the usual place: a row of so many would be crowded. */
            b->start = places[0];
            b->start.x += ((f32)(i % 4) - 1.5f) * GRID_SPACING;
            b->start.z += ((f32)(i / 4) - 1.5f) * GRID_SPACING;
        } else {
            const int given = placed ? placed : 1;
            b->start = places[i < given ? i : given - 1];
            if (i >= given) b->start.x += (f32)((i - given + 1) * g_spacing);
        }
        b->shown_state = BOT_CONNECTING;
    }

    if (!bc_net_init()) return 1;
    int rc = 1;
    FILE *capture_file = NULL;
    bc_writer_t *capture_writer = NULL;
    unsigned long lost_said = 0;
    u32 lost_said_at = 0;
    bc_addr_t host, own = {0};
    if (from && !bot_resolve(from, &own)) {
        fprintf(stderr, "openbc-bot: cannot find %s\n", from);
        goto done;
    }
    if (!bot_resolve(join, &host)) {
        fprintf(stderr, "openbc-bot: cannot find host %s\n", join);
        goto done;
    }
    if (track && !bc_track_open(track)) {
        fprintf(stderr, "openbc-bot: cannot write %s\n", track);
        goto done;
    }
    if (capture && !(capture_file = fopen(capture, "w"))) {
        fprintf(stderr, "openbc-bot: cannot write %s\n", capture);
        goto done;
    }
    /* The recordings are written by threads of their own: a slow disk holds up no bot. */
    if (capture_file && !(capture_writer = bc_writer_file(capture_file, CAPTURE_QUEUE))) {
        fprintf(stderr, "openbc-bot: cannot start writing %s\n", capture);
        goto done;
    }
    if (!bc_track_threaded(true))
        LOG_WARN("bot", "No thread to write the track: it is written directly, and a "
                 "slow disk can hold up the bots");
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    LOG_INFO("bot", "Joining %s with %d bot%s. Ctrl+C to leave.", join,
             g_bot_count, g_bot_count == 1 ? "" : "s");
    for (int i = 0; from && i < g_bot_count; i++) {
        u8 parts[4];
        memcpy(parts, &own.ip, 4);
        parts[3] = (u8)(parts[3] + i);
        memcpy(&g_bots[i].net.from_ip, parts, 4);
    }
    u32 started = bc_ms_now(), last = started, tracked = started;
    int opened = 0;
    u64 ticks = 0;
    while (!g_stop) {
        if (bc_tel_on) bc_tel_at(++ticks, (f32)(bc_ms_now() - started) / 1000.0f);
        /* One at a time, so slots follow the bots' order. */
        if (opened < g_bot_count &&
            (opened == 0 || g_bots[opened - 1].net.state >= BOT_IN_GAME)) {
            g_bots[opened].net.capture = capture_writer;
            g_bots[opened].net.ack_for_ms = g_ack_for * 1000;
            if (!bot_client_open(&g_bots[opened].net, &host)) goto done;
            opened++;
        }
        u32 now = bc_ms_now();
        f32 dt = (f32)(now - last) / 1000.0f;
        if (dt > 0.25f) dt = 0.25f;
        last = now;

        int open = 0;
        for (int i = 0; i < opened; i++) {
            bot_t *b = &g_bots[i];
            bot_tick(b, now, dt);
            if (b->net.state == BOT_IN_GAME) b->tries = 0;
            if (g_captain && b->net.state == BOT_CLOSED) {
                if (!rejoin(b, &host, now)) goto done;
                open++;
                continue;
            }
            open += b->net.state != BOT_CLOSED ? 1 : 0;
        }
        if (open == 0 && opened == g_bot_count) goto done;

        if (now - tracked >= BC_TRACK_INTERVAL_MS) {
            tracked = now;
            if (bc_track_active()) track_world();
            unsigned long lost = bc_track_dropped() +
                                 (capture_writer ? bc_writer_dropped(capture_writer) : 0);
            if (lost != lost_said && (lost_said == 0 || now - lost_said_at >= 60000)) {
                lost_said = lost;
                lost_said_at = now;
                LOG_WARN("bot", "%lu lines of track or capture dropped so far: "
                         "their writer fell behind", lost);
            }
        }
        if (duration > 0 && now - started >= (u32)duration * 1000u) break;
        sleep_ms(TICK_MS);
    }
    rc = 0;

done:
    for (int i = 0; i < g_bot_count; i++)
        if (g_bots[i].net.sock_open) bot_client_leave(&g_bots[i].net);
    unsigned long track_lost = bc_track_dropped(), capture_lost = 0;
    if (capture_writer) {
        capture_lost = bc_writer_dropped(capture_writer);
        for (int i = 0; i < g_bot_count; i++) g_bots[i].net.capture = NULL;
        if (!bc_writer_stop(capture_writer, 5000))
            capture_file = NULL;        /* still in its writer's hands */
    }
    if (capture_file) fclose(capture_file);
    bc_track_close();
    if (track_lost || capture_lost)
        LOG_WARN("bot", "Dropped in all: track %lu, capture %lu", track_lost, capture_lost);
    bc_tel_stop(3000);
    if (bc_tel_dropped())
        LOG_WARN("telemetry", "%llu events were lost: the sink was full or unreachable",
                 (unsigned long long)bc_tel_dropped());
    bc_net_shutdown();
    return rc;
}
