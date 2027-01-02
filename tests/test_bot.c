/* ports: 29980-29981 */
/* The headless bot: the messages it builds, how it moves, and a live game in
 * which another player rams it. */

#define TEST_CAN_SPLIT
#include "test_util.h"
#include "test_harness.h"
#include "stock_spawns.h"
#include "bot/bot_client.h"
#include "bot/bot_ship.h"
#include "bot/bot_mind.h"
#include "bot/bot_orders.h"
#include "bot/bot_warp.h"
#include "openbc/hull.h"
#include "openbc/combat.h"
#include "openbc/opcodes.h"
#include "bot/world_view.h"
#include "openbc/ship_power.h"
#include "openbc/cipher.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/handshake.h"
#include "openbc/movement.h"
#include "openbc/tractor.h"
#include "openbc/telemetry.h"
#include <math.h>
#include <stdlib.h>
#ifdef _WIN32
#   include <ws2tcpip.h>
#   include <direct.h>
#else
#   include <sys/stat.h>
#endif

#ifndef TB_FIRST_PORT  /* set apart to run several copies at once */
#define TB_FIRST_PORT 29980
#endif
#define TB_PORT      test_part_port(TB_FIRST_PORT)
#define TB_MANIFEST  "tests/fixtures/manifest.json"
#define TB_GAME_DIR  "tests/fixtures/"
#define TB_HOST_PORT ((u16)(TB_PORT + 1))
/* How long an event is waited for. Generous: suites run side by side on the build
 * machines, and a wait lasts only until its event. */
#define TB_WAIT_MS 30000
#define TB_JOIN_MS 60000    /* a bot's program started, joined and its ship seen */
#define TB_ANSWERS   "manifests/vanilla-1.1-answers.txt"
#define TB_STOCK_MANIFEST "manifests/vanilla-1.1.json"

static bool at_server(bc_addr_t *addr)
{
    char text[32];
    snprintf(text, sizeof(text), "127.0.0.1:%d", TB_PORT);
    return bot_resolve(text, addr);
}

static bc_game_registry_t g_reg;

static bool load_ships(void)
{
    return g_reg.loaded || bc_registry_load_dir(&g_reg, "data/vanilla-1.1");
}

/* --- Spawn message --- */

/* Rebuild a captured spawn from what it says, and compare. */
static bool same_as_captured(const u8 *body, int body_len, u8 slot, u8 team,
                             const char *name)
{
    static rc_world_t w;
    static bot_ship_t s;
    u8 stock[256], ours[256];
    stock[0] = 0x03; stock[1] = slot; stock[2] = team;
    memcpy(stock + 3, body, (size_t)body_len);
    int stock_len = body_len + 3;

    memset(&w, 0, sizeof(w));
    rc_on_message(&w, stock, stock_len);
    const rc_ship_t *seen = rc_find_ship(&w, bc_make_ship_id(slot));
    if (!seen || w.malformed || strcmp(seen->name, name) != 0) return false;

    int idx = bc_registry_find_ship_index(&g_reg, seen->species);
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, seen->id, slot,
                  team, (bc_vec3_t){ seen->pos[0], seen->pos[1], seen->pos[2] });
    s.st.fwd = (bc_vec3_t){ seen->fwd[0], seen->fwd[1], seen->fwd[2] };
    s.st.up = (bc_vec3_t){ seen->up[0], seen->up[1], seen->up[2] };

    int len = bot_build_spawn(&s, name, "Multi1", ours, sizeof(ours));
    if (len != stock_len) {
        printf("\n    length %d, stock sent %d\n    ", len, stock_len);
        return false;
    }
    for (int i = 0; i < len; i++) {
        if (i >= 24 && i < 40) continue;              /* rotation, below */
        if (ours[i] == stock[i]) continue;
        printf("\n    byte %d is %02X, stock sent %02X\n    ", i, ours[i], stock[i]);
        return false;
    }
    for (int i = 0; i < 4; i++) {
        f32 a, b;
        memcpy(&a, ours + 24 + 4 * i, 4);
        memcpy(&b, stock + 24 + 4 * i, 4);
        if (fabsf(a - b) > 0.001f) {
            printf("\n    rotation %d is %f, stock sent %f\n    ", i,
                   (double)a, (double)b);
            return false;
        }
    }
    return true;
}

/* --- A ship that fights by itself --- */

typedef struct { u32 sum; int count, bad; } said_t;

static void hear(void *ctx, const u8 *msg, int len)
{
    static const u8 known[] = {
        BC_OP_START_FIRING, BC_OP_STOP_FIRING, BC_OP_SUBSYS_STATUS,
        BC_OP_REPAIR_PRIORITY, BC_OP_SET_PHASER_LEVEL, BC_OP_TORPEDO_FIRE,
        BC_OP_PULSE_FIRE, BC_OP_TORP_TYPE_CHANGE, BC_OP_STATE_UPDATE,
    };
    said_t *said = ctx;
    bool ok = false;
    for (size_t i = 0; i < sizeof(known); i++) ok = ok || msg[0] == known[i];
    said->bad += ok ? 0 : 1;
    for (int i = 0; i < len; i++) said->sum = said->sum * 31u + msg[i];
    said->count++;
}

/* A minute of one ship against another that stands still. */
static said_t a_minute(int ship, u32 seed)
{
    static bot_ship_t s;
    bot_mind_t mind;
    said_t said = { 0, 0, 0 };
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, ship);
    memset(&s, 0, sizeof(s));
    s.behavior = BOT_ATTACK;
    s.weapons = BOT_PHASERS | BOT_TORPEDOES | BOT_PULSES;
    bot_ship_init(&s, cls, ship, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    s.torpedo = bc_registry_get_torpedo(&g_reg, cls, 0);
    s.pulse_speed = 30.0f;
    bot_mind_init(&mind, seed, 3.0f);

    bot_contact_t other = { 0 };
    other.ship.object_id = bc_make_ship_id(1);
    other.ship.cls = cls;
    other.ship.pos = (bc_vec3_t){ 0, 40, 0 };
    other.ship.fwd = (bc_vec3_t){ 0, -1, 0 };
    other.ship.up = (bc_vec3_t){ 0, 0, 1 };
    other.radius = bot_hull_reach(cls);
    other.hull = other.shields = 1.0f;
    other.enemy = true;
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    for (int i = 0; i < 1200; i++) {
        if (i == 600) { self.hull = 0.2f; self.shields[0] = 0.1f; }
        if (i % 200 == 0) bot_mind_threat(&mind, other.ship.pos);
        bot_mind_tick(&mind, &s, &self, &other, 1, 0.05f, hear, &said);
    }
    return said;
}

/* Two captains close in with volleys ready: what they do, they do for a moment. Only a
 * torpedo alarm or a shield to save cuts it short. */
TEST(no_manoeuvre_flips_from_tick_to_tick)
{
    ASSERT(load_ships());
    int quick = 0, passes = 0, runs = 0;
    for (u32 seed = 1; seed <= 20; seed++) {
        static bot_ship_t s[2];
        static bot_mind_t mind[2];
        said_t said = { 0, 0, 0 };
        for (int k = 0; k < 2; k++) {
            const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, 3);
            memset(&s[k], 0, sizeof(s[k]));
            s[k].behavior = BOT_ATTACK;
            s[k].weapons = BOT_PHASERS | BOT_TORPEDOES;
            bot_ship_init(&s[k], cls, 3, bc_make_ship_id(k), (u8)k, 0,
                          (bc_vec3_t){ 0.0f, 30.0f * (f32)k, 0.0f });
            s[k].torpedo = bc_registry_get_torpedo(&g_reg, cls, 0);
            bot_mind_init(&mind[k], seed * 2u + (u32)k, 1.0f);
        }
        int count[2] = { 0, 0 };
        f32 since[2] = { 0.0f, 0.0f };
        for (int i = 0; i < 2400; i++) {            /* two minutes */
            for (int k = 0; k < 2; k++) {
                const bot_ship_t *o = &s[1 - k];
                bot_contact_t c = { 0 };
                c.ship.object_id = o->st.object_id;
                c.ship.cls = o->cls;
                c.ship.pos = o->st.pos;
                c.ship.fwd = o->st.fwd;
                c.ship.up = o->st.up;
                c.ship.vel = bc_vec3_scale(o->st.fwd, o->st.speed);
                c.radius = bot_hull_reach(o->cls);
                c.hull = c.shields = 1.0f;
                c.enemy = true;
                bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
                bot_mind_tick(&mind[k], &s[k], &self, &c, 1, 0.05f, hear, &said);
                if (mind[k].move_count == count[k]) continue;
                bot_move_t now = mind[k].move;
                bool urgent = now == MOVE_EVADE || now == MOVE_SHIELD;
                if (count[k] > 0 && !urgent && (f32)i * 0.05f - since[k] < 1.0f) quick++;
                passes += now == MOVE_PASS;
                runs += now == MOVE_RUN;
                count[k] = mind[k].move_count;
                since[k] = (f32)i * 0.05f;
            }
        }
    }
    printf("(runs %d, passes %d, quick %d) ", runs, passes, quick);
    ASSERT(passes > 20 && runs > 20);
    ASSERT_EQ_INT(quick, 0);
}

TEST(every_manoeuvre_begun_is_told_once)
{
    const bc_tel_config_t c = { .sink = "file:bot_moves.jsonl", .run = "r", .source = "bot" };
    static char text[32768];
    bot_mind_t m;
    memset(&m, 0, sizeof(m));
    remove("bot_moves.jsonl");
    ASSERT(bc_tel_start(&c));
    bot_mind_tell(&m, 1, "one", 0);             /* nothing begun yet */
    m.move = 0;                                 /* the first, whatever its kind */
    m.move_count = 1;
    bot_mind_tell(&m, 1, "one", 0);
    bot_mind_tell(&m, 1, "one", 1);             /* still the same one */
    m.move_count = 2;                           /* the same kind again */
    bot_mind_tell(&m, 1, "one", 1);
    bc_tel_stop(60000);    /* returns when done; a full machine is slow */
    FILE *f = fopen("bot_moves.jsonl", "rb");
    ASSERT(f != NULL);
    text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
    fclose(f);
    remove("bot_moves.jsonl");
    int told = 0;
    for (const char *p = text; (p = strstr(p, "\"event\":\"bot.move\"")) != NULL; p++) told++;
    ASSERT_EQ_INT(told, 2);
}

/* With no torpedoes to fire, loaded tubes keep nobody on an attack run. */
TEST(a_run_without_torpedoes_turns_away_when_it_arrives)
{
    ASSERT(load_ships());
    static bot_ship_t s;
    bot_mind_t mind;
    said_t said = { 0, 0, 0 };
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, 3);
    memset(&s, 0, sizeof(s));
    s.behavior = BOT_ATTACK;
    s.weapons = BOT_PHASERS;
    bot_ship_init(&s, cls, 3, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    s.torpedo = bc_registry_get_torpedo(&g_reg, cls, 0);
    bot_mind_init(&mind, 5, 0.0f);
    bot_contact_t c = { 0 };
    c.ship.object_id = bc_make_ship_id(1);
    c.ship.cls = cls;
    c.ship.pos = bc_vec3_add(s.st.pos, bc_vec3_scale(s.st.fwd, 10.0f));
    c.ship.fwd = (bc_vec3_t){ 0, -1, 0 };
    c.ship.up = (bc_vec3_t){ 0, 0, 1 };
    c.radius = bot_hull_reach(cls);
    c.hull = c.shields = 1.0f;
    c.enemy = true;
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    bot_mind_tick(&mind, &s, &self, &c, 1, 0.05f, hear, &said);
    mind.move = MOVE_RUN;
    mind.move_sec = 30.0f;
    mind.age_sec = 5.0f;
    mind.range = 100.0f;
    int moves = mind.move_count;
    bot_mind_tick(&mind, &s, &self, &c, 1, 0.05f, hear, &said);
    ASSERT(mind.move_count > moves);
}

TEST(a_mind_is_the_same_from_the_same_seed)
{
    ASSERT(load_ships());
    said_t a = a_minute(0, 7), b = a_minute(0, 7), c = a_minute(0, 8);
    ASSERT_EQ_INT(a.count, b.count);
    ASSERT(a.sum == b.sum);
    ASSERT(a.sum != c.sum);
}

TEST(every_ship_fights_and_says_only_what_a_client_says)
{
    ASSERT(load_ships());
    for (int i = 0; i < g_reg.ship_count; i++) {
        if (g_reg.ships[i].server_only) continue;
        said_t said = a_minute(i, 3);
        ASSERT_EQ_INT(said.bad, 0);
        ASSERT(said.count > 0);
    }
}

TEST(weapon_words_say_whether_pulses_fire)
{
    int w = -1;
    ASSERT(bot_parse_weapons("all", &w));
    ASSERT_EQ_INT(w, BOT_PHASERS | BOT_TORPEDOES);
    ASSERT(bot_parse_weapons("Full", &w));
    ASSERT_EQ_INT(w, BOT_PHASERS | BOT_TORPEDOES | BOT_PULSES);
    ASSERT(bot_parse_weapons("none", &w));
    ASSERT_EQ_INT(w, 0);
    ASSERT(!bot_parse_weapons("pulses", &w));
}

/* The data's name counts, also for a number the original has not. */
TEST(a_ship_goes_where_the_map_is)
{
    static bc_world_t map;
    ASSERT(strcmp(bot_region(&map, 3), "Multi3") == 0);
    ASSERT(strcmp(bot_region(&map, 9), "Poseidon2") == 0);
    ASSERT(strcmp(bot_region(&map, 0), "Multi1") == 0);
    ASSERT(strcmp(bot_region(&map, 36), "Multi1") == 0);
    strcpy(map.name, "Pebble Bay");
    ASSERT(strcmp(bot_region(&map, 3), "Pebble Bay") == 0);
    ASSERT(strcmp(bot_region(&map, 36), "Pebble Bay") == 0);

    bool damaged;                            /* and without data it is what the data says */
    for (int n = 1; n <= 9; n++) {
        static bc_world_t none;
        ASSERT(bc_world_load(&map, "data/vanilla-1.1", n, &damaged));
        ASSERT(strcmp(bot_region(&map, n), bot_region(&none, n)) == 0);
    }
}

TEST(spawn_matches_stock_akira_and_galaxy)
{
    ASSERT(load_ships());
    ASSERT(same_as_captured(NOVA_SHIP_DATA, (int)sizeof(NOVA_SHIP_DATA), 0, 2,
                            "Nova2"));
    ASSERT(same_as_captured(MERIDIAN_SHIP_DATA,
                            (int)sizeof(MERIDIAN_SHIP_DATA), 1, 3,
                            "Test01 Meridian"));
}

/* What the original client writes for each ship's systems when it spawns. */
TEST(every_ship_spawns_as_from_a_stock_client)
{
    ASSERT(load_ships());
    int checked = 0;
    for (int n = 0; n < STOCK_SPAWN_HEALTH_COUNT; n++) {
        const bc_ship_class_t *cls =
            bc_registry_find_ship(&g_reg, STOCK_SPAWN_HEALTH[n].species);
        ASSERT(cls != NULL);
        u8 want[128], got[128];
        const char *hex = STOCK_SPAWN_HEALTH[n].hex;
        int len = (int)strlen(hex) / 2;
        for (int i = 0; i < len; i++) {
            char two[3] = { hex[2 * i], hex[2 * i + 1], '\0' };
            want[i] = (u8)strtoul(two, NULL, 16);
        }
        int ours = bc_ship_build_spawn_health(NULL, cls, got, sizeof(got));
        if (ours != len || memcmp(got, want, (size_t)len) != 0) {
            printf("\n    %s differs: %d bytes, stock %d\n    ", cls->name, ours, len);
            for (int i = 0; i < ours; i++) printf("%02X", got[i]);
            printf("\n    %s\n    ", hex);
            ASSERT(false);
        }
        checked++;
    }
    int offered = 0;
    for (int i = 0; i < g_reg.ship_count; i++) offered += !g_reg.ships[i].server_only;
    ASSERT_EQ_INT(offered - 1, checked);            /* the freighter is not offered */
}

/* A stock server's full update of a ship that can cloak: the cloak bit comes before
 * the health, though its flag is the higher one. */
/* What a game that joins later is told of a ship under way: its velocity as a direction
 * in bytes 40-42 and the length after it, as the original writes it and our server
 * does. Read the other way round the speed could be any number, or none. */
TEST(a_ship_under_way_is_read_at_its_speed)
{
    static rc_world_t w;
    static bot_ship_t s;
    u8 spawn[256];
    const f32 speed = 6.3f;
    ASSERT(load_ships());
    int idx = bc_registry_find_ship_index(&g_reg, 3);           /* Galaxy */
    memset(&w, 0, sizeof(w));
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, bc_make_ship_id(0), 0, 2,
                  (bc_vec3_t){ 30.0f, 0.0f, 0.0f });
    int len = bot_build_spawn(&s, "Bot", "Multi1", spawn, sizeof(spawn));
    ASSERT(len > 47);
    spawn[40] = 0; spawn[41] = 127; spawn[42] = 0;
    memcpy(spawn + 43, &speed, 4);
    rc_on_message(&w, spawn, len);
    const rc_ship_t *seen = rc_find_ship(&w, bc_make_ship_id(0));
    ASSERT(seen != NULL);
    ASSERT(strcmp(seen->name, "Bot") == 0);
    ASSERT(seen->speed == speed);
}

TEST(a_bot_never_loses_its_own_place)
{
    static bot_ship_t s;
    ASSERT(load_ships());
    int idx = bc_registry_find_ship_index(&g_reg, 3);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, idx);
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, cls, idx, bc_make_ship_id(0), 0, 2,
                  (bc_vec3_t){ 30.0f, 0.0f, 0.0f });

    /* Against a ship whose speed is no number there is no blow to take. */
    bot_obstacle_t other = { 0 };
    other.pos = (bc_vec3_t){ 31.0f, 0.0f, 0.0f };
    other.vel = (bc_vec3_t){ INFINITY, 0.0f, 0.0f };
    other.radius = other.size = 4.0f;
    other.mass = 100.0f;
    bool touching = false;
    bot_impact_t hit;
    ASSERT(!bot_ship_bump(&s, &other, &touching, 0.01f, &hit));
    ASSERT(isfinite(s.push.x) && isfinite(s.push.y) && isfinite(s.push.z));

    /* And a number gone wrong by any other way is set right at the next step. */
    s.push.x = NAN;
    bot_ship_steer(&s, (bc_vec3_t){ 0.0f, 100.0f, 0.0f }, 0.0f, false, 0.1f);
    ASSERT(isfinite(s.st.pos.x) && fabsf(s.st.pos.x - 30.0f) < 1.0f);
    ASSERT(isfinite(s.push.x));
    s.st.pos.y = NAN;
    bot_ship_steer(&s, (bc_vec3_t){ 0.0f, 100.0f, 0.0f }, 0.0f, false, 0.1f);
    ASSERT(isfinite(s.st.pos.x) && isfinite(s.st.pos.y) && isfinite(s.st.pos.z));
}

/* The layouts written from the wire notes, and those a mod's ships get from their data. */
TEST(a_ships_data_says_how_it_tells_its_health)
{
    ASSERT(load_ships());
    int same = 0;
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = &g_reg.ships[i];
        const char *noted = rc_layout((u8)cls->species_id);
        char layout[2 * BC_SS_MAX_ENTRIES + 1];
        if (!noted) continue;
        ASSERT(bot_health_layout(cls, layout, sizeof(layout)));
        if (strcmp(layout, noted) != 0) printf("%s: %s, noted %s\n", cls->name, layout, noted);
        ASSERT(strcmp(layout, noted) == 0);
        same++;
        ASSERT(!bot_health_layout(cls, layout, strlen(noted)));     /* no room for its end */
    }
    ASSERT(same >= 15);
    char none[8];
    ASSERT(!bot_health_layout(NULL, none, sizeof(none)));
}

/* A hull, and a group with more parts than any stock ship has. */
static const char *many_parts(u8 species) { (void)species; return "B0B@S0"; }    /* '0' + 16 */

TEST(a_mods_ship_with_many_parts_is_read)
{
    static rc_world_t w;
    static bot_ship_t s;
    u8 spawn[256], msg[64] = { 0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0, 0, 0x20, 0 };
    ASSERT(load_ships());
    int idx = bc_registry_find_ship_index(&g_reg, 6);
    memset(&w, 0, sizeof(w));
    memset(&s, 0, sizeof(s));
    w.layout = many_parts;
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, bc_make_ship_id(0), 0, 2,
                  (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
    int len = bot_build_spawn(&s, "Bot", "Multi1", spawn, sizeof(spawn));
    ASSERT(len > 0);
    rc_on_message(&w, spawn, len);
    int n = 11;
    msg[n++] = 200;                                     /* the hull */
    for (int i = 0; i < 17; i++) msg[n++] = (u8)(100 + i);     /* the group and its parts */
    rc_on_message(&w, msg, n);
    ASSERT_EQ_INT(0, w.malformed);
    const rc_ship_t *seen = rc_find_ship(&w, bc_make_ship_id(0));
    ASSERT(seen && seen->entry_seen[1] && !seen->entry_seen[2]);
    ASSERT_EQ_INT(200, seen->entry_cond[0][0]);
    ASSERT_EQ_INT(100, seen->entry_cond[1][0]);
    ASSERT_EQ_INT(116, seen->entry_cond[1][16]);
    rc_on_message(&w, msg, n - 1);                      /* one part short */
    ASSERT_EQ_INT(1, w.malformed);
}

TEST(cloak_and_health_in_one_update)
{
    static const u8 msg[] = {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x32, 0xAC, 0x3A, 0x40, 0x7D,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x64, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x7F, 0x00, 0x00,
        0x00, 0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    };
    static rc_world_t w;
    static bot_ship_t s;
    u8 spawn[256];
    ASSERT(load_ships());
    int idx = bc_registry_find_ship_index(&g_reg, 6);           /* Bird of Prey */
    memset(&w, 0, sizeof(w));
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, bc_make_ship_id(0), 0, 2,
                  (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
    int len = bot_build_spawn(&s, "Bot", "Multi1", spawn, sizeof(spawn));
    ASSERT(len > 0);
    rc_on_message(&w, spawn, len);
    rc_on_message(&w, msg, (int)sizeof(msg));
    ASSERT_EQ_INT(0, w.malformed);
    const rc_ship_t *seen = rc_find_ship(&w, bc_make_ship_id(0));
    ASSERT(seen != NULL);
    ASSERT(!seen->cloak_bit);
    ASSERT_EQ_INT(1, seen->health_updates);
    ASSERT_EQ_INT(0xFF, seen->entry_cond[1][0]);
    ASSERT_EQ_INT(0xFF, seen->shields[5]);

    bc_state_update_t su;
    ASSERT(bc_parse_state_update(msg, (int)sizeof(msg), &su));
    ASSERT(su.has_cloak && !su.cloaked);
}

/* --- Movement --- */

static bot_ship_t *galaxy_at(f32 x, f32 y, f32 z)
{
    static bot_ship_t s;
    int idx = bc_registry_find_ship_index(&g_reg, 3);
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx,
                  bc_make_ship_id(0), 0, 2, (bc_vec3_t){ x, y, z });
    return &s;
}

/* The original's menu stops before the freighter, and in Mission3 it gives the
 * Federation's ships to the first side and the rest to the second (Mission3Menus). */
TEST(captains_take_only_what_the_menu_offers_their_side)
{
    int all[BC_MAX_SHIPS], count[3];
    ASSERT(load_ships());
    for (int side = -1; side < 2; side++) {
        const int n = bot_menu_ships(&g_reg, "Federation", side, all);
        count[side + 1] = n;
        for (int i = 0; i < n; i++) {
            const bc_ship_class_t *s = &g_reg.ships[all[i]];
            ASSERT(s->species_id >= 1 && s->species_id <= 15);
            if (side >= 0)
                ASSERT((strcmp(s->faction, "Federation") == 0) == (side == 0));
        }
    }
    ASSERT_EQ_INT(15, count[0]);        /* without a side, any on the menu */
    ASSERT_EQ_INT(6, count[1]);
    ASSERT_EQ_INT(9, count[2]);
    ASSERT_EQ_INT(15, bot_menu_ships(&g_reg, "", 1, all));      /* no rule of sides */
}

/* A mod's menu offers more than warships: nobody wants a captain in an escape pod. */
TEST(captains_take_only_ships_that_fly_and_shoot)
{
    static bc_ship_class_t ships[6];    /* too large for a stack on Windows */
    memset(ships, 0, sizeof(ships));
    for (int i = 0; i < 6; i++) ships[i].max_speed = 5.0f;
    ships[0].torpedo_tubes = 1;
    ships[2].phaser_banks = 1;
    ships[3].pulse_weapons = 1;
    ships[4].phaser_banks = 4;          /* a station */
    ships[4].max_speed = 0.0f;
    ships[5].phaser_banks = 1;
    ships[5].off_menu = true;           /* and ship 1 is a freighter */
    static bc_game_registry_t reg;
    memset(&reg, 0, sizeof(reg));
    reg.ships = ships;
    reg.ship_count = 6;
    int all[6];
    ASSERT_EQ_INT(3, bot_menu_ships(&reg, "", -1, all));
    ASSERT_EQ_INT(0, all[0]);
    ASSERT_EQ_INT(2, all[1]);
    ASSERT_EQ_INT(3, all[2]);
}

/* Eight captains are four and four whatever the people do; only an odd one out goes by
 * them. */
TEST(captains_divide_evenly_among_themselves)
{
    static const int people[][2] = { { 0, 0 }, { 6, 2 }, { 0, 8 }, { 1, 0 } };
    for (int p = 0; p < 4; p++) {
        int on[2] = { 0, 0 };
        for (int i = 0; i < 8; i++) on[bot_side(i, 8, people[p])]++;
        ASSERT(on[0] == 4 && on[1] == 4);
    }
    ASSERT_EQ_INT(1, bot_side(6, 7, people[1]));
    ASSERT_EQ_INT(0, bot_side(6, 7, people[2]));
    ASSERT_EQ_INT(0, bot_side(6, 7, people[0]));
}

/* Only the other side is fired at: not one whose player has not said a side, and the
 * starbase, which is nobody's and comes without a side, is the defenders'. */
TEST(captains_go_for_the_other_side_only)
{
    static rc_world_t w;
    static const u8 on_team_1[] = { 0x41, 4, 0, 0, 0, 1 };
    rc_ship_t person = { .team = 4 }, silent = { .team = 5 }, base = { .team = 0xFF };
    memset(&w, 0, sizeof(w));
    rc_on_message(&w, on_team_1, (int)sizeof(on_team_1));
    ASSERT(load_ships());
    const bc_ship_class_t *ship = bc_registry_find_ship(&g_reg, 3);
    const bc_ship_class_t *station = bc_registry_find_ship(&g_reg, 30);
    ASSERT(ship != NULL && station != NULL);
    ASSERT(bot_is_enemy(&w, &person, ship, 0));
    ASSERT(!bot_is_enemy(&w, &person, ship, 1));
    ASSERT(!bot_is_enemy(&w, &silent, ship, 0));
    ASSERT(!bot_is_enemy(&w, &silent, ship, 1));
    ASSERT(bot_is_enemy(&w, &base, station, 0));
    ASSERT(!bot_is_enemy(&w, &base, station, 1));
    ASSERT(bot_is_enemy(&w, &base, ship, 0));         /* a mod's starbase of a ship */
    ASSERT(!bot_is_enemy(&w, &base, ship, 1));
    ASSERT(bot_is_enemy(&w, &silent, ship, -1));      /* no sides: anybody */
    ASSERT(bot_is_enemy(&w, &base, station, -1));
}

/* How many acknowledgements the bot sends for one reliable message from its host. */
static int acks_for_one(bot_client_t *c, bc_socket_t *host, u16 number)
{
    bc_addr_t from;
    u8 buf[2048];
    while (bc_socket_recv(host, &from, buf, sizeof(buf)) > 0) c->sent_ms = bc_ms_now();
    bc_outbox_t out;
    bc_outbox_init(&out);
    const u8 word[1] = { 0x7E };      /* nothing the bot knows */
    bc_addr_t bot = { 0 };
    bot.ip = htonl(INADDR_LOOPBACK);
    struct sockaddr_in at;
    socklen_t len = sizeof(at);
    getsockname(c->sock.fd, (struct sockaddr *)&at, &len);
    bot.port = at.sin_port;
    bc_outbox_add_reliable(&out, word, 1, number);
    bc_outbox_flush(&out, host, &bot);
    int acks = 0;
    for (int tries = 0; tries < 50; tries++) {
        Sleep(2);
        bot_client_update(c, bc_ms_now());
        int got;
        while ((got = bc_socket_recv(host, &from, buf, sizeof(buf))) > 0) {
            bc_packet_t pkt;
            alby_cipher_decrypt(buf, (size_t)got);
            if (!bc_transport_parse(buf, got, &pkt)) continue;
            for (int i = 0; i < pkt.msg_count; i++)
                acks += pkt.msgs[i].type == BC_TRANSPORT_ACK;
        }
    }
    return acks;
}

TEST(a_bot_told_to_stops_acknowledging)
{
    bc_socket_t host;
    ASSERT(bc_net_init());
    ASSERT(bc_socket_open_at(&host, htonl(INADDR_LOOPBACK), 0));
    struct sockaddr_in at;
    socklen_t len = sizeof(at);
    getsockname(host.fd, (struct sockaddr *)&at, &len);
    bc_addr_t to = { 0 };
    to.ip = htonl(INADDR_LOOPBACK);
    to.port = at.sin_port;
    static bot_client_t c;
    memset(&c, 0, sizeof(c));
    c.from_ip = to.ip;
    c.ack_for_ms = 60000;
    ASSERT(bot_client_open(&c, &to));
    c.state = BOT_JOINING;                  /* past the connecting */
    ASSERT_EQ_INT(acks_for_one(&c, &host, 0), 1);
    c.opened_ms -= 61000;                   /* a minute on */
    ASSERT_EQ_INT(acks_for_one(&c, &host, 1), 0);
    bc_socket_close(&c.sock);
    bc_socket_close(&host);
}

/* A ship that warps to another place of the map is elsewhere from the moment its warp
 * is told until it comes back. */
TEST(captains_see_who_is_in_their_place)
{
    static rc_world_t w;
    memset(&w, 0, sizeof(w));
    w.ships[0].present = true;
    w.ships[0].id = 0x3fffffff;
    ASSERT(!rc_elsewhere(&w.ships[0], "Albirea3"));         /* a name not known */

    u8 warp[34] = { 0x10, 0x2a, 0x81, 0, 0, 0xed, 0, 0x80, 0, 0, 0, 0, 0,
                    0xff, 0xff, 0xff, 0x3f };
    rc_on_message(&w, warp, (int)sizeof(warp));
    ASSERT(rc_elsewhere(&w.ships[0], "Albirea3"));

    static const u8 there[] = { 0x1f, 0xff, 0xff, 0xff, 0x3f, 9, 0, 0, 0,
                                'A', 'l', 'b', 'i', 'r', 'e', 'a', '1', 0 };
    rc_on_message(&w, there, (int)sizeof(there));
    ASSERT(rc_elsewhere(&w.ships[0], "Albirea3"));
    ASSERT(!rc_elsewhere(&w.ships[0], "Albirea1"));
    ASSERT(!rc_elsewhere(&w.ships[0], ""));                 /* no data of the map */

    static const u8 back[] = { 0x1f, 0xff, 0xff, 0xff, 0x3f, 9, 0, 0, 0,
                               'A', 'l', 'b', 'i', 'r', 'e', 'a', '3', 0 };
    rc_on_message(&w, back, (int)sizeof(back));
    ASSERT(!rc_elsewhere(&w.ships[0], "Albirea3"));
}

/* Each captain has a name of its own, short enough for a scoreboard, and is ordered by
 * it in chat, spaces and all. */
TEST(captains_have_names_and_answer_to_them)
{
    for (int i = 0; i < 16; i++) {
        ASSERT(strlen(bot_captain_name(i)) <= 16);
        for (int k = 0; k < i; k++)
            ASSERT(strcmp(bot_captain_name(i), bot_captain_name(k)) != 0);
    }
    bot_behavior_t behavior;
    char whom[34];
    ASSERT(bot_parse_order("captain arden attack Ann Lee", "Captain Arden",
                           &behavior, whom));
    ASSERT(strcmp(whom, "Ann Lee") == 0);
    ASSERT(!bot_parse_order("captain brisco attack", "Captain Arden", &behavior, whom));
    ASSERT(bot_parse_order("attack", "Captain Arden", &behavior, whom));
}

TEST(a_team_goes_with_its_player)
{
    static rc_world_t w;
    static const u8 on_team_1[] = { 0x41, 4, 0, 0, 0, 1 };
    u8 event[18] = { 0x17, 0x66, 0x08, 0, 0, 0x05, 0, 0x06, 0 };   /* has left */
    event[17] = 4;
    memset(&w, 0, sizeof(w));
    rc_on_message(&w, on_team_1, (int)sizeof(on_team_1));
    ASSERT_EQ_INT(2, w.team_of[4]);
    rc_on_message(&w, event, (int)sizeof(event));
    ASSERT_EQ_INT(0, w.team_of[4]);     /* the next one with this number is on none yet */
    ASSERT_EQ_INT(0, w.malformed);
}

TEST(players_and_ships_are_known_after_hours)
{
    static rc_world_t w;
    u8 joined[18] = { 0x17, 0x66, 0x08, 0, 0, 0xF1, 0, 0x80, 0 };
    u8 msg[256];
    joined[17] = 90;
    memset(&w, 0, sizeof(w));
    rc_on_message(&w, joined, (int)sizeof(joined));
    ASSERT(w.player[90]);

    /* A list full of wrecks has room for a ship. */
    ASSERT(load_ships());
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        w.ships[i].present = true;
        w.ships[i].id = 1000 + i;
    }
    w.ships[5].exploding = true;
    w.ships[5].transform_updates = 1;
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    int len = bot_build_spawn(s, "Bot", "Multi1", msg, sizeof(msg));
    ASSERT(len > 0);
    rc_on_message(&w, msg, len);
    ASSERT_EQ_INT(0, w.malformed);
    ASSERT_EQ_INT(s->st.object_id, w.ships[5].id);
    ASSERT_EQ_INT(1004, w.ships[4].id);

    /* A new place shows in the count, also when the new ship moves before anybody looked. */
    len = bot_build_update(s, 0.1f, true, msg, sizeof(msg));
    ASSERT(len > 0);
    rc_on_message(&w, msg, len);
    ASSERT(w.ships[5].transform_updates > 1);
}

TEST(updates_place_the_ship_where_it_is)
{
    static rc_world_t w;
    u8 msg[256];
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(30.0f, -10.0f, 5.0f);
    memset(&w, 0, sizeof(w));
    int len = bot_build_spawn(s, "Bot", "Multi1", msg, sizeof(msg));
    ASSERT(len > 0);
    rc_on_message(&w, msg, len);

    s->behavior = BOT_CIRCLE;
    s->home = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    f32 moved = 0.0f;
    for (int tick = 0; tick < 200; tick++) {
        bc_vec3_t was = s->st.pos;
        bot_ship_fly(s, NULL, 0.1f);
        moved += bc_vec3_dist(was, s->st.pos);
        len = bot_build_update(s, (f32)tick * 0.1f, tick % 10 == 0, msg,
                               sizeof(msg));
        ASSERT(len > 0);
        rc_on_message(&w, msg, len);
        const rc_ship_t *seen = rc_find_ship(&w, s->st.object_id);
        ASSERT(seen != NULL);
        ASSERT(bc_vec3_dist(s->st.pos, (bc_vec3_t){ seen->pos[0], seen->pos[1],
                                                    seen->pos[2] }) < 0.1f);
        ASSERT(fabsf(seen->speed - s->st.speed) < 0.05f);
    }
    ASSERT_EQ_INT(w.malformed, 0);
    ASSERT(moved > 20.0f);
}

TEST(ramming_reaches_the_target_and_coming_stops_short)
{
    ASSERT(load_ships());
    bot_obstacle_t target;
    memset(&target, 0, sizeof(target));
    target.pos = (bc_vec3_t){ -60.0f, 25.0f, 10.0f };
    target.radius = 4.0f;
    target.mass = 100.0f;

    for (int come = 0; come < 2; come++) {
        bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
        s->behavior = come ? BOT_COME : BOT_RAM;
        f32 nearest = 1e9f;
        for (int tick = 0; tick < 6000; tick++) {
            bot_ship_fly(s, &target, 0.01f);
            f32 d = bc_vec3_dist(s->st.pos, target.pos);
            if (d < nearest) nearest = d;
        }
        f32 hulls = target.radius + bot_hull_reach(s->cls);
        if (come) ASSERT(nearest > hulls && nearest < hulls + 12.0f);
        else ASSERT(nearest < hulls);
        if (come) ASSERT(s->st.speed < 0.1f);
    }
}

/* Three that attack one ship from the same side, and it flies at them: they still get to
 * firing range, and nobody runs into anybody. In a game with people twelve of sixteen
 * deaths were collisions, because they all flew straight at their target. */
TEST(attackers_keep_clear_of_all_ships)
{
    static bot_ship_t s[3];
    ASSERT(load_ships());
    for (int moving = 0; moving < 2; moving++) {
        bot_obstacle_t prey, o[3];
        f32 least = 1e9f;
        int in_range = 0;
        memset(&prey, 0, sizeof(prey));
        prey.pos = (bc_vec3_t){ 25.0f, 150.0f, 0.0f };
        prey.vel = (bc_vec3_t){ 0.0f, moving ? -3.0f : 0.0f, 0.0f };
        prey.radius = 4.0f;
        prey.mass = 100.0f;
        for (int i = 0; i < 3; i++) {
            s[i] = *galaxy_at(25.0f * (f32)i, 0.0f, 0.0f);
            s[i].behavior = BOT_ATTACK;
        }
        for (int tick = 0; tick < 12000; tick++) {
            for (int i = 0; i < 3; i++) {
                memset(&o[i], 0, sizeof(o[i]));
                o[i].pos = s[i].st.pos;
                o[i].vel = bc_vec3_scale(s[i].st.fwd, s[i].st.speed);
                o[i].radius = bot_hull_reach(s[i].cls);
            }
            for (int i = 0; i < 3; i++) {
                bot_obstacle_t others[3] = { prey, o[(i + 1) % 3], o[(i + 2) % 3] };
                for (int k = 0; k < 3; k++) {
                    f32 gap = bc_vec3_dist(others[k].pos, s[i].st.pos) - others[k].radius -
                              bot_hull_reach(s[i].cls);
                    if (gap < least) least = gap;
                }
                bot_ship_look_out(&s[i], others, 3);
                bot_ship_fly(&s[i], &prey, 0.01f);
                if (bc_vec3_dist(s[i].st.pos, prey.pos) < 60.0f) in_range++;
            }
            prey.pos = bc_vec3_add(prey.pos, bc_vec3_scale(prey.vel, 0.01f));
        }
        printf("    nearest %.1f, in range %d%%\n    ", (double)least, in_range / 360);
        ASSERT(least > 1.0f);
        ASSERT(in_range / 360 > 40);
    }
}

TEST(orders_name_players_with_spaces)
{
    bot_behavior_t did;
    char whom[34];
    ASSERT(bot_parse_order("bot attack Test01 Meridian ", "Bot", &did, whom));
    ASSERT(did == BOT_ATTACK && strcmp(whom, "Test01 Meridian") == 0);
    ASSERT(bot_parse_order("Bot2 circle Ann \t", "Bot2", &did, whom));
    ASSERT(did == BOT_CIRCLE && strcmp(whom, "Ann") == 0);
    ASSERT(bot_parse_order("STOP", "Bot2", &did, whom) && did == BOT_IDLE && !whom[0]);
    ASSERT(bot_parse_order("bot2 come ", "Bot2", &did, whom) && did == BOT_COME && !whom[0]);
    ASSERT(!bot_parse_order("Bot attack Ann", "Bot2", &did, whom));
    ASSERT(!bot_parse_order("Bot evasive manuvers", "Bot", &did, whom));
    ASSERT(!bot_parse_order("", "Bot", &did, whom));
}

/* A ship short of power is short in the bot as in a player's game. The original's
 * Sovereign with its warp core at 30 % came to speed at 1.02 to 1.05 units a second
 * squared, three runs, against 1.6 when whole (scene ramstall), and it kept its top
 * speed; with the core at 50 % it lost nothing, and at 17 % its phaser banks charged
 * at a third of their rate (scenes powerhalf and powerbattery). */
static f32 quickening(f32 core, f32 *top, f32 *phasers)
{
    static bot_ship_t s;
    const bc_ship_class_t *cls = NULL;
    int idx = 0;
    for (; idx < g_reg.ship_count && !cls; idx++)
        if (strcmp(g_reg.ships[idx].name, "Sovereign") == 0) cls = &g_reg.ships[idx];
    if (!cls) return -1.0f;
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, cls, idx - 1, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    s.st.subsystem_hp[cls->ser_list.entries[cls->ser_list.reactor_entry_idx].hp_index] *= core;
    f32 dt = 1.0f / 60.0f, t = 0.0f, at2 = 0.0f, at6 = 0.0f;
    bc_vec3_t aim = { 0.0f, 1000.0f, 0.0f };
    for (int i = 0; i < 120; i++) bot_ship_steer(&s, aim, 0.0f, false, dt);
    for (int i = 0; i < 2400; i++) {
        bot_ship_steer(&s, aim, cls->max_speed, false, dt);
        t += dt;
        if (at2 <= 0.0f && s.st.speed >= 2.0f) at2 = t;
        if (at6 <= 0.0f && s.st.speed >= 6.0f) at6 = t;
    }
    *top = s.st.speed;
    int bank = 0;
    while (bank < cls->subsystem_count &&
           strcmp(cls->subsystems[bank].type, "phaser") != 0) bank++;
    *phasers = 0.0f;
    for (int i = 0; i < 1800; i++) {
        bot_ship_steer(&s, aim, 0.0f, false, dt);
        *phasers += bc_ship_power_to(&s.st, cls, bank) / 1800.0f;
    }
    return at6 > at2 ? 4.0f / (at6 - at2) : 0.0f;
}

TEST(a_starved_ship_comes_to_speed_as_a_players_does)
{
    ASSERT(load_ships());
    f32 top = 0.0f, phasers = 0.0f;
    f32 whole = quickening(1.0f, &top, &phasers);
    ASSERT(whole > 1.55f && whole < 1.65f);
    f32 half = quickening(0.5f, &top, &phasers);
    ASSERT(half > 1.55f && half < 1.65f);
    ASSERT(phasers > 0.95f);
    f32 hurt = quickening(0.3f, &top, &phasers);
    ASSERT(hurt > 0.95f && hurt < 1.15f);
    ASSERT(top > 7.45f);
    quickening(0.17f, &top, &phasers);
    ASSERT(phasers > 0.25f && phasers < 0.42f);
}

/* A ship that another has been put into gets out again, engines and all. */
TEST(a_ship_inside_another_gets_out)
{
    ASSERT(load_ships());
    static bot_ship_t s;
    s = *galaxy_at(0.0f, 0.0f, 0.0f);
    s.behavior = BOT_IDLE;
    bot_obstacle_t it = { 0 };
    it.pos = (bc_vec3_t){ 0.0f, 3.0f, 0.0f };
    it.fwd = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
    it.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    it.cls = s.cls;
    it.mass = s.cls->mass;
    it.size = s.cls->radius;
    it.radius = bot_hull_reach(s.cls);
    bool touching = false;
    int met = -1;
    for (int i = 0; i < 600; i++) {             /* half a minute */
        bot_impact_t hit;
        bot_ship_fly(&s, NULL, 0.05f);
        if (bot_ship_bump(&s, &it, &touching, 0.05f, &hit)) met = i;
    }
    ASSERT(!touching);
    ASSERT(met >= 0 && met < 300);
}

/* Too close to turn towards at full speed. */
TEST(ramming_something_alongside_does_not_circle_it)
{
    bot_ship_t *s;
    bot_obstacle_t target;
    int tick = 0;
    ASSERT(load_ships());
    s = galaxy_at(0.0f, 0.0f, 0.0f);
    s->behavior = BOT_RAM;
    s->st.speed = s->cls->max_speed;
    memset(&target, 0, sizeof(target));
    target.pos = bc_vec3_scale(bc_vec3_cross(s->st.fwd, s->st.up), 12.0f);
    target.radius = 2.0f;
    target.mass = 100.0f;
    while (tick < 4000 && bc_vec3_dist(s->st.pos, target.pos) >
                          target.radius + bot_hull_reach(s->cls)) {
        bot_ship_fly(s, &target, 0.01f);
        tick++;
    }
    ASSERT(tick < 4000);
}

/* A bot whose ticks are long, on a busy PC, eases out of another ship in the same time,
 * and tells of no harder push; one tick after a standstill does not throw it out. */
TEST(a_slowed_bot_gets_out_as_fast)
{
    ASSERT(load_ships());
    const f32 tick[3] = { 1.0f / 64.0f, 0.1f, 1.0f };
    f32 gone[3], force[3];
    for (int k = 0; k < 3; k++) {
        bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
        s->behavior = BOT_IDLE;
        bot_obstacle_t it = { 0 };
        it.pos = (bc_vec3_t){ 0.0f, 3.0f, 0.0f };
        it.fwd = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
        it.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
        it.cls = s->cls;
        it.mass = s->cls->mass;
        it.size = s->cls->radius;
        it.radius = bot_hull_reach(s->cls);
        bool touching = true;               /* past the blow of the first meeting */
        bot_impact_t hit;
        ASSERT(bot_ship_bump(s, &it, &touching, tick[k], &hit));
        force[k] = hit.force;
        if (k == 2) {                       /* a tick of a second: 0.1 s of easing */
            ASSERT(bc_vec3_len(s->apart) < 0.15f * s->cls->radius);
            continue;
        }
        for (f32 t = tick[k]; t < 3.0f; t += tick[k]) {
            bot_ship_steer(s, s->st.pos, 0.0f, false, tick[k]);
            bot_ship_bump(s, &it, &touching, tick[k], &hit);
        }
        gone[k] = bc_vec3_len(s->st.pos);
    }
    ASSERT(gone[0] > 0.3f);
    ASSERT(gone[1] > 0.85f * gone[0] && gone[1] < 1.15f * gone[0]);
    ASSERT(fabsf(force[1] - force[0]) < 0.1f * force[0]);
    ASSERT(fabsf(force[2] - force[0]) < 0.1f * force[0]);
}

/* A captain's wreck that drifts into a ship is stopped by it, as a player's is: it does
 * not go on through. */
TEST(a_wreck_is_stopped_by_a_ship_it_meets)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    s->st.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    s->st.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    s->st.speed = 6.0f;

    bot_obstacle_t other;
    memset(&other, 0, sizeof(other));
    other.cls = s->cls;
    other.radius = bot_hull_reach(s->cls);
    other.size = s->cls->radius;
    other.mass = s->cls->mass;
    other.fwd = s->st.fwd;
    other.up = s->st.up;
    other.pos = (bc_vec3_t){ 0.0f, 30.0f, 0.0f };

    bool touching = false;
    bot_impact_t hit;
    int blows = 0;
    f32 nearest = 30.0f;
    for (int tick = 0; tick < 150; tick++) {            /* the 15 s it burns */
        const bool was = touching;
        if (bot_ship_bump(s, &other, &touching, 0.1f, &hit) && !was) blows++;
        bot_ship_drift(s, 0.1f);
        nearest = fminf(nearest, bc_vec3_dist(s->st.pos, other.pos));
    }
    ASSERT_EQ_INT(blows, 1);
    ASSERT(nearest > 3.0f);                             /* it never went into it */
    ASSERT(s->st.pos.y < other.pos.y);
    ASSERT(fabsf(s->st.speed) < 1.0f);
}

/* A heavier ship pushes harder. The first contact counts in full; while the
 * ships stay in contact they are only nudged apart. */
TEST(being_rammed_pushes_the_bot_away)
{
    ASSERT(load_ships());
    f32 pushed[2];
    bot_impact_t hit;
    for (int heavy = 0; heavy < 2; heavy++) {
        bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
        bot_obstacle_t rammer;
        bool touching = false;
        memset(&rammer, 0, sizeof(rammer));
        rammer.pos = (bc_vec3_t){ 2.0f, 0.0f, 0.0f };
        rammer.vel = (bc_vec3_t){ -6.0f, 0.0f, 0.0f };
        rammer.radius = rammer.size = 3.0f;
        rammer.mass = heavy ? 400.0f : 15.0f;
        ASSERT(bot_ship_bump(s, &rammer, &touching, 0.01f, &hit));
        ASSERT(touching);
        f32 first = hit.force;
        ASSERT(bot_ship_bump(s, &rammer, &touching, 0.01f, &hit));
        ASSERT(hit.force > 0.0f && hit.force < 0.01f * first);
        ASSERT(hit.force / s->cls->mass < 0.02f);
        for (int tick = 0; tick < 100; tick++) bot_ship_fly(s, NULL, 0.01f);
        ASSERT(s->st.pos.x < 0.0f && fabsf(s->st.pos.y) < 0.01f);
        pushed[heavy] = -s->st.pos.x;

        rammer.pos.x = 500.0f;                   /* far away */
        ASSERT(!bot_ship_bump(s, &rammer, &touching, 0.01f, &hit));
        ASSERT(!touching);
    }
    ASSERT(pushed[1] > 3.0f * pushed[0]);
}

/* A stock ship knocked off its middle goes on turning until its helm is used. */
TEST(being_rammed_off_the_middle_turns_the_bot)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    bc_vec3_t was = s->st.fwd;
    bot_obstacle_t rammer;
    bot_impact_t hit;
    bool touching = false;
    memset(&rammer, 0, sizeof(rammer));
    /* Above its middle and coming from ahead, whichever way it heads. */
    rammer.pos = bc_vec3_add(bc_vec3_scale(s->st.fwd, 3.0f), s->st.up);
    rammer.vel = bc_vec3_scale(s->st.fwd, -4.0f);
    rammer.radius = rammer.size = 3.0f;
    rammer.mass = 100.0f;
    ASSERT(bot_ship_bump(s, &rammer, &touching, 0.01f, &hit));
    for (int tick = 0; tick < 2000; tick++) bot_ship_fly(s, NULL, 0.01f);
    ASSERT(bc_vec3_len(s->spin) > 0.001f);
    ASSERT(bc_vec3_len(bc_vec3_cross(was, s->st.fwd)) > 0.02f);
    ASSERT(fabsf(bc_vec3_len(s->st.fwd) - 1.0f) < 0.001f);
    bot_ship_steer(s, bc_vec3_add(s->st.pos, was), 0.0f, true, 0.01f);
    ASSERT(bc_vec3_len(s->spin) == 0.0f);
}

/* --- Weapons --- */

static struct { int start, stop, torpedo; u8 last[32]; int last_len; } g_sent;

static void note_sent(void *ctx, const u8 *msg, int len)
{
    (void)ctx;
    if (msg[0] == 0x07) g_sent.start++;
    if (msg[0] == 0x08) g_sent.stop++;
    if (msg[0] == 0x19) g_sent.torpedo++;
    memcpy(g_sent.last, msg, (size_t)len);
    g_sent.last_len = len;
}

/* Messages captured from a stock Galaxy: phasers on another Galaxy's hull. */
TEST(phasers_are_held_like_a_stock_client)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    bot_target_t target = { bc_make_ship_id(1), s->cls, { 0.0f, 30.0f, 0.0f },
                            { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
                            { 0.0f, 0.0f, 1.0f }, false };
    u8 want[25] = { 0x07, 0x28, 0x81, 0x00, 0x00, 0xD8, 0x00, 0x80, 0x00 };
    const u8 aim[4] = { 0x00, 0x88, 0xD8, 0x5C };
    i32 group = s->st.object_id + 12;
    memcpy(want + 13, &group, 4);
    memcpy(want + 17, &target.object_id, 4);

    memset(&g_sent, 0, sizeof(g_sent));
    s->weapons = BOT_PHASERS;
    bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    ASSERT_EQ_INT(g_sent.start, 2);
    ASSERT_EQ_INT(g_sent.last_len, 25);
    ASSERT(memcmp(g_sent.last, want, 21) == 0);
    for (int i = 0; i < 4; i++)
        ASSERT(abs((int)(i8)g_sent.last[21 + i] - (int)(i8)aim[i]) <= 1);

    /* Until the four forward banks are spent, one after another: 5 to 5.3 seconds of
     * charge each, and the beam's rise. */
    f32 t = 0.0f;
    for (; g_sent.stop == 0 && t < 40.0f; t += 0.01f)
        bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    ASSERT(t > 20.0f && t < 22.9f);
    ASSERT_EQ_INT(g_sent.start, 2);
    ASSERT_EQ_INT(g_sent.last_len, 17);

    s = galaxy_at(0.0f, 0.0f, 0.0f);         /* lets go of a ship that is gone */
    s->weapons = BOT_PHASERS;
    memset(&g_sent, 0, sizeof(g_sent));
    bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    bot_ship_fire(s, NULL, 0.01f, note_sent, NULL);
    ASSERT_EQ_INT(g_sent.stop, 1);
}

/* With the gate of the game's own pilot a torpedo waits until the point, carried
 * on for its flight, is within 10 degrees of a tube; without it the tube's own 30
 * will do. */
TEST(a_captain_fires_torpedoes_where_the_games_pilot_would)
{
    ASSERT(load_ships());
    static const struct { f32 x, vx; int plain, pilot; } shot[] = {
        { 0.0f, 0.0f, 1, 1 },           /* dead ahead */
        { 17.0f, 0.0f, 1, 0 },          /* 20 degrees off and lying still */
        { 17.0f, -6.0f, 1, 1 },         /* the same, coming across to the middle */
        { 0.0f, 8.0f, 1, 0 },           /* ahead now, soon far to the side */
    };
    for (size_t k = 0; k < sizeof(shot) / sizeof(shot[0]); k++) {
        for (int pilot = 0; pilot < 2; pilot++) {
            bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
            bot_target_t target = { bc_make_ship_id(1), s->cls, { shot[k].x, 47.0f, 0.0f },
                                    { shot[k].vx, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
                                    { 0.0f, 0.0f, 1.0f }, false };
            s->weapons = BOT_TORPEDOES;
            s->torpedo = bc_registry_get_torpedo(&g_reg, s->cls, 0);
            s->pilot_gate = pilot != 0;
            memset(&g_sent, 0, sizeof(g_sent));
            for (int i = 0; i < 40; i++)
                bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
            ASSERT_EQ_INT(g_sent.torpedo, pilot ? shot[k].pilot : shot[k].plain);
        }
    }
}

/* A captain flies as fast as people do in the same spot, by its draw. */
TEST(a_captain_flies_at_the_speed_it_drew)
{
    ASSERT(load_ships());
    static const struct { f32 pace, share; } draw[] = {
        { 0.0f, 0.11f }, { 0.25f, 0.78f }, { 1.0f, 1.0f },
    };
    for (size_t k = 0; k < sizeof(draw) / sizeof(draw[0]); k++) {
        bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
        bot_mind_t mind;
        bot_mind_init(&mind, 5, 0.0f);
        said_t said = { 0, 0, 0 };
        bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
        bot_contact_t c = { 0 };
        c.ship.object_id = bc_make_ship_id(1);
        c.ship.cls = s->cls;
        c.ship.pos = bc_vec3_add(s->st.pos, bc_vec3_scale(s->st.fwd, 900.0f));
        c.ship.fwd = (bc_vec3_t){ 0, -1, 0 };
        c.ship.up = (bc_vec3_t){ 0, 0, 1 };
        c.hull = c.shields = 1.0f;
        c.enemy = true;
        bot_mind_tick(&mind, s, &self, &c, 1, 0.05f, hear, &said);
        for (int t = 0; t < 1200; t++) {        /* a minute, one manoeuvre */
            mind.move = MOVE_RUN;
            mind.move_sec = 30.0f;
            mind.threat_sec = 0.0f;
            mind.pace = draw[k].pace;
            s->st.pos = (bc_vec3_t){ 0, 0, 0 };
            bot_mind_tick(&mind, s, &self, &c, 1, 0.05f, hear, &said);
        }
        ASSERT(fabsf(s->st.speed / s->cls->max_speed - draw[k].share) < 0.03f);
    }
}

/* A captain nearer than the range it drew opens out, and is told its ranges by
 * its own banks and tubes. */
TEST(a_captain_keeps_its_distance)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    s->torpedo = bc_registry_get_torpedo(&g_reg, s->cls, 0);
    bot_mind_t mind;
    bot_mind_init(&mind, 5, 0.0f);
    said_t said = { 0, 0, 0 };
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    static bot_contact_t c[3];
    memset(c, 0, sizeof(c));
    for (int i = 0; i < 3; i++) {
        c[i].ship.object_id = bc_make_ship_id(i + 1);
        c[i].ship.cls = s->cls;
        c[i].ship.fwd = (bc_vec3_t){ 0, -1, 0 };
        c[i].ship.up = (bc_vec3_t){ 0, 0, 1 };
        c[i].hull = c[i].shields = 1.0f;
        c[i].enemy = true;
    }
    c[0].ship.pos = bc_vec3_add(s->st.pos, bc_vec3_scale(s->st.fwd, 5.0f));
    bot_mind_tick(&mind, s, &self, c, 1, 0.05f, hear, &said);
    ASSERT(s->phaser_range > 100.0f);             /* banks rated 60: 120 and more */
    ASSERT(s->torpedo_range > 140.0f);            /* a photon steers that far */
    mind.move = MOVE_SWEEP;
    mind.move_sec = 0.0f;
    mind.threat_sec = 0.0f;
    bot_mind_tick(&mind, s, &self, c, 1, 0.05f, hear, &said);
    ASSERT_EQ_INT(mind.move, MOVE_OPEN);
    ASSERT(mind.range > 5.0f / 0.6f);
    /* With ships crowding one side it leaves by the other. */
    c[1].ship.pos = bc_vec3_add(s->st.pos, (bc_vec3_t){ 20.0f, 0.0f, 0.0f });
    c[2].ship.pos = bc_vec3_add(s->st.pos, (bc_vec3_t){ 25.0f, 0.0f, 0.0f });
    bot_mind_tick(&mind, s, &self, c, 3, 0.05f, hear, &said);
    ASSERT(mind.away.x < 0.0f);
}

TEST(torpedoes_leave_one_tube_at_a_time)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    bot_target_t target = { bc_make_ship_id(1), s->cls, { 0.0f, 50.0f, 0.0f },
                            { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
                            { 0.0f, 0.0f, 1.0f }, false };
    s->weapons = BOT_TORPEDOES;
    s->torpedo = bc_registry_get_torpedo(&g_reg, s->cls, 0);
    memset(&g_sent, 0, sizeof(g_sent));
    for (int i = 0; i < 40; i++) bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    ASSERT_EQ_INT(g_sent.torpedo, 1);
    ASSERT_EQ_INT(g_sent.last[5], 2);        /* slot 0 is player 2 */
    for (int i = 0; i < 1000; i++) bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    ASSERT_EQ_INT(g_sent.torpedo, 4);        /* the four forward tubes, once each */

    target.pos = (bc_vec3_t){ 50.0f, 0.0f, 0.0f };      /* no tube bears */
    s = galaxy_at(0.0f, 0.0f, 0.0f);
    s->weapons = BOT_TORPEDOES;
    s->torpedo = bc_registry_get_torpedo(&g_reg, s->cls, 0);
    memset(&g_sent, 0, sizeof(g_sent));
    for (int i = 0; i < 100; i++) bot_ship_fire(s, &target, 0.01f, note_sent, NULL);
    ASSERT_EQ_INT(g_sent.torpedo, 0);
}

static const bc_ship_class_t *ship_named(const char *name)
{
    for (int i = 0; i < g_reg.ship_count; i++)
        if (strcmp(g_reg.ships[i].name, name) == 0) return &g_reg.ships[i];
    return NULL;
}

/* A ship at the origin, facing +Y, that fires the given weapons and no others. */
static bot_ship_t *armed(const char *name, int weapons)
{
    static bot_ship_t s;
    const bc_ship_class_t *cls = ship_named(name);
    if (!cls) return NULL;
    memset(&s, 0, sizeof(s));
    s.weapons = weapons;
    bot_ship_init(&s, cls, bc_registry_find_ship_index(&g_reg, cls->species_id),
                  bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_projectile_def_t *bolt =
            bc_registry_find_projectile(&g_reg, cls->subsystems[i].projectile);
        if (strcmp(cls->subsystems[i].type, "pulse_weapon") == 0 && bolt)
        {
            s.pulse_speed = bolt->launch_speed;
            s.pulse_lifetime = bolt->lifetime;
        }
    }
    for (u8 kind = 0; kind < BC_MAX_AMMO_TYPES; kind++)
        s.kinds[kind] = bc_registry_get_torpedo(&g_reg, cls, kind);
    s.torpedo = s.kinds[0];
    return &s;
}

static bot_target_t still_at(const bc_ship_class_t *cls, bc_vec3_t pos)
{
    return (bot_target_t){ bc_make_ship_id(1), cls, pos, { 0, 0, 0 }, { 0, -1, 0 },
                           { 0, 0, 1 }, false };
}

static struct { int torpedoes, beams; } g_at_base;

static void note_at_base(void *ctx, const u8 *msg, int len)
{
    (void)ctx;
    (void)len;
    g_at_base.torpedoes += msg[0] == BC_OP_TORPEDO_FIRE;
    g_at_base.beams += msg[0] == BC_OP_START_FIRING;
}

/* Come to rest by the Starbase's hull, a ship may be well over 100 from its middle:
 * fire opened by that distance, these held their fire for a whole round. */
TEST(a_ship_at_rest_by_a_station_fires_on_it)
{
    static const char *const names[] = { "KessokLight", "KessokHeavy", "Akira", "Shuttle" };
    static const bc_vec3_t sides[] = { { 300, 0, 0 }, { -300, 0, 0 }, { 0, 300, 0 },
                                       { 0, -300, 0 }, { 0, 0, 300 }, { 0, 0, -300 } };
    const bc_ship_class_t *station;

    ASSERT(load_ships());
    station = bc_registry_find_ship(&g_reg, 30);
    ASSERT(station != NULL && station->hull.known);
    bot_obstacle_t base;
    memset(&base, 0, sizeof(base));
    base.cls = station;
    base.radius = bot_hull_reach(station);
    base.size = station->radius;
    base.mass = station->mass;
    base.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    bot_target_t target = still_at(station, base.pos);
    target.fwd = base.fwd;

    for (int n = 0; n < 4; n++) {
        for (int side = 0; side < 6; side++) {
            bot_ship_t *s = armed(names[n], BOT_PHASERS | BOT_TORPEDOES);
            ASSERT(s != NULL);
            s->st.pos = sides[side];
            s->behavior = BOT_ATTACK;
            memset(&g_at_base, 0, sizeof(g_at_base));
            for (int tick = 0; tick < 1800; tick++) {
                bot_ship_look_out(s, &base, 1);
                bot_ship_fly(s, &base, 0.1f);
                bot_ship_fire(s, &target, 0.1f, note_at_base, NULL);
            }
            if (g_at_base.torpedoes + g_at_base.beams == 0)
                printf("%s from side %d rests %.0f off and holds its fire\n", names[n],
                       side, bc_vec3_dist(s->st.pos, base.pos));
            ASSERT(g_at_base.torpedoes + g_at_base.beams > 0);
        }
    }
}

/* Going after somebody on the far side of a station, a captain at speed goes past its
 * arms: steering off the nearest part alone flew these into another. */
TEST(a_captain_does_not_fly_into_a_station_on_the_way)
{
    static const char *const names[] = { "Vorcha", "Sovereign", "Galaxy" };
    const bc_ship_class_t *station;
    int hits = 0;

    ASSERT(load_ships());
    station = bc_registry_find_ship(&g_reg, 30);
    ASSERT(station != NULL && station->hull.known);
    bot_obstacle_t base;
    memset(&base, 0, sizeof(base));
    base.cls = station;
    base.radius = bot_hull_reach(station);
    base.size = station->radius;
    base.mass = station->mass;
    base.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };

    for (int n = 0; n < 3; n++) {
        for (int from = 0; from < 24; from++) {
            bot_ship_t *s = armed(names[n], BOT_PHASERS);
            ASSERT(s != NULL);
            const f32 turn = (f32)from * 0.2618f, high = (f32)(from % 5 - 2) * 30.0f;
            s->st.pos = (bc_vec3_t){ 200.0f * cosf(turn), 200.0f * sinf(turn), high };
            s->st.fwd = bc_vec3_normalize(bc_vec3_scale(s->st.pos, -1.0f));
            s->st.up = bc_vec3_normalize(bc_vec3_cross(
                bc_vec3_cross(s->st.fwd, (bc_vec3_t){ 0.0f, 0.0f, 1.0f }), s->st.fwd));
            s->st.speed = s->cls->max_speed;
            s->behavior = BOT_ATTACK;
            bot_obstacle_t target = base;     /* a ship across the station */
            target.cls = s->cls;
            target.radius = bot_hull_reach(s->cls);
            target.size = s->cls->radius;
            target.pos = bc_vec3_scale(s->st.pos, -0.6f);
            bool touching = false;
            bot_impact_t hit;
            for (int tick = 0; tick < 900; tick++) {
                bot_ship_look_out(s, &base, 1);
                bot_ship_fly(s, &target, 0.1f);
                if (bot_ship_bump(s, &base, &touching, 0.1f, &hit)) {
                    hits++;
                    break;
                }
            }
        }
    }
    if (hits) printf("%d of 72 flew into the station\n", hits);
    ASSERT(hits == 0);
}

static struct { f32 when[64], dir[64][3]; i32 weapon[64]; int count; f32 now; } g_shots;

static void note_shot(void *ctx, const u8 *msg, int len)
{
    (void)ctx;
    int at = msg[0] == BC_OP_PULSE_FIRE ? BC_OP_PULSE_FIRE : BC_OP_TORPEDO_FIRE;
    if (msg[0] != at || g_shots.count >= 64) return;
    int n = g_shots.count++;
    g_shots.when[n] = g_shots.now;
    memcpy(&g_shots.weapon[n], msg + 1, 4);
    bc_torpedo_event_t torp;
    bc_pulse_event_t pulse;
    if (msg[0] == BC_OP_TORPEDO_FIRE && bc_parse_torpedo_fire(msg, len, &torp)) {
        g_shots.dir[n][0] = torp.vel_x;
        g_shots.dir[n][1] = torp.vel_y;
        g_shots.dir[n][2] = torp.vel_z;
    } else if (msg[0] == BC_OP_PULSE_FIRE && bc_parse_pulse_fire(msg, len, &pulse)) {
        g_shots.dir[n][0] = pulse.dir_x;
        g_shots.dir[n][1] = pulse.dir_y;
        g_shots.dir[n][2] = pulse.dir_z;
    }
}

/* Fire for so long, a frame of 0.01 s at a time, the charge kept full. */
static void shoot(bot_ship_t *s, const bot_target_t *target, f32 seconds)
{
    memset(&g_shots, 0, sizeof(g_shots));
    for (int i = 0; i < (int)(seconds * 100.0f + 0.5f); i++) {
        for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) s->st.phaser_charge[b] = 100.0f;
        g_shots.now = (f32)i * 0.01f;
        bot_ship_fire(s, target, 0.01f, note_shot, NULL);
    }
}

/* A cannon is looked at every 0.33 s and fires once its hardpoint's cooldown is
 * over: 0.2 s is one look (0.33), 0.8 three (0.99), 1.6 five (1.65). */
TEST(cannons_wait_their_own_cooldown_on_the_weapon_update)
{
    ASSERT(load_ships());
    static const struct { const char *ship; f32 cooldown, gap; } want[] = {
        { "BirdOfPrey", 0.2f, 0.33f }, { "Marauder", 0.3f, 0.33f },
        { "Vorcha", 0.8f, 0.99f }, { "CardHybrid", 10.0f, 10.23f },
    };
    for (int w = 0; w < 4; w++) {
        bot_ship_t *s = armed(want[w].ship, BOT_PULSES);
        ASSERT(s);
        for (int i = 0; i < s->cls->subsystem_count; i++)
            if (strcmp(s->cls->subsystems[i].type, "pulse_weapon") == 0)
                ASSERT(fabsf(s->cls->subsystems[i].cooldown_time - want[w].cooldown) < 1e-4f);
        bot_target_t target = still_at(s->cls, (bc_vec3_t){ 0, 40, 0 });
        shoot(s, &target, 25.0f);
        int first = 0, second = -1;
        for (int n = 1; n < g_shots.count && second < 0; n++)
            if (g_shots.weapon[n] == g_shots.weapon[first]) second = n;
        ASSERT(second > 0);
        ASSERT(fabsf(g_shots.when[second] - g_shots.when[first] - want[w].gap) < 0.02f);
    }
}

/* A Warbird's cannons are single-fire: one a weapon update, all four in turn,
 * each again 1.65 s after its last. A Vor'cha's two go together. */
TEST(a_single_fire_group_fires_one_cannon_a_weapon_update)
{
    ASSERT(load_ships());
    bot_ship_t *s = armed("Warbird", BOT_PULSES);
    ASSERT(s && s->cls->pulses_single);
    bot_target_t target = still_at(s->cls, (bc_vec3_t){ 0, 40, 0 });
    shoot(s, &target, 1.8f);
    ASSERT_EQ_INT(g_shots.count, 5);          /* at 0, .33, .66, .99 and 1.65; the next at 1.98 */
    for (int n = 1; n < 4; n++) {
        ASSERT(fabsf(g_shots.when[n] - g_shots.when[n - 1] - 0.33f) < 0.02f);
        for (int m = 0; m < n; m++) ASSERT(g_shots.weapon[n] != g_shots.weapon[m]);
    }
    ASSERT_EQ_INT(g_shots.weapon[4], g_shots.weapon[0]);
    ASSERT(fabsf(g_shots.when[4] - g_shots.when[0] - 1.65f) < 0.02f);

    s = armed("Vorcha", BOT_PULSES);
    ASSERT(s && !s->cls->pulses_single);
    target = still_at(s->cls, (bc_vec3_t){ 0, 40, 0 });
    shoot(s, &target, 0.3f);
    ASSERT_EQ_INT(g_shots.count, 2);
}

/* Does the first cannon of a resting or moving Warbird fire at a target so placed
 * from it, closing along -Y if tvy is negative? */
static bool cannon_fires(const bc_ship_class_t *bare, f32 x, f32 y, f32 z, f32 tvy,
                         f32 speed)
{
    bot_ship_t *s = armed("Warbird", BOT_PULSES);
    int first = 0;
    while (first < s->cls->subsystem_count &&
           strcmp(s->cls->subsystems[first].type, "pulse_weapon") != 0) first++;
    bc_vec3_t from = s->cls->subsystems[first].damage_point;
    s->st.speed = speed;
    bot_target_t t = still_at(bare, (bc_vec3_t){ from.x + x, from.y + y, from.z + z });
    t.vel.y = tvy;
    shoot(s, &t, 0.01f);
    return g_shots.count == 1 && g_shots.weapon[0] == s->st.subsys_obj_id[first];
}

/* A Warbird cannon bolt is 43 fast and lives 8 s: a resting target is in reach
 * out to 344 from the cannon, and farther while the two close. The arcs are 20
 * degrees to each side and up or down of the cannon, and the ship's own motion is
 * taken off the point they are asked about. */
TEST(a_cannon_fires_only_where_its_bolt_can_arrive_and_its_arcs_reach)
{
    ASSERT(load_ships());
    bot_ship_t *s = armed("Warbird", BOT_PULSES);
    ASSERT(s && s->pulse_speed == 43.0f && s->pulse_lifetime == 8.0f);

    /* A target with no hull to aim at, so that the point is where it is. */
    static bc_ship_class_t bare;
    bare = *s->cls;
    bare.subsystem_count = 0;
    bare.ser_list.count = 0;

    ASSERT(cannon_fires(&bare, 0.0f, 343.0f, 0.0f, 0.0f, 0.0f));
    ASSERT(!cannon_fires(&bare, 0.0f, 345.0f, 0.0f, 0.0f, 0.0f));
    ASSERT(cannon_fires(&bare, 0.0f, 380.0f, 0.0f, -5.0f, 0.0f));     /* closing at 48: 384 */
    ASSERT(!cannon_fires(&bare, 0.0f, 390.0f, 0.0f, -5.0f, 0.0f));

    f32 in = tanf(0.349066f - 0.005f), out = tanf(0.349066f + 0.005f);
    ASSERT(cannon_fires(&bare, 100.0f * in, 100.0f, 0.0f, 0.0f, 0.0f));
    ASSERT(!cannon_fires(&bare, 100.0f * out, 100.0f, 0.0f, 0.0f, 0.0f));
    ASSERT(cannon_fires(&bare, 0.0f, 100.0f, 100.0f * in, 0.0f, 0.0f));
    ASSERT(!cannon_fires(&bare, 0.0f, 100.0f, 100.0f * out, 0.0f, 0.0f));
    ASSERT(cannon_fires(&bare, 0.0f, 100.0f, -100.0f * in, 0.0f, 0.0f));
    ASSERT(!cannon_fires(&bare, 0.0f, 100.0f, -100.0f * out, 0.0f, 0.0f));

    /* At 4 along +Y a bolt closes at 47 and gains 4 * 100 / 47 = 8.5 forward, so
     * the arcs see the point 91.5 ahead: a side offset in the arc for a resting
     * ship is outside it for a moving one. */
    ASSERT(cannon_fires(&bare, 34.0f, 100.0f, 0.0f, 0.0f, 0.0f));
    ASSERT(!cannon_fires(&bare, 34.0f, 100.0f, 0.0f, 0.0f, 4.0f));
    ASSERT(cannon_fires(&bare, 32.0f, 100.0f, 0.0f, 0.0f, 4.0f));
}

/* Does a resting Warbird's forward tube fire at a point so placed from it? */
static bool tube_fires(const bc_ship_class_t *bare, f32 x, f32 y, f32 z)
{
    bot_ship_t *s = armed("Warbird", BOT_TORPEDOES);
    int fwd = 0;
    while (fwd < s->cls->subsystem_count &&
           strcmp(s->cls->subsystems[fwd].type, "torpedo_tube") != 0) fwd++;
    bc_vec3_t from = s->cls->subsystems[fwd].damage_point;
    bot_target_t t = still_at(bare, (bc_vec3_t){ from.x + x, from.y + y, from.z + z });
    shoot(s, &t, 0.01f);
    return g_shots.count == 1 && g_shots.weapon[0] == s->st.subsys_obj_id[fwd];
}

/* 30 degrees to each side and 30 up or down, each by itself, from the tube, about
 * the place the target is at, however fast it moves. */
TEST(a_tube_bears_on_where_the_target_is_within_a_square_arc)
{
    ASSERT(load_ships());
    static bc_ship_class_t bare;
    bare = *ship_named("Warbird");
    bare.subsystem_count = 0;
    bare.ser_list.count = 0;

    f32 in = tanf(0.5235984f - 0.005f), out = tanf(0.5235984f + 0.005f);
    ASSERT(tube_fires(&bare, 50.0f * in, 50.0f, 0.0f));
    ASSERT(!tube_fires(&bare, 50.0f * out, 50.0f, 0.0f));
    ASSERT(tube_fires(&bare, -50.0f * in, 50.0f, 0.0f));
    ASSERT(!tube_fires(&bare, -50.0f * out, 50.0f, 0.0f));
    ASSERT(tube_fires(&bare, 0.0f, 50.0f, 50.0f * in));
    ASSERT(!tube_fires(&bare, 0.0f, 50.0f, 50.0f * out));
    ASSERT(tube_fires(&bare, 50.0f * in, 50.0f, 50.0f * in));   /* a corner: 39 off */
    ASSERT(!tube_fires(&bare, 0.0f, -50.0f, 0.0f));             /* the aft tube's */

    /* Crossing fast: it would be out of the arc where it is going. */
    bot_ship_t *s = armed("Warbird", BOT_TORPEDOES);
    bot_target_t t = still_at(&bare, (bc_vec3_t){ 0, 60, 0 });
    t.vel.x = 40.0f;
    shoot(s, &t, 0.01f);
    ASSERT_EQ_INT(g_shots.count, 1);
}

/* The message carries the way the torpedo flies off: along the tube at the launch
 * speed plus the ship's velocity, wherever in the arc the target is. */
TEST(a_torpedo_leaves_along_its_tube_not_at_the_target)
{
    ASSERT(load_ships());
    bot_ship_t *s = armed("Warbird", BOT_TORPEDOES);
    bot_target_t t = still_at(s->cls, (bc_vec3_t){ 20, 60, 10 });
    shoot(s, &t, 0.01f);
    ASSERT_EQ_INT(g_shots.count, 1);
    ASSERT(fabsf(g_shots.dir[0][0]) < 0.01f && g_shots.dir[0][1] > 0.999f &&
           fabsf(g_shots.dir[0][2]) < 0.01f);

    /* Pushed sideways at 7.5: 7.5 across to the launch speed's 10 along. */
    s = armed("Warbird", BOT_TORPEDOES);
    s->push = (bc_vec3_t){ 7.5f, 0, 0 };
    ASSERT(s->torpedo->launch_speed == 10.0f);
    shoot(s, &t, 0.01f);
    ASSERT_EQ_INT(g_shots.count, 1);
    ASSERT(fabsf(g_shots.dir[0][0] - 0.6f) < 0.01f);
    ASSERT(fabsf(g_shots.dir[0][1] - 0.8f) < 0.01f);

    s = armed("Warbird", BOT_TORPEDOES);                /* and aft, along -Y */
    t = still_at(s->cls, (bc_vec3_t){ -10, -60, 0 });
    shoot(s, &t, 0.01f);
    ASSERT_EQ_INT(g_shots.count, 1);
    ASSERT(g_shots.dir[0][1] < -0.999f);
}

static void expect_shots(const f32 *when, int n, bool *ok)
{
    *ok = g_shots.count == n;
    for (int i = 0; *ok && i < n; i++) *ok = fabsf(g_shots.when[i] - when[i]) < 0.02f;
    if (!*ok)
        for (int i = 0; i < g_shots.count; i++)
            printf("\n    shot %d at %.2f", i, (double)g_shots.when[i]);
}

/* A Warbird tube holds two, fires the second 2 s after the first and reloads each
 * place in 10 s. At 0.33 s an update that is 2.31 and 10.23. */
TEST(a_tube_holds_its_ready_torpedoes_and_reloads_each_place)
{
    ASSERT(load_ships());
    bot_ship_t *s = armed("Warbird", BOT_TORPEDOES);
    ASSERT_EQ_INT(s->tube[0].ready, 2);
    ASSERT_EQ_INT(s->tube[1].ready, 2);
    bot_target_t t = still_at(s->cls, (bc_vec3_t){ 0, 60, 0 });
    bool ok;
    shoot(s, &t, 13.0f);
    const f32 full[] = { 0.0f, 2.31f, 10.23f, 12.54f };
    expect_shots(full, 4, &ok);
    ASSERT(ok);

    /* At half power a place takes twice as long: 61 updates, 20.13 s. */
    s = armed("Warbird", BOT_TORPEDOES);
    int tube = 0;
    while (strcmp(s->cls->subsystems[tube].type, "torpedo_tube") != 0) tube++;
    int entry = -1;
    for (int i = 0; i < s->cls->ser_list.count; i++)
        if (s->cls->ser_list.entries[i].hp_index == s->cls->subsystems[tube].parent_idx)
            entry = i;
    ASSERT(entry >= 0);
    s->st.power_pct[entry] = 50;
    s->st.efficiency[entry] = 1.0f;
    shoot(s, &t, 23.0f);
    const f32 slow[] = { 0.0f, 2.31f, 20.13f, 22.44f };
    expect_shots(slow, 4, &ok);
    ASSERT(ok);

    /* Two shots without power to reload: each place still reloads once it has. */
    s = armed("Warbird", BOT_TORPEDOES);
    s->st.power_pct[entry] = 0;
    shoot(s, &t, 3.0f);
    ASSERT_EQ_INT(g_shots.count, 2);
    s->st.power_pct[entry] = 100;
    s->st.efficiency[entry] = 1.0f;
    shoot(s, NULL, 12.0f);
    ASSERT_EQ_INT(s->tube[0].ready, 2);
    ASSERT_EQ_INT(s->tube[1].ready, 2);
}

/* A shot takes one of the store, and a tube reloads only while one is left that
 * is in no tube: of four the aft tube holds two, of five one is spare. */
TEST(a_ship_carries_only_so_many_torpedoes_of_a_kind)
{
    ASSERT(load_ships());
    const bc_ship_class_t *sov = ship_named("Sovereign");
    ASSERT(sov && sov->torpedo_store[0] == 200 && sov->torpedo_store[1] == 60 &&
           sov->torpedo_store[2] == 0);
    ASSERT_EQ_INT(ship_named("Warbird")->torpedo_store[0], 300);

    static bc_ship_class_t few;
    static bot_ship_t s;
    bool ok;
    for (int carried = 4; carried <= 5; carried++) {
        few = *ship_named("Warbird");
        few.torpedo_store[0] = carried;
        memset(&s, 0, sizeof(s));
        s.weapons = BOT_TORPEDOES;
        bot_ship_init(&s, &few, 0, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
        s.torpedo = bc_registry_get_torpedo(&g_reg, &few, 0);
        bot_target_t t = still_at(&few, (bc_vec3_t){ 0, 60, 0 });
        shoot(&s, &t, 14.0f);
        const f32 when[] = { 0.0f, 2.31f, 10.23f };
        expect_shots(when, carried == 4 ? 2 : 3, &ok);
        ASSERT(ok);
        ASSERT_EQ_INT(s.store[0], carried - g_shots.count);
    }

    few.torpedo_store[0] = 1;               /* one for two tubes */
    bot_ship_init(&s, &few, 0, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    ASSERT_EQ_INT(s.tube[0].ready, 1);
    ASSERT_EQ_INT(s.tube[1].ready, 0);
}

/* A change of kind empties the tubes, and they reload over their own delay: a
 * Sovereign's 40 s is 122 updates, 40.26 s. It goes round the kinds it has. */
TEST(another_kind_of_torpedo_empties_the_tubes_and_leaves_at_its_own_speed)
{
    ASSERT(load_ships());
    bot_ship_t *s = armed("Sovereign", BOT_TORPEDOES);
    ASSERT_EQ_INT(bot_ship_next_kind(s), 1);
    bot_ship_load_kind(s, 1);
    ASSERT_EQ_INT(s->st.torpedo_type, 1);
    for (int k = 0; k < 6; k++) ASSERT_EQ_INT(s->tube[k].ready, 0);
    ASSERT(s->torpedo == s->kinds[1] && s->torpedo->launch_speed == 22.0f);
    ASSERT_EQ_INT(s->store[0], 200);            /* nothing was shot */

    bot_target_t t = still_at(s->cls, (bc_vec3_t){ 0, 60, 0 });
    shoot(s, &t, 40.2f);
    ASSERT_EQ_INT(g_shots.count, 0);
    shoot(s, &t, 0.2f);
    ASSERT_EQ_INT(g_shots.count, 1);
    ASSERT_EQ_INT(s->store[1], 59);

    ASSERT_EQ_INT(bot_ship_next_kind(s), 0);    /* the third kind: none carried */
    s->store[0] = 0;
    ASSERT_EQ_INT(bot_ship_next_kind(s), -1);
    s->store[2] = 1;
    ASSERT_EQ_INT(bot_ship_next_kind(s), 2);
    ASSERT_EQ_INT(bot_ship_next_kind(armed("Galaxy", BOT_TORPEDOES)), -1);

    /* Pushed sideways at 22, a quantum torpedo leaves at 45 degrees. */
    s = armed("Sovereign", BOT_TORPEDOES);
    bot_ship_load_kind(s, 1);
    shoot(s, &t, 40.2f);
    s->push = (bc_vec3_t){ 22.0f, 0, 0 };
    s->st.pos = (bc_vec3_t){ 0, 0, 0 };
    shoot(s, &t, 0.2f);
    ASSERT_EQ_INT(g_shots.count, 1);
    ASSERT(fabsf(g_shots.dir[0][0] - g_shots.dir[0][1]) < 0.01f);
}

/* What a stock Galaxy reported after ramming a resting Akira at 7.85. */
TEST(collision_reports_match_a_stock_client)
{
    static bot_ship_t galaxy;
    const bc_ship_class_t *akira;
    bot_obstacle_t other;
    bot_impact_t hit;
    bc_collision_event_t ev;
    u8 msg[32];
    int idx;

    ASSERT(load_ships());
    galaxy = *galaxy_at(0.0f, 0.0f, 0.0f);
    akira = bc_registry_find_ship(&g_reg, 1);
    ASSERT(akira != NULL);
    galaxy.st.speed = 7.85f;
    memset(&other, 0, sizeof(other));
    other.pos = bc_vec3_scale(galaxy.st.fwd, 3.88f);
    other.vel = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    other.radius = bot_hull_reach(akira);
    other.mass = akira->mass;
    other.size = akira->radius;
    bool touching = false;
    ASSERT(bot_ship_bump(&galaxy, &other, &touching, 0.01f, &hit));
    ASSERT(fabsf(hit.force - 694.55f) < 2.0f);

    idx = bot_build_collision(&galaxy, &hit, 1, msg, sizeof(msg));
    ASSERT_EQ_INT(idx, 26);
    ASSERT(bc_parse_collision_effect(msg, idx, &ev));
    ASSERT_EQ_INT(ev.source_object_id, 0);
    ASSERT_EQ_INT(ev.target_object_id, galaxy.st.object_id);
    ASSERT_EQ_INT(ev.contact_count, 1);
    ASSERT(ev.contacts[0].dir_y > 120 && abs(ev.contacts[0].dir_x) < 3 &&
           abs(ev.contacts[0].dir_z) < 3);
    /* How far out the hulls meet, not a figure for every ship: that decides what is
     * reached. */
    ASSERT(hit.reach > 0.0f && hit.reach <= galaxy.cls->radius);
    ASSERT(fabsf((f32)ev.contacts[0].distance -
                 hit.reach / galaxy.cls->radius * 255.0f) <= 1.0f);
    ASSERT(bot_build_collision(&galaxy, &hit, 1, msg, 25) < 0);
    ASSERT_EQ_INT(bot_build_collision(&galaxy, &hit, 2, msg, sizeof(msg)), 30);
    ASSERT(bc_parse_collision_effect(msg, 30, &ev));
    ASSERT_EQ_INT(ev.contact_count, 2);
    ASSERT(ev.contacts[0].dir_x * ev.contacts[1].dir_x < 0);
}

/* The Starbase's sphere is several times its hull: held off by the sphere, an attacker
 * stops 170 from its middle and no bot ever comes near it. */
TEST(an_attacker_comes_close_to_a_stations_hull)
{
    static bot_ship_t galaxy;
    bot_obstacle_t base;
    bc_vec3_t point;
    const bc_ship_class_t *station;

    ASSERT(load_ships());
    station = bc_registry_find_ship(&g_reg, 30);
    ASSERT(station != NULL && station->hull.known);
    memset(&base, 0, sizeof(base));
    base.cls = station;
    base.radius = bot_hull_reach(station);
    base.size = station->radius;
    base.mass = station->mass;
    base.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    bc_hull_pose_t pose = { station, base.pos, base.fwd, base.up };

    galaxy = *galaxy_at(300.0f, 0.0f, 20.0f);
    galaxy.behavior = BOT_ATTACK;
    for (int tick = 0; tick < 1800; tick++) {
        bot_ship_look_out(&galaxy, &base, 1);
        bot_ship_fly(&galaxy, &base, 0.1f);
        ASSERT(bc_hull_nearest(&pose, galaxy.st.pos, &point) > 8.0f);
    }
    f32 off = bc_hull_nearest(&pose, galaxy.st.pos, &point);
    ASSERT(off < 60.0f);
}

/* Ships are far from round: an Akira over a Galaxy is met far closer than one behind it.
 * That touches it 5.5 away on the original. */
TEST(hulls_meet_as_hulls)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0.0f, 0.0f, 0.0f);
    bot_obstacle_t other;
    bot_impact_t hit;
    memset(&other, 0, sizeof(other));
    other.cls = bc_registry_find_ship(&g_reg, 1);
    ASSERT(other.cls != NULL && other.cls->hull.known && s->cls->hull.known);
    other.radius = bot_hull_reach(other.cls);
    other.size = other.cls->radius;
    other.mass = other.cls->mass;
    other.fwd = s->st.fwd;
    other.up = s->st.up;
    f32 round = other.radius + bot_hull_reach(s->cls);

    f32 meet[2];
    for (int above = 0; above < 2; above++) {
        bc_vec3_t way = above ? s->st.up : bc_vec3_scale(s->st.fwd, -1.0f);
        bool touching = false;
        f32 d = 12.0f;
        for (; d > 0.0f; d -= 0.02f) {
            other.pos = bc_vec3_scale(way, d);
            if (bot_ship_bump(s, &other, &touching, 0.01f, &hit)) break;
        }
        printf("[%s %.2f] ", above ? "above" : "behind", (double)d);
        meet[above] = d;
        ASSERT(touching);
        if (!above) ASSERT(bc_vec3_dot(hit.toward, way) > 0.5f);

        /* A little apart is not apart yet, much is. */
        other.pos = bc_vec3_scale(way, d + 0.3f);
        ASSERT(!bot_ship_bump(s, &other, &touching, 0.01f, &hit) && touching);
        other.pos = bc_vec3_scale(way, d + 1.5f);
        ASSERT(!bot_ship_bump(s, &other, &touching, 0.01f, &hit) && !touching);
    }
    ASSERT(fabsf(meet[0] - 5.5f) < 0.4f);
    ASSERT(meet[1] < 0.5f * round);
}

/* --- Transport --- */

/* Acknowledging one fragment takes a fifth byte, the fragment's number. */
TEST(fragment_acks_do_not_swallow_the_next_message)
{
    static bc_packet_t p;
    const u8 raw[] = { 0x01, 0x02, 0x01, 0x05, 0x00, 0x01, 0x02,
                       0x01, 0x06, 0x00, 0x00 };
    ASSERT(bc_transport_parse(raw, (int)sizeof(raw), &p));
    ASSERT_EQ_INT(p.msg_count, 2);
    ASSERT_EQ_INT(p.msgs[0].seq, 5);
    ASSERT_EQ_INT(p.msgs[0].payload_len, 1);
    ASSERT_EQ_INT(p.msgs[0].payload[0], 2);
    ASSERT_EQ_INT(p.msgs[1].seq, 6);
    ASSERT_EQ_INT(p.msgs[1].payload_len, 0);
}

/* What an idle stock game sends every five seconds is one byte long, and the
 * acknowledgements in the same packet come after it. */
TEST(idle_messages_have_no_length)
{
    static bc_packet_t p;
    const u8 alone[] = { 0x01, 0x01, 0x02 };
    ASSERT(bc_transport_parse(alone, (int)sizeof(alone), &p));
    ASSERT_EQ_INT(p.msg_count, 1);
    ASSERT_EQ_INT(p.msgs[0].type, BC_TRANSPORT_NOTHING);
    ASSERT_EQ_INT(p.msgs[0].payload_len, 0);

    const u8 with_ack[] = { 0x01, 0x02, 0x02, 0x01, 0x06, 0x00, 0x00 };
    ASSERT(bc_transport_parse(with_ack, (int)sizeof(with_ack), &p));
    ASSERT_EQ_INT(p.msg_count, 2);
    ASSERT_EQ_INT(p.msgs[1].type, BC_TRANSPORT_ACK);
    ASSERT_EQ_INT(p.msgs[1].seq, 6);
}

/* --- Joining --- */

/* A host that asks for every file check, as a stock server does, and keeps what
 * it is told. It ignores the first identity message, as if that got lost. */
typedef struct {
    bc_socket_t sock;
    bc_addr_t   bot;
    int  asked;               /* checks requested so far */
    int  identities;
    u8   identity[64];
    int  identity_len;
    int  parts;               /* fragments of the current answer */
    int  part_len[8];
    u8   answer[1024];
    int  answer_len;
    int  matched;             /* answers identical to the recorded ones */
} fake_host_t;

static const u8 FH_ROUNDS[] = { 0, 1, 2, 3, 0xFF };

static void fh_send(fake_host_t *h, const u8 *msg, int len)
{
    u8 pkt[512];
    pkt[0] = 0x01;
    pkt[1] = 1;
    memcpy(pkt + 2, msg, (size_t)len);
    alby_cipher_encrypt(pkt, (size_t)len + 2);
    bc_socket_send(&h->sock, &h->bot, pkt, len + 2);
}

static void fh_ask(fake_host_t *h)
{
    u8 msg[128];
    int n;
    if (h->asked >= (int)sizeof(FH_ROUNDS)) return;
    n = FH_ROUNDS[h->asked] == 0xFF
      ? bc_checksum_request_final_build(msg + 5, (int)sizeof(msg) - 5)
      : bc_checksum_request_build(msg + 5, (int)sizeof(msg) - 5,
                                  FH_ROUNDS[h->asked]);
    msg[0] = 0x32;
    msg[1] = (u8)(n + 5);
    msg[2] = 0x80;
    msg[3] = (u8)h->asked;
    msg[4] = 0x00;
    h->asked++;
    h->parts = h->answer_len = 0;
    fh_send(h, msg, n + 5);
}

static void fh_message(fake_host_t *h, const bc_transport_msg_t *m,
                       const bot_answers_t *want)
{
    if (m->type == BC_TRANSPORT_CONNECT) {
        const u8 welcome[6] = { 0x03, 0x06, 0xC0, 0x00, 0x00, 0x02 };
        fh_send(h, welcome, 6);
        fh_ask(h);
    } else if (m->type == BC_TRANSPORT_KEEPALIVE) {
        const u8 ack[4] = { 0x01, 0x01, 0x00, 0x02 };
        h->identities++;
        h->identity_len = m->payload_len;
        memcpy(h->identity, m->payload, (size_t)m->payload_len);
        if (h->identities > 1) fh_send(h, ack, 4);
    } else if (m->type == BC_TRANSPORT_RELIABLE && (m->flags & 0x80)) {
        bool split = (m->flags & BC_RELIABLE_FLAG_FRAGMENT) != 0;
        int skip = !split ? 0 : m->payload[0] == 0 ? 2 : 1;
        int len = m->payload_len - skip;
        const u8 ack[5] = { 0x01, (u8)(m->seq & 0xFF), (u8)(m->seq >> 8), split ? 1 : 0,
                            split ? m->payload[0] : 0 };
        fh_send(h, ack, split ? 5 : 4);
        if (h->parts >= 8 || h->answer_len + len > (int)sizeof(h->answer)) return;
        memcpy(h->answer + h->answer_len, m->payload + skip, (size_t)len);
        h->part_len[h->parts++] = len;
        h->answer_len += len;
        if (h->answer_len < want->list[h->asked - 1].len) return;
        if (h->answer_len == want->list[h->asked - 1].len &&
            memcmp(h->answer, want->list[h->asked - 1].data,
                   (size_t)h->answer_len) == 0)
            h->matched++;
        if (h->asked == 3)            /* round 2, as recorded */
            ASSERT(h->parts == 3 && h->part_len[0] == 405 &&
                   h->part_len[1] == 406 && h->part_len[2] == 21);
        fh_ask(h);
    }
}

TEST(joins_word_for_word_like_a_stock_client)
{
    static bot_client_t bot;
    static fake_host_t h;
    static bot_answers_t answers;
    static bc_packet_t pkt;
    u8 buf[1024];
    bc_addr_t addr;
    int got;
    const u8 name[] = { 'A', 0, 'c', 0, 'e', 0, 0, 0 };

    ASSERT(bot_answers_load(&answers, TB_ANSWERS));
    ASSERT_EQ_INT(answers.count, (int)sizeof(FH_ROUNDS));
    for (int i = 0; i < answers.count; i++)
        ASSERT_EQ_INT(answers.list[i].round, FH_ROUNDS[i]);
    ASSERT_EQ_INT(answers.list[4].len, 268);

    ASSERT(bc_net_init());
    memset(&bot, 0, sizeof(bot));
    memset(&h, 0, sizeof(h));
    ASSERT(bc_socket_open_at(&h.sock, htonl(0x7F000001), TB_HOST_PORT));
    snprintf(bot.name, sizeof(bot.name), "Ace");
    bot.answers = &answers;
    ASSERT(at_server(&addr));
    addr.port = htons(TB_HOST_PORT);
    ASSERT(bot_client_open(&bot, &addr));

    /* Until all has come, then 2 s more for what must not come: a third identity. */
    u32 all_ms = 0;
    for (u32 start = bc_ms_now();
         all_ms ? bc_ms_now() - all_ms < 2000 : bc_ms_now() - start < TB_WAIT_MS;
         Sleep(5)) {
        if (!all_ms && h.identities >= 2 && h.matched >= (int)sizeof(FH_ROUNDS))
            all_ms = bc_ms_now();
        while ((got = bc_socket_recv(&h.sock, &h.bot, buf, sizeof(buf))) > 0) {
            alby_cipher_decrypt(buf, (size_t)got);
            ASSERT(bc_transport_parse(buf, got, &pkt));
            for (int i = 0; i < pkt.msg_count; i++)
                fh_message(&h, &pkt.msgs[i], &answers);
        }
        bot_client_update(&bot, bc_ms_now());
    }
    ASSERT_EQ_INT(bot.state, BOT_JOINING);
    ASSERT_EQ_INT(h.matched, (int)sizeof(FH_ROUNDS));

    /* [C0][01][00][slot][ip:4][name]: again because the first was not
     * acknowledged, then never more. */
    ASSERT_EQ_INT(h.identities, 2);
    ASSERT_EQ_INT(h.identity_len, 16);
    ASSERT(h.identity[0] == 0xC0 && h.identity[1] == 1 && h.identity[2] == 0 &&
           h.identity[3] == 2);
    ASSERT(memcmp(h.identity + 8, name, sizeof(name)) == 0);

    bot_client_leave(&bot);
    bc_socket_close(&h.sock);
    bc_net_shutdown();
}

/* The number after the address in the connect at the head of the next packet. A bot
 * given goes on running meanwhile. */
static u32 next_connect_key(bc_socket_t *sock, bot_client_t *bot, u32 ms)
{
    u8 buf[1024];
    bc_packet_t pkt;
    bc_addr_t from;
    u32 key = 0;
    for (u32 start = bc_ms_now(); bc_ms_now() - start < ms; Sleep(5)) {
        if (bot) bot_client_update(bot, bc_ms_now());
        int got = bc_socket_recv(sock, &from, buf, sizeof(buf));
        if (got <= 0) continue;
        alby_cipher_decrypt(buf, (size_t)got);
        if (!bc_transport_parse(buf, got, &pkt) || pkt.msg_count < 1 ||
            pkt.msgs[0].type != BC_TRANSPORT_CONNECT || pkt.msgs[0].payload_len < 11)
            return 0;
        memcpy(&key, pkt.msgs[0].payload + 7, 4);
        return key;
    }
    return 0;
}

TEST(each_connection_has_its_own_number)
{
    static bot_client_t bot;
    bc_socket_t host;
    bc_addr_t addr;
    u32 first, again, second;

    ASSERT(bc_net_init());
    memset(&bot, 0, sizeof(bot));
    ASSERT(bc_socket_open_at(&host, htonl(0x7F000001), TB_HOST_PORT));
    snprintf(bot.name, sizeof(bot.name), "Ace");
    ASSERT(at_server(&addr));
    addr.port = htons(TB_HOST_PORT);

    ASSERT(bot_client_open(&bot, &addr));
    first = next_connect_key(&host, NULL, TB_WAIT_MS);
    again = next_connect_key(&host, &bot, TB_WAIT_MS); /* a resend, the same connection */
    bot_client_leave(&bot);
    while (next_connect_key(&host, NULL, 2000) != 0) { }

    ASSERT(bot_client_open(&bot, &addr));
    second = next_connect_key(&host, NULL, TB_WAIT_MS);
    bot_client_leave(&bot);
    bc_socket_close(&host);
    bc_net_shutdown();

    ASSERT(first != 0 && second != 0);
    ASSERT(again == first);
    ASSERT(second != first);
}

/* --- A live game --- */

static bc_test_server_t g_srv, g_bot;
static bc_test_client_t g_ann;
static rc_world_t       g_world;
static bool g_srv_up, g_ann_up;

static const char *g_bot_pos = "30,0,0";    /* where the next bot is told to appear */

static bool bot_start(const char *behavior, int seconds)
{
    char host[32], duration[16];
    snprintf(host, sizeof(host), "127.0.0.1:%d", TB_PORT);
    snprintf(duration, sizeof(duration), "%d", seconds);
    memset(&g_bot, 0, sizeof(g_bot));
#ifdef _WIN32
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "build\\openbc-bot.exe --join %s --name Rammy --behavior %s "
             "--respawn 2 --duration %s --game-dir %s --track bot_test_%d%s.tsv --pos %s",
             host, behavior, duration, TB_GAME_DIR, TB_PORT, test_part_tag(), g_bot_pos);
    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcess(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL,
                       NULL, &si, &g_bot.pi)) return false;
    test_server_registry_add(g_bot.pi.hProcess);
#else
    char track[64];
    snprintf(track, sizeof(track), "bot_test_%d%s.tsv", TB_PORT, test_part_tag());
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        execl("build/openbc-bot", "build/openbc-bot", "--join", host,
              "--name", "Rammy", "--behavior", behavior, "--duration", duration,
              "--respawn", "2",
              "--game-dir", TB_GAME_DIR,
              "--track", track, "--pos", g_bot_pos, (char *)NULL);
        _exit(1);
    }
    bc_test_watch_child(pid);
    g_bot.pid = pid;
    test_server_registry_add(pid);
#endif
    g_bot.running = true;
    return true;
}

static void pump(int ms)
{
    u32 start = bc_ms_now();
    do {
        int len = 0;
        (void)test_client_recv_msg(&g_ann, &len, 10);
    } while ((int)(bc_ms_now() - start) < ms);
}

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failed = true; \
        goto cleanup; \
    } \
} while (0)

#define WITHIN(ms, cond) do { \
    u32 w_start = bc_ms_now(); \
    while (!(cond) && (int)(bc_ms_now() - w_start) < (ms)) pump(20); \
    CHECK(cond); \
} while (0)

static bool ann_spawns(i32 id, f32 x)
{
    static bot_ship_t s;
    u8 msg[256];
    int idx = bc_registry_find_ship_index(&g_reg, 3);
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, id, 0, 2,
                  (bc_vec3_t){ x, 0.0f, 0.0f });
    int len = bot_build_spawn(&s, "Ann", "Multi1", msg, sizeof(msg));
    return len > 0 && test_client_send_reliable(&g_ann, msg, len);
}

static bool ann_reports_collision(i32 own_id, i32 other_id, f32 force)
{
    u8 raw[40];
    bc_buffer_t b;
    bc_buf_init(&b, raw, sizeof(raw));
    bool ok = bc_buf_write_u8(&b, 0x15) && bc_buf_write_i32(&b, 0x00008124) &&
              bc_buf_write_i32(&b, 0x00800050) && bc_buf_write_i32(&b, other_id) &&
              bc_buf_write_i32(&b, own_id) && bc_buf_write_u8(&b, 1) &&
              bc_buf_write_i32(&b, (i32)0xD9007E0Du) && bc_buf_write_f32(&b, force);
    return ok && test_client_send_reliable(&g_ann, raw, (int)b.pos);
}

/* Put Ann's ship at an offset from the bot, moving along +X. */
static bool ann_flies(i32 own_id, i32 other_id, f32 dx, f32 dy, f32 speed)
{
    static bot_ship_t s;
    u8 msg[128];
    const rc_ship_t *other = rc_find_ship(&g_world, other_id);
    int idx = bc_registry_find_ship_index(&g_reg, 3);
    if (!other) return false;
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, bc_registry_get_ship(&g_reg, idx), idx, own_id, 0, 2,
                  (bc_vec3_t){ other->pos[0] + dx, other->pos[1] + dy,
                               other->pos[2] });
    s.st.fwd = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
    s.st.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    s.st.speed = speed;
    /* From the first update on, as a game counts: it must never go back, or what comes
     * after is taken for old news and ignored. */
    static u32 began;
    if (!began) began = bc_ms_now() - 1000;
    f32 now = (f32)(bc_ms_now() - began) / 1000.0f;
    int len = bot_build_update(&s, now, true, msg, sizeof(msg));
    if (len <= 0 || !test_client_send_unreliable(&g_ann, msg, len)) return false;
    pump(200);
    return true;
}

/* Put Ann's ship at a place on the X axis, standing still. */
static bool ann_goes(i32 own_id, i32 other_id, f32 x)
{
    const rc_ship_t *other = rc_find_ship(&g_world, other_id);
    return other && ann_flies(own_id, other_id, x - other->pos[0], -other->pos[1], 0.0f);
}

/* Fly Ann's ship into the bot from a distance, then stop. The bot sees it coming and reports
 * being hit, which is what hurts it. Ann's own report hurts Ann. */
static bool ann_rams(i32 own_id, i32 other_id, f32 speed, f32 force)
{
    return ann_flies(own_id, other_id, -20.0f, 0.0f, 0.0f) &&
           ann_flies(own_id, other_id, -3.0f, 0.0f, speed) &&
           ann_flies(own_id, other_id, -3.0f, 0.0f, 0.0f) &&
           ann_reports_collision(own_id, other_id, force);
}

/* Condition of every part Ann was told about, 0-255 each, added up. */
static int health_points(i32 id, int *parts)
{
    const rc_ship_t *s = rc_find_ship(&g_world, id);
    int sum = 0, n = 0;
    for (int e = 0; s && e < RC_MAX_ENTRIES; e++) {
        if (!s->entry_seen[e]) continue;
        sum += s->entry_cond[e][0];
        n++;
    }
    if (parts) *parts = n;
    return sum;
}

/* Average condition, 0-255; -1 = none. */
static int health(i32 id)
{
    int n;
    int sum = health_points(id, &n);
    return n > 0 ? sum / n : -1;
}

/* What the parts Ann was told about are missing, added up. Not their sum: parts are
 * told a few at a time, so that grows while a ship is being hurt. */
static int harm(i32 id)
{
    int parts;
    int sum = health_points(id, &parts);
    return parts * 255 - sum;
}

/* Is it hurt beyond a scratch, which would be mended in a moment? A ram at speed takes
 * about 9 points off the hull alone. */
static bool is_hurt(i32 id, int harm_before)
{
    return harm(id) >= harm_before + 5;
}

/* Ram the bot until it is hurt, and end up beside it. Its copy of Ann's ship glides to
 * where she says she is, and may come to rest just as the two touch, which hurts nobody:
 * then she comes again. */
/* How long to hear of a blow before she comes again, in pumps of 20 ms: the parts'
 * conditions come a few at a time, so on a busy machine the news of one takes long, and
 * another ram meanwhile is a second real one. */
#define NEWS_PUMPS 1000

static bool ann_rams_till_it_hurts(i32 own_id, i32 other_id, f32 speed, f32 force)
{
    const int before = harm(other_id);
    if (!ann_rams(own_id, other_id, speed, force)) return false;
    for (int wait = 0; wait < NEWS_PUMPS && !is_hurt(other_id, before); wait++) pump(20);
    for (int run = 0; run < 6 && !is_hurt(other_id, before); run++) {
        if (!ann_flies(own_id, other_id, -15.0f, 0.0f, 0.0f)) return false;
        for (int wait = 0; wait < 100; wait++) pump(20);
        if (!ann_flies(own_id, other_id, -9.0f, 0.0f, 6.3f)) return false;
        for (int wait = 0; wait < NEWS_PUMPS && !is_hurt(other_id, before); wait++) pump(20);
        if (!ann_flies(own_id, other_id, -3.0f, 0.0f, 0.0f)) return false;
    }
    return is_hurt(other_id, before);
}

/* The bot's own record says the hull of a ship was damaged. */
static bool track_shows_hull_loss(const char *ship_name)
{
    char path[64];
    static char line[2048];
    snprintf(path, sizeof(path), "bot_test_%d%s.tsv", TB_PORT, test_part_tag());
    FILE *f = fopen(path, "r");
    bool found = false;
    while (f && fgets(line, sizeof(line), f)) {
        char kind[16], name[32];
        float hull;
        if (sscanf(line, "%*s %*s %15s %*s %31s %*s %*s %*s %*s %*s %f", kind,
                   name, &hull) == 3 &&
            strcmp(name, ship_name) == 0 && hull > 0.0f && hull < 99.0f)
            found = true;
    }
    if (f) fclose(f);
    return found;
}

TEST(bot_can_be_rammed_destroyed_and_rammed_again)
{
    bool failed = false;
    const i32 ann_ship = bc_make_ship_id(0), bot_ship = bc_make_ship_id(1);
    const i32 ann_ship2 = ann_ship + 0x22, bot_ship2 = bot_ship + 0x80;

    ASSERT(load_ships());
    ASSERT(bc_net_init());
    memset(&g_world, 0, sizeof(g_world));
    g_srv_up = g_ann_up = false;
    CHECK(g_srv_up = test_server_start(&g_srv, TB_PORT, TB_MANIFEST));
    CHECK(g_ann_up = test_client_connect_observed(&g_ann, TB_PORT, "Ann", 0,
                                                  TB_GAME_DIR, rc_on_message,
                                                  &g_world));
    CHECK(ann_spawns(ann_ship, 15.0f));     /* clear of the bot */
    CHECK(bot_start("idle", 600));     /* stays well past the last ram */

    /* Joins and appears where it was told to, undamaged. */
    WITHIN(TB_JOIN_MS, rc_find_ship(&g_world, bot_ship) != NULL);
    {
        const rc_ship_t *s = rc_find_ship(&g_world, bot_ship);
        CHECK(strcmp(s->name, "Rammy") == 0 && s->species == 3 && s->owner == 1);
        CHECK(fabsf(s->pos[0] - 30.0f) < 1.0f);
    }
    pump(2500);
    WITHIN(TB_WAIT_MS, health(bot_ship) == 255);

    /* Takes orders from chat, first, while it surely has engines: a ram can take them
     * all, and then it rightly stays where it is. Setting off scrapes it along Ann,
     * which it reports itself: it is hurt though Ann says nothing. */
    {
        CHECK(ann_flies(ann_ship, bot_ship, 0.0f, 7.0f, 0.0f)); /* ahead of it */
        pump(2500);                 /* until the server's copy of the ship is there */
        int was = harm(bot_ship);
        u8 msg[64];
        f32 x = rc_find_ship(&g_world, bot_ship)->pos[0];
        f32 y = rc_find_ship(&g_world, bot_ship)->pos[1];
        int len = bc_build_chat(msg, sizeof(msg), 2, false, "circle");
        CHECK(len > 0 && test_client_send_reliable(&g_ann, msg, len));
        /* Away from where it stood, whichever way: bouncing off Ann can turn it
         * back across its own line. */
        WITHIN(TB_WAIT_MS, hypotf(rc_find_ship(&g_world, bot_ship)->pos[0] - x,
                            rc_find_ship(&g_world, bot_ship)->pos[1] - y) > 1.0f);
        WITHIN(TB_WAIT_MS, harm(bot_ship) > was);
    }

    /* Told to stop, or its next ship would scrape along Ann again. */
    {
        u8 msg[64];
        int len = bc_build_chat(msg, sizeof(msg), 2, false, "stop");
        CHECK(len > 0 && test_client_send_reliable(&g_ann, msg, len));
        pump(300);
    }

    /* Rammed once: hurt, still there. */
    CHECK(ann_rams_till_it_hurts(ann_ship, bot_ship, 3.5f, 400.0f));
    pump(2500);
    CHECK(health(bot_ship) < 255 && health(bot_ship) > 0);
    CHECK(!rc_find_ship(&g_world, bot_ship)->exploding);

    /* Rammed to death: both ships go. It takes a few runs, each with time for the
     * server's copy of Ann's ship to fly it. */
    bool dead = false;
    for (int step = 0; step < 24 && !dead; step++) {
        bool back = step % 2 == 0;
        CHECK(ann_flies(ann_ship, bot_ship, back ? -15.0f : -9.0f, 0.0f,
                        back ? 0.0f : 6.3f));
        for (int wait = 0; wait < 100 && !dead; wait++) {
            pump(20);
            const rc_ship_t *s = rc_find_ship(&g_world, bot_ship);
            CHECK(s != NULL);
            dead = s->exploding;
        }
    }
    CHECK(dead);
    /* Ann's wreck must not lie where the bot comes back: it burns for up to 15 s and
     * is solid all that time. So it goes to a place of the map, not to one measured from
     * where the bot happened to die. */
    CHECK(ann_goes(ann_ship, bot_ship, -60.0f));
    pump(4500);
    CHECK(ann_reports_collision(ann_ship, bot_ship, 100000.0f));

    /* Comes back as a new object, whole again, and can be hit again. */
    CHECK(ann_spawns(ann_ship2, 0.0f));     /* clear of where the bot appears */
    /* once its wreck has burned out, which takes up to 15 s */
    WITHIN(TB_JOIN_MS, rc_find_ship(&g_world, bot_ship2) != NULL);
    pump(2000);
    WITHIN(TB_WAIT_MS, health(bot_ship2) == 255);
    CHECK(ann_rams_till_it_hurts(ann_ship2, bot_ship2, 3.5f, 400.0f));

    CHECK(g_world.malformed == 0);
    WITHIN(TB_WAIT_MS, track_shows_hull_loss("Rammy") && track_shows_hull_loss("Ann"));

cleanup:
    test_server_stop(&g_bot);
    if (g_ann_up) test_client_disconnect(&g_ann);
    if (g_srv_up) test_server_stop(&g_srv);
    bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

static int g_told_of_ships;

static void count_new_ships(void *ctx, const u8 *p, int len)
{
    (void)ctx;
    if (len > 0 && p[0] == BC_OP_OBJ_CREATE_TEAM) g_told_of_ships++;
}

/* A new ship waits until a player has said "ready": their game could not take it yet. */
TEST(a_new_ship_waits_for_a_player_who_is_not_ready)
{
    static bot_client_t bot;
    bc_addr_t addr;
    bool failed = false;

    ASSERT(load_ships());
    ASSERT(bc_net_init());
    memset(&g_world, 0, sizeof(g_world));
    memset(&bot, 0, sizeof(bot));
    g_srv_up = g_ann_up = false;
    g_told_of_ships = 0;
    snprintf(bot.name, sizeof(bot.name), "Slow");
    bot.game_dir = TB_GAME_DIR;       /* this server checks the test files */
    bot.hold_ready = true;
    bot.on_message = count_new_ships;
    CHECK(g_srv_up = test_server_start(&g_srv, TB_PORT, TB_MANIFEST));
    CHECK(at_server(&addr));
    CHECK(bot_client_open(&bot, &addr));
    for (u32 start = bc_ms_now(); !bot.set_up && bc_ms_now() - start < TB_WAIT_MS; Sleep(5))
        bot_client_update(&bot, bc_ms_now());
    CHECK(bot.set_up);
    CHECK(g_ann_up = test_client_connect_observed(&g_ann, TB_PORT, "Ann", 1,
                                                  TB_GAME_DIR, rc_on_message,
                                                  &g_world));
    {
        static bot_ship_t ship;
        u8 msg[256];
        int idx = bc_registry_find_ship_index(&g_reg, 3);
        memset(&ship, 0, sizeof(ship));
        bot_ship_init(&ship, bc_registry_get_ship(&g_reg, idx), idx,
                      bc_make_ship_id(1), 1, 2, (bc_vec3_t){ 15.0f, 0.0f, 0.0f });
        int len = bot_build_spawn(&ship, "Ann", "Multi1", msg, sizeof(msg));
        CHECK(len > 0 && test_client_send_reliable(&g_ann, msg, len));
    }
    for (u32 start = bc_ms_now(); bc_ms_now() - start < 1000; Sleep(5))
        bot_client_update(&bot, bc_ms_now());
    CHECK(g_told_of_ships == 0);

    /* "Ready": the ship. Once more at once: nothing, a limit of ours. And
     * again later: everything again, as the original answers each "ready". */
    {
        const u8 ready[2] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
        static const u32 wait_ms[] = { 800, 800, 5500 };
        static const int want[] = { 1, 1, 2 };
        for (int i = 0; i < 3; i++) {
            if (i == 2)
                for (u32 start = bc_ms_now(); bc_ms_now() - start < 4000; Sleep(5))
                    bot_client_update(&bot, bc_ms_now());
            CHECK(bot_client_send(&bot, ready, 2, true));
            /* At least its time, and on until the ship has come. */
            for (u32 start = bc_ms_now();
                 bc_ms_now() - start < (i == 2 ? 1500 : wait_ms[i]) ||
                 (g_told_of_ships < want[i] && bc_ms_now() - start < TB_WAIT_MS);
                 Sleep(5))
                bot_client_update(&bot, bc_ms_now());
            CHECK(g_told_of_ships == want[i]);
        }
    }

cleanup:
    bot_client_leave(&bot);
    if (g_ann_up) test_client_disconnect(&g_ann);
    if (g_srv_up) test_server_stop(&g_srv);
    bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

/* Our own server, checking against the real game's file list. */
TEST(joins_a_server_that_checks_for_the_original_files)
{
    static bot_client_t bot;
    static bot_answers_t answers;
    static bc_test_server_t srv;
    bc_addr_t addr;

    ASSERT(bc_net_init());
    ASSERT(bot_answers_load(&answers, TB_ANSWERS));
    ASSERT(test_server_start(&srv, TB_PORT, TB_STOCK_MANIFEST));
    memset(&bot, 0, sizeof(bot));
    snprintf(bot.name, sizeof(bot.name), "Ace");
    bot.answers = &answers;
    bool opened = at_server(&addr) &&
                  bot_client_open(&bot, &addr);
    for (u32 start = bc_ms_now(); opened && bot.state != BOT_IN_GAME &&
         bot.state != BOT_CLOSED && bc_ms_now() - start < TB_WAIT_MS; Sleep(5))
        bot_client_update(&bot, bc_ms_now());
    bot_state_t reached = bot.state;
    bot_client_leave(&bot);
    test_server_stop(&srv);
    bc_net_shutdown();
    if (reached != BOT_IN_GAME) printf("\n    %s\n", bot.reason);
    ASSERT_EQ_INT(reached, BOT_IN_GAME);
}

static void folder(const char *path);
static bool copy_with(const char *from, const char *to, const char *front);

/* One player with the files in `game`: whether the server takes them, and why not. */
static bot_state_t join_with(const char *game, char *why, size_t size)
{
    static bot_client_t bot;
    bc_addr_t addr;
    memset(&bot, 0, sizeof(bot));
    snprintf(bot.name, sizeof(bot.name), "Own");
    bot.game_dir = game;
    bool opened = at_server(&addr) && bot_client_open(&bot, &addr);
    for (u32 start = bc_ms_now(); opened && bot.state != BOT_IN_GAME &&
         bot.state != BOT_CLOSED && bc_ms_now() - start < TB_WAIT_MS; Sleep(5))
        bot_client_update(&bot, bc_ms_now());
    bot_state_t reached = bot.state;
    snprintf(why, size, "%s", bot.reason);
    bot_client_leave(&bot);
    return reached;
}

/* A player whose files are the listed ones is taken; one changed file, and they are not. */
TEST(the_listed_files_are_taken_and_a_changed_one_is_refused)
{
    static const char *const FILES[] = {
        "App.pyc", "Autoexec.pyc", "mainmenu/MainMenu.pyc", "ships/Galaxy.pyc",
        "ships/Klingon/BirdOfPrey.pyc",
    };
    static const char *const DIRS[] = {
        "", "/scripts", "/scripts/mainmenu", "/scripts/ships", "/scripts/ships/Klingon",
    };
    static bc_test_server_t srv;
    char from[160], to[160], why[96], changed[96];
    folder("build");
    for (int i = 0; i < 5; i++) {
        snprintf(to, sizeof(to), "build/changed-game%s", DIRS[i]);
        folder(to);
    }
    for (int i = 0; i < 5; i++) {
        snprintf(from, sizeof(from), "%sscripts/%s", TB_GAME_DIR, FILES[i]);
        snprintf(to, sizeof(to), "build/changed-game/scripts/%s", FILES[i]);
        ASSERT(copy_with(from, to, NULL));
    }
    FILE *f = fopen("build/changed-game/scripts/ships/Galaxy.pyc", "ab");
    ASSERT(f != NULL);
    int put = fputs("changed", f);
    int shut = fclose(f);
    ASSERT(put >= 0);
    ASSERT_EQ_INT(shut, 0);

    ASSERT(bc_net_init());
    ASSERT(test_server_start(&srv, TB_PORT, TB_MANIFEST));
    bot_state_t own = join_with(TB_GAME_DIR, why, sizeof(why));
    bot_state_t other = join_with("build/changed-game/", changed, sizeof(changed));
    test_server_stop(&srv);
    bc_net_shutdown();
    if (own != BOT_IN_GAME || other != BOT_CLOSED) printf("\n    %s / %s\n", why, changed);
    ASSERT_EQ_INT(own, BOT_IN_GAME);
    ASSERT_EQ_INT(other, BOT_CLOSED);
    ASSERT(strstr(changed, "refused") != NULL);
}

static void folder(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

/* The data of the plain game's Galaxy as a mod's might be: with one more system in front of
 * all others, so that nothing a ship tells of its health is where a stock ship has it. */
static bool copy_with(const char *from, const char *to, const char *front)
{
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    char part[4096];
    size_t n = 0;
    bool ok = in && out;
    if (ok && front) ok = fgetc(in) == '[' && fputs(front, out) >= 0;
    while (ok && (n = fread(part, 1, sizeof(part), in)) > 0) ok = fwrite(part, 1, n, out) == n;
    if (in) fclose(in);
    if (out) ok = fclose(out) == 0 && ok;
    return ok;
}

static bool write_mods_data(const char *dir)
{
    static const char *const FILES[] = { "hull", "power", "serialization", "ship", "subsystems" };
    static const char *const SUB[] = { "", "/ships", "/ships/galaxy", "/projectiles",
                                       "/gamemodes" };
    char from[160], to[160];
    folder("build");
    for (int i = 0; i < 5; i++) {
        snprintf(to, sizeof(to), "%s%s", dir, SUB[i]);
        folder(to);
    }
    for (int i = 0; i < 5; i++) {
        snprintf(from, sizeof(from), "data/vanilla-1.1/ships/galaxy/%s.json", FILES[i]);
        snprintf(to, sizeof(to), "%s/ships/galaxy/%s.json", dir, FILES[i]);
        if (!copy_with(from, to, strcmp(FILES[i], "serialization") ? NULL :
                       "[{\"format\":\"powered\",\"name\":\"Mod\",\"max_condition\":100,"
                       "\"normal_power\":0,\"power_mode\":0},")) return false;
    }
    snprintf(to, sizeof(to), "%s/projectiles/photontorpedo.json", dir);
    if (!copy_with("data/vanilla-1.1/projectiles/photontorpedo.json", to, NULL)) return false;
    snprintf(to, sizeof(to), "%s/gamemodes/mission1.json", dir);
    if (!copy_with("data/vanilla-1.1/gamemodes/deathmatch.json", to, NULL)) return false;
    snprintf(to, sizeof(to), "%s/manifest.json", dir);
    FILE *f = fopen(to, "w");
    if (!f) return false;
    fputs("{\"version\":\"modded\",\"ships\":[\"galaxy\"],"
          "\"projectiles\":[\"photontorpedo\"]}", f);
    return fclose(f) == 0;
}

/* Bots read a mod's ships by the mod's data from their first join on. They once did so only
 * after they had joined a second time, and understood no ship's health until then. */
TEST(bots_read_a_mods_ships_from_their_first_join)
{
    static bc_test_server_t srv;
    char dir[64], log[64], command[512], line[512];
    snprintf(dir, sizeof(dir), "build/bots_mod%s", test_part_tag());
    snprintf(log, sizeof(log), "build/bots_mod%s.log", test_part_tag());
    ASSERT(write_mods_data(dir));
    remove(log);
    ASSERT(bc_net_init());
    g_test_server_args[0] = "--data";
    g_test_server_args[1] = dir;
    bool up = test_server_start(&srv, TB_PORT, TB_STOCK_MANIFEST);
    g_test_server_args[0] = g_test_server_args[1] = NULL;
    snprintf(command, sizeof(command),
#ifdef _WIN32
             "build\\openbc-bot.exe"
#else
             "build/openbc-bot"
#endif
             " --join 127.0.0.1:%d --count 2 --ship Galaxy --duration 12 --data %s"
             " --answers " TB_ANSWERS " --log-file %s", TB_PORT, dir, log);
    if (up) (void)!system(command);
    test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(up);
    FILE *f = fopen(log, "r");
    ASSERT(f != NULL);
    int in_game = 0, not_read = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "in game")) in_game++;
        if (strstr(line, "could not decode")) { not_read++; printf("\n    %s", line); }
    }
    fclose(f);
    ASSERT(in_game >= 2);
    ASSERT_EQ_INT(not_read, 0);
}

/* A server that asks about its own file for players: a bot that has it, one that takes it
 * and one that says no, as an original game answers. */
TEST(bots_answer_about_the_hosts_file)
{
    static bot_client_t bot;
    static bot_answers_t answers;
    static bc_test_server_t srv;
    static const struct { const char *name; bot_fix_t fix; bot_state_t end; bool taken; } game[] = {
        { "Has",   BOT_FIX_HAVE,   BOT_IN_GAME, false },
        { "Takes", BOT_FIX_TAKE,   BOT_IN_GAME, true  },
        { "Says",  BOT_FIX_REFUSE, BOT_CLOSED,  false },
    };
    bc_addr_t addr;
    bot_state_t reached[3];
    bool taken[3] = { false, false, false };

    ASSERT(bc_net_init());
    ASSERT(bot_answers_load(&answers, TB_ANSWERS));
    /* Every part switched on: the longest file there is */
    g_test_server_args[0] = "--torpedo-fix";
    g_test_server_args[1] = "--all-systems";
    g_test_server_args[2] = "--stations";
    g_test_server_args[3] = "--clock-fix";
    bool up = test_server_start(&srv, TB_PORT, TB_STOCK_MANIFEST);
    g_test_server_args[0] = g_test_server_args[1] = g_test_server_args[2] = NULL;
    g_test_server_args[3] = NULL;
    ASSERT(up && at_server(&addr));
    for (int i = 0; i < 3; i++) {
        memset(&bot, 0, sizeof(bot));
        snprintf(bot.name, sizeof(bot.name), "%s", game[i].name);
        bot.answers = &answers;
        bot.fix = game[i].fix;
        bool opened = bot_client_open(&bot, &addr);
        for (u32 start = bc_ms_now(); opened && bot.state != BOT_IN_GAME &&
             bot.state != BOT_CLOSED && bc_ms_now() - start < TB_WAIT_MS; Sleep(5))
            bot_client_update(&bot, bc_ms_now());
        reached[i] = bot.state;
        taken[i] = bot.has_fix;
        if (reached[i] != game[i].end) printf("\n    %s: %s\n", game[i].name, bot.reason);
        bot_client_leave(&bot);
    }
    test_server_stop(&srv);
    bc_net_shutdown();
    for (int i = 0; i < 3; i++) {
        ASSERT_EQ_INT(reached[i], game[i].end);
        ASSERT(taken[i] == game[i].taken);
    }
}

/* Damage and the slider limit a bot's flying as they do a player's. */
TEST(worn_engines_fly_the_bot_slower)
{
    ASSERT(load_ships());
    f32 flown[3];
    for (int k = 0; k < 3; k++) {
        bot_ship_t *s = galaxy_at(0, 0, 0);
        for (int i = 0; i < s->cls->subsystem_count; i++)
            if (k == 1 && strcmp(s->cls->subsystems[i].type, "impulse_engine") == 0)
                s->st.subsystem_hp[i] = 0.0f;
        if (k == 2)
            for (int i = 0; i < s->cls->ser_list.count; i++)
                bc_ship_set_power(&s->st, s->cls, i, 125);
        for (int i = 0; i < 600; i++)
            bot_ship_steer(s, (bc_vec3_t){ 0, 10000.0f, 0 }, s->cls->max_speed, true, 0.1f);
        flown[k] = s->st.speed / s->cls->max_speed;
    }
    ASSERT(flown[0] > 0.99f && flown[0] < 1.01f);
    ASSERT(flown[1] == 0.0f);
    ASSERT(flown[2] > 1.24f && flown[2] < 1.26f);
}

/* A bot goes for what its sensors show, or once did from near enough to know it. */
TEST(a_bot_picks_what_its_sensors_show_or_have_identified)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    bot_mind_t mind;
    bot_mind_init(&mind, 1, 0.0f);
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    bot_contact_t c = { 0 };
    c.ship.object_id = bc_make_ship_id(1);
    c.ship.cls = s->cls;
    c.ship.fwd = (bc_vec3_t){ 0, -1, 0 };
    c.ship.up = (bc_vec3_t){ 0, 0, 1 };
    c.hull = c.shields = 1.0f;
    c.enemy = true;
    said_t said = { 0, 0, 0 };
#define GOES_FOR(y, seconds) \
    (c.ship.pos = (bc_vec3_t){ 0, (y), 0 }, s->st.pos = (bc_vec3_t){ 0, 0, 0 }, \
     bot_mind_tick(&mind, s, &self, &c, 1, (seconds), hear, &said) != NULL)

    ASSERT(!GOES_FOR(2001.0f, 0.1f));           /* a Galaxy's sensors reach 2000 */
    ASSERT(GOES_FOR(1999.0f, 0.1f));
    ASSERT(!GOES_FOR(2001.0f, 5.0f));           /* never near: not remembered */
    ASSERT(GOES_FOR(999.0f, 0.1f));             /* within half: identification begins */
    ASSERT(!GOES_FOR(2001.0f, 0.1f));
    ASSERT(GOES_FOR(2001.0f, 4.0f));            /* and ends */
    c.in_nebula = true;                         /* what it knows does not count there */
    ASSERT(!GOES_FOR(2001.0f, 0.1f));
    c.nebula_far = -500.0f;                     /* and a nebula can bring it nearer */
    ASSERT(GOES_FOR(2499.0f, 0.1f));
    c.nebula_far = 500.0f;
    ASSERT(!GOES_FOR(1600.0f, 0.1f));
    c.nebula_far = 0.0f;
    c.in_nebula = false;
    c.ship.cloaked = true;
    ASSERT(!GOES_FOR(100.0f, 0.1f));
#undef GOES_FOR
}

/* A ship that is docking is not gone for, and is again once it is out. */
TEST(a_captain_leaves_a_docking_ship_alone)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    bot_mind_t mind;
    bot_mind_init(&mind, 1, 0.0f);
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    bot_contact_t c[2];
    memset(c, 0, sizeof(c));
    for (int i = 0; i < 2; i++) {
        c[i].ship.object_id = bc_make_ship_id(i + 1);
        c[i].ship.cls = s->cls;
        c[i].ship.pos = (bc_vec3_t){ 0, 100.0f + 300.0f * (f32)i, 0 };
        c[i].ship.fwd = (bc_vec3_t){ 0, -1, 0 };
        c[i].ship.up = (bc_vec3_t){ 0, 0, 1 };
        c[i].hull = c[i].shields = 1.0f;
        c[i].enemy = true;
    }
    said_t said = { 0, 0, 0 };
    c[0].held = true;
    const bot_contact_t *t = bot_mind_tick(&mind, s, &self, c, 2, 0.1f, hear, &said);
    ASSERT(t && t->ship.object_id == c[1].ship.object_id);
    c[1].held = true;
    ASSERT(!bot_mind_tick(&mind, s, &self, c, 2, 0.1f, hear, &said));
    c[0].held = false;                          /* out again */
    t = bot_mind_tick(&mind, s, &self, c, 2, 0.1f, hear, &said);
    ASSERT(t && t->ship.object_id == c[0].ship.object_id);
}

/* A captain who finishes a target leaves it only when it hides, keeps out of reach
 * while another is near, or another is nearly down beside him. */
TEST(a_captain_finishes_a_target_before_the_next)
{
    ASSERT(load_ships());
    for (int finishes = 0; finishes < 2; finishes++) {
        int left = 0;
        for (u32 seed = 1; seed <= 10; seed++) {
            bot_ship_t *s = galaxy_at(0, 0, 0);
            bot_mind_t mind;
            bot_mind_init(&mind, seed, 3.0f);
            mind.finishes = finishes != 0;
            bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
            bot_contact_t c[3];
            memset(c, 0, sizeof(c));
            for (int i = 0; i < 3; i++) {
                c[i].ship.object_id = bc_make_ship_id(i + 1);
                c[i].ship.cls = s->cls;
                c[i].ship.fwd = (bc_vec3_t){ 0, -1, 0 };
                c[i].ship.up = (bc_vec3_t){ 0, 0, 1 };
                c[i].hull = c[i].shields = 1.0f;
                c[i].enemy = true;
            }
            said_t said = { 0, 0, 0 };
            i32 first = 0;
#define TICK(y0, y1, y2) \
    (s->st.pos = (bc_vec3_t){ 0, 0, 0 }, c[0].ship.pos = (bc_vec3_t){ 0, (y0), 0 }, \
     c[1].ship.pos = (bc_vec3_t){ 0, (y1), 0 }, c[2].ship.pos = (bc_vec3_t){ (y2), 0, 0 }, \
     bot_mind_tick(&mind, s, &self, c, 3, 0.1f, hear, &said)->ship.object_id)
            first = TICK(50.0f, -50.0f, 60.0f);
            for (int t = 0; t < 3000; t++)          /* five minutes */
                left += TICK(50.0f, -50.0f, 60.0f) != first;
            if (!finishes) continue;
            ASSERT(left == 0);
            /* Long out of reach, nobody else near, then back: it is still the one. */
            for (int t = 0; t < 200; t++) TICK(400.0f, -400.0f, 400.0f);
            ASSERT(mind.target_id == first);
            TICK(50.0f, -50.0f, 60.0f);
            ASSERT(mind.target_id == first);
            int at = 0, other;
            while (c[at].ship.object_id != first) at++;
            other = (at + 1) % 3;
            c[other].hull = 0.1f;                   /* nearly down, beside him */
            c[other].shields = 0.0f;
            TICK(50.0f, -50.0f, 60.0f);
            ASSERT(mind.target_id != first);
            c[other].hull = c[other].shields = 1.0f;
            i32 next = mind.target_id;
            for (int i = 0; i < 3; i++) c[i].ship.cloaked = c[i].ship.object_id == next;
            TICK(50.0f, -50.0f, 60.0f);
            ASSERT(mind.target_id != next);         /* out of sight */
            for (int i = 0; i < 3; i++) c[i].ship.cloaked = false;
        }
        ASSERT(finishes ? left == 0 : left > 0);
    }
#undef TICK
}

/* The bit comes on as a cloak starts; weapons and eyes follow the ship until it has run. */
TEST(another_ship_is_cloaked_only_once_its_cloak_has_run)
{
    bot_cloak_t c = { 0 };
    bot_cloak_told(&c, 7, 0, 100);
    bot_cloak_told(&c, 7, 1, 1000);
    ASSERT(!bot_fully_cloaked(&c, 1000, 0.0f));
    bot_cloak_told(&c, 7, 1, 4000);     /* told again: the time runs from the start */
    ASSERT(!bot_fully_cloaked(&c, 5900, 0.0f));
    ASSERT(bot_fully_cloaked(&c, 6000, 0.0f));
    ASSERT(!bot_fully_cloaked(&c, 6000, 8.0f));
    bot_cloak_told(&c, 7, 0, 7000);
    ASSERT(!bot_fully_cloaked(&c, 9000, 0.0f));
    bot_cloak_told(&c, 9, 1, 9000);     /* a ship found cloaked */
    ASSERT(bot_fully_cloaked(&c, 9000, 0.0f));
}

/* A bot's cloak draws its power as a player's does. */
TEST(a_bots_cloak_costs_it_power)
{
    ASSERT(load_ships());
    const bc_ship_class_t *cls = NULL;
    int idx = 0;
    for (; idx < g_reg.ship_count && !cls; idx++)
        if (bc_registry_get_ship(&g_reg, idx)->can_cloak) cls = bc_registry_get_ship(&g_reg, idx);
    ASSERT(cls != NULL);
    f32 left[2];
    for (int cloaked = 0; cloaked < 2; cloaked++) {
        static bot_ship_t s;
        memset(&s, 0, sizeof(s));
        bot_ship_init(&s, cls, idx - 1, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
        s.cloak_on = cloaked;
        for (int i = 0; i < 100; i++)
            bot_ship_steer(&s, (bc_vec3_t){ 0, 100, 0 }, 0.0f, false, 0.05f);
        left[cloaked] = s.st.backup_battery;
    }
    ASSERT(left[1] < left[0]);
}

/* The power gone, the ship comes out of the cloak: others are to see it, and it may fire. */
TEST(a_bots_cloak_ends_with_its_power)
{
    ASSERT(load_ships());
    const bc_ship_class_t *cls = NULL;
    int idx = 0;
    for (; idx < g_reg.ship_count && !cls; idx++)
        if (bc_registry_get_ship(&g_reg, idx)->can_cloak) cls = bc_registry_get_ship(&g_reg, idx);
    ASSERT(cls != NULL);
    static bot_ship_t s;
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, cls, idx - 1, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    ASSERT(bc_cloak_start(&s.st, cls));
    s.cloak_on = true;
    bot_mind_t mind;
    bot_mind_init(&mind, 1, 0.0f);
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    said_t said = { 0, 0, 0 };
    for (int i = 0; i < 100; i++)
        bot_mind_tick(&mind, &s, &self, NULL, 0, 0.05f, hear, &said);
    ASSERT_EQ_INT(s.st.cloak_state, BC_CLOAK_CLOAKED);
    ASSERT(s.cloak_on);
    for (int i = 0; i < 200; i++) {
        s.st.backup_battery = 0.0f;
        bot_mind_tick(&mind, &s, &self, NULL, 0, 0.05f, hear, &said);
    }
    ASSERT_EQ_INT(s.st.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(!s.cloak_on);
}

/* Switching the cloak off starts the decloak; its time and the shields' wait after it
 * still have to pass. */
TEST(a_cloak_switched_off_runs_to_its_end)
{
    ASSERT(load_ships());
    const bc_ship_class_t *cls = NULL;
    int idx = 0;
    for (; idx < g_reg.ship_count && !cls; idx++)
        if (bc_registry_get_ship(&g_reg, idx)->can_cloak) cls = bc_registry_get_ship(&g_reg, idx);
    ASSERT(cls != NULL);
    static bot_ship_t s;
    memset(&s, 0, sizeof(s));
    bot_ship_init(&s, cls, idx - 1, bc_make_ship_id(0), 0, 0, (bc_vec3_t){ 0, 0, 0 });
    ASSERT(bc_cloak_start(&s.st, cls));
    for (int i = 0; i < 200; i++) bc_cloak_tick(&s.st, 1.0f, 0.05f);
    ASSERT_EQ_INT(s.st.cloak_state, BC_CLOAK_CLOAKED);
    ASSERT(bc_cloak_stop(&s.st));               /* as the mind switches it off */
    s.cloak_on = false;

    bot_mind_t mind;
    bot_mind_init(&mind, 1, 0.0f);
    bot_self_t self = { 1.0f, { 1, 1, 1, 1, 1, 1 } };
    said_t said = { 0, 0, 0 };
    for (int i = 0; i < 200; i++)
        bot_mind_tick(&mind, &s, &self, NULL, 0, 0.05f, hear, &said);
    ASSERT_EQ_INT(s.st.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(s.st.shield_delay_timer <= 0.0f);
}

/* A seat's orders are done as the stock pilot does them. */
TEST(orders_fly_turn_switch_and_fire_as_told)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    bc_ship_assign_subsystem_ids(&s->st, s->cls);
    s->st.fwd = (bc_vec3_t){ 0, -1, 0 };
    s->st.up = (bc_vec3_t){ 0, 0, 1 };
    s->behavior = BOT_IDLE;
    static bot_orders_t o;
    bot_orders_new_ship(&o);
    bot_seen_t alpha = { .name = "Alpha" };
    alpha.ship.object_id = bc_make_ship_id(1);
    alpha.ship.cls = s->cls;
    alpha.ship.pos = (bc_vec3_t){ 0, -30, 0 };
    alpha.ship.fwd = (bc_vec3_t){ 0, 1, 0 };
    alpha.ship.up = (bc_vec3_t){ 0, 0, 1 };
    said_t said = { 0, 0, 0 };
#define TOLD(words) bot_orders_do(&o, s, words, &alpha, 1, 3, hear, &said)

    ASSERT(!TOLD("fire primary 1"));            /* nobody selected */
    ASSERT(!TOLD("turn 10 0 0"));               /* pitch is not done */
    ASSERT(!TOLD("fly -50"));
    ASSERT(!TOLD("power Shield_Generator 1e30") && !TOLD("power Shield_Generator -0.5"));
    ASSERT(!TOLD("target Gamma"));
    ASSERT(!TOLD("dance"));
    ASSERT(TOLD("fly 50"));
    ASSERT(TOLD("turn 0 0 50"));
    for (int i = 0; i < 100; i++) bot_orders_tick(&o, s, &alpha, 1, 0.05f, hear, &said);
    ASSERT(s->st.speed > 0.49f * s->cls->max_speed &&
           s->st.speed < 0.51f * s->cls->max_speed);
    ASSERT(s->st.fwd.x < -0.1f);                /* heading -y, right is -x */

    ASSERT(TOLD("turn 0 0 0") && TOLD("fly 0") && TOLD("face Alpha"));
    said.count = 0;
    ASSERT(TOLD("alert 0"));
    ASSERT_EQ(said.count, 3);                   /* shields, torpedoes, phasers */
    ASSERT(TOLD("alert 0"));
    ASSERT_EQ(said.count, 3);                   /* nothing changes, nothing said */
    ASSERT(TOLD("alert 2"));
    ASSERT_EQ(said.count, 6);
    ASSERT(TOLD("power Shield_Generator 0") && TOLD("chat hello") &&
           TOLD("selfdestruct") && TOLD("target Alpha") && TOLD("aim Impulse_Engines"));
    ASSERT_EQ(said.count, 9);
    ASSERT(TOLD("beside Alpha 0 15 0"));
    ASSERT(s->st.pos.y == -15.0f);
    ASSERT(TOLD("do hold nearest") && TOLD("do attack Alpha"));
    bot_orders_new_ship(&o);
    ASSERT(strcmp(o.doing, "attack") == 0 && strcmp(o.target, "Alpha") == 0);
    ASSERT(o.throttle == 0.0f);
#undef TOLD
}

/* A pod is aimed at like any system, and the shots go to its place. */
TEST(orders_aim_at_a_pod_or_nacelle)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    bc_ship_assign_subsystem_ids(&s->st, s->cls);
    static bot_orders_t o;
    bot_orders_new_ship(&o);
    bot_seen_t alpha = { .name = "Alpha" };
    alpha.ship.object_id = bc_make_ship_id(1);
    alpha.ship.cls = s->cls;
    alpha.ship.pos = bc_vec3_add(s->st.pos, bc_vec3_scale(s->st.fwd, 30.0f));
    alpha.ship.fwd = (bc_vec3_t){ 0, 1, 0 };
    alpha.ship.up = (bc_vec3_t){ 0, 0, 1 };
    said_t hull = { 0, 0, 0 };
    ASSERT(bot_orders_do(&o, s, "target Alpha", &alpha, 1, 3, hear, &hull));
    ASSERT(bot_orders_do(&o, s, "aim Star_Warp", &alpha, 1, 3, hear, &hull));
    ASSERT(s->aim_sub >= 0);
    ASSERT(bot_orders_do(&o, s, "aim Port_Impulse", &alpha, 1, 3, hear, &hull));
    int port = s->aim_sub;
    ASSERT(port >= 0);
    static bot_ship_t was;
    was = *s;
    said_t said[2] = { { 0, 0, 0 }, { 0, 0, 0 } };
    for (int k = 0; k < 2; k++) {
        *s = was;
        s->aim_sub = k ? port : -1;
        s->weapons = BOT_PHASERS;
        s->phaser_range = 1000.0f;
        for (int i = 0; i < 20; i++)
            bot_ship_fire(s, &alpha.ship, 0.05f, hear, &said[k]);
    }
    ASSERT(said[0].count > 0 && said[1].count > 0);
    ASSERT(said[0].sum != said[1].sum);
}

/* "nearest" is whoever is nearest now, not when the order came. */
TEST(orders_go_on_looking_for_the_nearest)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    bc_ship_assign_subsystem_ids(&s->st, s->cls);
    static bot_orders_t o;
    bot_orders_new_ship(&o);
    bot_seen_t two[2] = { { .name = "Alpha" }, { .name = "Gamma" } };
    for (int i = 0; i < 2; i++) {
        two[i].ship.object_id = bc_make_ship_id(i + 1);
        two[i].ship.cls = s->cls;
        two[i].ship.pos = bc_vec3_add(s->st.pos, (bc_vec3_t){ 30.0f + 30.0f * i, 0, 0 });
        two[i].ship.fwd = (bc_vec3_t){ 0, 1, 0 };
        two[i].ship.up = (bc_vec3_t){ 0, 0, 1 };
    }
    said_t said = { 0, 0, 0 };
    ASSERT(bot_orders_do(&o, s, "do attack nearest", NULL, 0, 3, hear, &said));
    bot_orders_tick(&o, s, two, 2, 0.05f, hear, &said);
    ASSERT(strcmp(o.target, "Alpha") == 0);
    two[1].ship.pos = bc_vec3_add(s->st.pos, (bc_vec3_t){ 0, 10.0f, 0 });
    bot_orders_tick(&o, s, two, 2, 0.05f, hear, &said);
    ASSERT(strcmp(o.target, "Gamma") == 0);
    ASSERT(bot_orders_do(&o, s, "aim Sensor_Array", two, 2, 3, hear, &said));
    ASSERT(bot_orders_do(&o, s, "do phasers Alpha", two, 2, 3, hear, &said));
    ASSERT(s->aim_sub == -1);
    two[0].name = "Thirty_three_letters_of_a_name_xx";
    ASSERT(strlen(two[0].name) == 33);
    ASSERT(bot_orders_do(&o, s, "target Thirty_three_letters_of_a_name_xx", two, 2, 3,
                         hear, &said));
    ASSERT(strcmp(o.target, two[0].name) == 0);
    two[0].name = "Gun Post";                               /* no spaces in an order's words */
    ASSERT(!bot_orders_do(&o, s, "target Gun_Past", two, 2, 3, hear, &said));
    ASSERT(bot_orders_do(&o, s, "target Gun_Post", two, 2, 3, hear, &said));
    two[0].name = "Alpha";
    ASSERT(bot_orders_do(&o, s, "do attack nearest", two, 2, 3, hear, &said));
    bot_orders_tick(&o, s, two, 1, 0.05f, hear, &said);    /* Gamma gone */
    ASSERT(strcmp(o.target, "Alpha") == 0);
    bot_orders_new_ship(&o);
    bot_orders_tick(&o, s, two, 2, 0.05f, hear, &said);
    ASSERT(strcmp(o.target, "Gamma") == 0);
}

/* Its time up, a bot says goodbye and is not left to be timed out, and its ship
 * goes with it. */
TEST(a_bot_leaves_when_its_time_is_up)
{
    bool failed = false;
    const i32 bot_ship = bc_make_ship_id(1);

    ASSERT(load_ships());
    ASSERT(bc_net_init());
    memset(&g_world, 0, sizeof(g_world));
    g_srv_up = g_ann_up = false;
    CHECK(g_srv_up = test_server_start(&g_srv, TB_PORT, TB_MANIFEST));
    CHECK(g_ann_up = test_client_connect_observed(&g_ann, TB_PORT, "Ann", 0,
                                                  TB_GAME_DIR, rc_on_message,
                                                  &g_world));
    CHECK(bot_start("idle", 20));
    WITHIN(TB_JOIN_MS, rc_find_ship(&g_world, bot_ship) != NULL);
    CHECK(!rc_find_ship(&g_world, bot_ship)->exploding);
    CHECK(g_ann.goodbyes[3] == 0);

    WITHIN(TB_JOIN_MS, g_ann.goodbyes[3] == 1);
    WITHIN(TB_WAIT_MS, rc_find_ship(&g_world, bot_ship)->exploding);
    CHECK(g_world.malformed == 0);

cleanup:
    test_server_stop(&g_bot);
    if (g_ann_up) test_client_disconnect(&g_ann);
    if (g_srv_up) test_server_stop(&g_srv);
    bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

/* What the review of #234 found: no engines, the last torpedo, a new ship's memory
 * and a slider of one's own. */
TEST(a_ship_without_engines_drifts_to_a_stop)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    s->st.speed = s->cls->max_speed;
    for (int i = 0; i < s->cls->subsystem_count; i++)
        if (strstr(s->cls->subsystems[i].type, "engine")) s->st.subsystem_hp[i] = 0.0f;
    ASSERT(bot_ship_engines(s) == 0.0f);
    for (int i = 0; i < 100; i++) bot_ship_steer(s, s->st.pos, s->cls->max_speed,
                                                 false, 0.1f);
    ASSERT(s->st.speed > s->cls->max_speed - 1.1f &&
           s->st.speed < s->cls->max_speed - 0.9f);
}

TEST(the_last_torpedo_goes_though_a_volley_is_two)
{
    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    s->volley = 2;
    ASSERT(bot_ship_volley_ready(s));
    s->store[s->st.torpedo_type] = 1;
    for (int i = 1; i < BC_MAX_TORPEDO_TUBES; i++) s->tube[i].ready = 0;
    s->tube[0].ready = 1;
    ASSERT(bot_ship_volley_ready(s));
    s->store[s->st.torpedo_type] = 50;          /* more are coming: wait for them */
    ASSERT(!bot_ship_volley_ready(s));
}

TEST(a_new_ship_has_seen_nothing_and_a_slider_told_is_its_own)
{
    static bot_mind_t m;
    bot_mind_init(&m, 7, 1.0f);
    m.known[0].id = 5;
    m.known[0].sec = 30.0f;
    m.known_next = 1;
    bot_mind_new_ship(&m);
    ASSERT_EQ_INT(m.known[0].id, 0);
    ASSERT_EQ_INT(m.known_next, 0);

    ASSERT(load_ships());
    bot_ship_t *s = galaxy_at(0, 0, 0);
    f32 whole = bc_ship_sensor_range(&s->st, s->cls);
    u8 msg[128];
    ASSERT(bot_build_power(s, 1.0f, 50, msg, sizeof(msg)) > 0);
    ASSERT(bc_ship_sensor_range(&s->st, s->cls) < whole);
}

/* The Starbase reaches 240 below its origin, far past where two ships of its size
 * would touch: a search for a clear place that began nearer left a start out there
 * where it was. */
TEST(a_start_far_out_on_a_station_is_moved_off_it)
{
    static const char *const names[] = { "Shuttle", "Warbird" };    /* least and most */
    static const bc_vec3_t ways[] = { { 0, 0, -1000 }, { 0, 0, 1000 }, { 1000, 0, 0 },
                                      { -1000, 0, 0 }, { 0, 1000, 0 }, { 0, -1000, 0 } };

    ASSERT(load_ships());
    const bc_ship_class_t *station = bc_registry_find_ship(&g_reg, 30);
    ASSERT(station != NULL && station->hull.known);
    bot_obstacle_t base;
    memset(&base, 0, sizeof(base));
    base.cls = station;
    base.radius = bot_hull_reach(station);
    base.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    bc_hull_pose_t pose = { station, base.pos, base.fwd, base.up };

    f32 farthest = 0.0f;
    for (int n = 0; n < 2; n++) {
        const bc_ship_class_t *cls = ship_named(names[n]);
        ASSERT(cls != NULL);
        f32 reach = bot_hull_reach(cls);
        for (int way = 0; way < 6; way++) {
            bc_vec3_t cell, point;          /* the outermost of the hull that way */
            bc_hull_nearest(&pose, ways[way], &cell);
            farthest = fmaxf(farthest, bc_vec3_len(cell));
            bc_vec3_t at = bot_start_clear(cell, reach, &base, 1);
            ASSERT(bc_hull_nearest(&pose, at, &point) >= reach);
        }
    }
    ASSERT(farthest > 200.0f);
}

/* A captain comes back at its own place, where another ship may be by then. */
TEST(a_start_keeps_clear_of_the_ships_there)
{
    ASSERT(load_ships());
    const bc_ship_class_t *cls = ship_named("Warbird");
    ASSERT(cls != NULL);
    f32 reach = bot_hull_reach(cls);
    bc_vec3_t home = { -5.0f, 0.0f, 35.0f };
    bot_obstacle_t ship[120];
    memset(ship, 0, sizeof(ship));
    for (int i = 0; i < 120; i++) {
        ship[i].cls = cls;
        ship[i].radius = reach;
    }

    ship[0].pos = (bc_vec3_t){ 1000.0f, 0.0f, 35.0f };          /* nobody near */
    ASSERT(bc_vec3_dist(bot_start_clear(home, reach, ship, 1), home) == 0.0f);

    ship[0].pos = (bc_vec3_t){ 1.6f, 0.0f, 35.0f };             /* 6.6 units away */
    ship[1].pos = (bc_vec3_t){ 27.0f, 0.0f, 35.0f };
    bc_vec3_t at = bot_start_clear(home, reach, ship, 2);
    for (int i = 0; i < 2; i++)
        ASSERT(bc_vec3_dist(at, ship[i].pos) >= 2.0f * reach);
    ASSERT(bc_vec3_dist(at, home) < 100.0f);

    /* Ships all over: still a place, no worse than where it was to be. */
    for (int i = 0; i < 120; i++)
        ship[i].pos = (bc_vec3_t){ home.x + (f32)(i % 5 - 2) * reach,
                                   home.y + (f32)(i / 5 % 5 - 2) * reach,
                                   home.z + (f32)(i / 25 - 2) * reach };
    at = bot_start_clear(home, reach, ship, 120);
    f32 before = 1.0e9f, after = 1.0e9f;
    for (int i = 0; i < 120; i++) {
        before = fminf(before, bc_vec3_dist(home, ship[i].pos));
        after = fminf(after, bc_vec3_dist(at, ship[i].pos));
    }
    ASSERT(after >= before);
}

/* A station lies differently in every round. Its solid reaches well past the middles
 * of its hull's cells, which the search outward measures from. */
TEST(a_start_in_a_station_is_clear_of_it_however_it_lies)
{
    ASSERT(load_ships());
    const bc_ship_class_t *station = bc_registry_find_ship(&g_reg, 30);
    const bc_ship_class_t *cls = ship_named("Galaxy");
    ASSERT(station != NULL && station->hull.known && cls != NULL);
    bot_obstacle_t base;
    memset(&base, 0, sizeof(base));
    base.cls = station;
    base.radius = bot_hull_reach(station);

    u32 dice = 1;
#define UNIT() ((dice = dice * 1103515245u + 12345u), \
                (f32)(dice >> 16 & 0x7FFF) / 16383.5f - 1.0f)
    int touching = 0;
    for (int n = 0; n < 3000; n++) {
        bc_vec3_t fwd, up, off;
        do {
            fwd.x = UNIT(); fwd.y = UNIT(); fwd.z = UNIT();
        } while (bc_vec3_len(fwd) > 1.0f || bc_vec3_len(fwd) < 0.1f);
        fwd = bc_vec3_normalize(fwd);
        do {
            up.x = UNIT(); up.y = UNIT(); up.z = UNIT();
            up = bc_vec3_sub(up, bc_vec3_scale(fwd, bc_vec3_dot(up, fwd)));
        } while (bc_vec3_len(up) < 0.1f);
        base.fwd = fwd;
        base.up = bc_vec3_normalize(up);
        /* A place in whole units, as told, for a station that is not at one. */
        off.x = UNIT() * 0.5f; off.y = UNIT() * 0.5f; off.z = UNIT() * 0.5f;

        bc_vec3_t at = bot_start_clear(off, bot_hull_reach(cls), &base, 1);
        /* As a new ship lies. */
        bc_hull_pose_t own = { cls, at, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
        bc_hull_pose_t its = { station, base.pos, base.fwd, base.up };
        if (bc_hulls_touch(&own, &its, NULL)) touching++;
    }
#undef UNIT
    ASSERT(touching == 0);
}

/* In a new round a station is somewhere else, and may be where a bot was told to
 * appear: it died of that again and again, all round. */
TEST(a_bot_told_to_appear_inside_a_station_appears_outside_it)
{
    bool failed = false;
    const i32 bot_ship = bc_make_ship_id(1);
    char place[96];

    ASSERT(load_ships());
    ASSERT(bc_net_init());
    memset(&g_world, 0, sizeof(g_world));
    g_srv_up = g_ann_up = false;
    memset(&g_bot, 0, sizeof(g_bot));
    g_test_server_mission = "Multiplayer.Episode.Mission5.Mission5";
    CHECK(g_srv_up = test_server_start(&g_srv, TB_PORT, TB_MANIFEST));
    CHECK(g_ann_up = test_client_connect_observed(&g_ann, TB_PORT, "Ann", 0,
                                                  TB_GAME_DIR, rc_on_message,
                                                  &g_world));
    {
        const rc_ship_t *base = NULL;
        for (int tries = 0; !base && tries < 250; tries++) {
            pump(20);
            for (int i = 0; i < RC_MAX_SHIPS; i++)
                if (g_world.ships[i].present && g_world.ships[i].species == 30)
                    base = &g_world.ships[i];
        }
        CHECK(base != NULL);
        snprintf(place, sizeof(place), "%.0f,%.0f,%.0f", (double)base->pos[0],
                 (double)base->pos[1], (double)base->pos[2]);
        g_bot_pos = place;
        /* Health is told to players with a ship. Not the first of Ann's numbers: the
         * starbase has that one. */
        CHECK(ann_spawns(bc_make_ship_id(0) + 0x80, base->pos[0] + 250.0f));
        CHECK(bot_start("idle", 30));
        WITHIN(TB_JOIN_MS, rc_find_ship(&g_world, bot_ship) != NULL);
        pump(5000);
        const rc_ship_t *s = rc_find_ship(&g_world, bot_ship);
        CHECK(s != NULL && !s->exploding);
        WITHIN(TB_WAIT_MS, health(bot_ship) == 255);
        CHECK(hypotf(hypotf(s->pos[0] - base->pos[0], s->pos[1] - base->pos[1]),
                     s->pos[2] - base->pos[2]) > 20.0f);
    }

cleanup:
    g_bot_pos = "30,0,0";
    g_test_server_mission = NULL;
    test_server_stop(&g_bot);
    if (g_ann_up) test_client_disconnect(&g_ann);
    if (g_srv_up) test_server_stop(&g_srv);
    bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

typedef struct {
    bool   hung;
    char   got[4096];
    size_t len;
} capture_sink_t;

/* A disk that takes a second over the first write. */
static void hung_capture(void *ctx, const char *data, size_t len)
{
    capture_sink_t *s = ctx;
    if (!s->hung) {
        s->hung = true;
        Sleep(1000);
    }
    if (s->len + len < sizeof(s->got)) {
        memcpy(s->got + s->len, data, len);
        s->len += len;
    }
}

TEST(a_hung_capture_holds_up_no_bot)
{
    ASSERT(bc_net_init());
    static capture_sink_t sink;
    static bot_client_t c;
    memset(&c, 0, sizeof(c));
    snprintf(c.name, sizeof(c.name), "Recorded");
    c.capture = bc_writer_start(hung_capture, &sink, 1 << 16);
    bc_addr_t nobody;
    bool opened = c.capture && bot_resolve("127.0.0.1:9", &nobody);
    u32 began = bc_ms_now();
    if (opened) opened = bot_client_open(&c, &nobody);  /* records what it sends */
    for (int i = 0; opened && i < 20; i++)
        bot_client_update(&c, bc_ms_now() + 1000u * (u32)i);
    u32 took = bc_ms_now() - began;

    /* Cleared away whatever happened, and only then judged. */
    bool stopped = c.capture && bc_writer_stop(c.capture, 5000);
    c.capture = NULL;
    if (c.sock_open) bot_client_leave(&c);
    bc_net_shutdown();
    ASSERT(opened);
    ASSERT(took < 800);
    ASSERT(stopped);
    sink.got[sink.len] = '\0';
    ASSERT(strstr(sink.got, " Recorded } ") != NULL ||
           strstr(sink.got, " Recorded { ") != NULL);
}

/* --warps: not at once, then every half to one and a half of the time, and across the
 * clock's wrap. */
TEST(warps_come_about_every_so_often)
{
    u32 due = 0;
    ASSERT(!bot_warp_due(&due, 60000u, 0, 1000));
    ASSERT(!bot_warp_due(&due, 60000u, 0, 30999));
    ASSERT(bot_warp_due(&due, 60000u, 60000, 31000));
    ASSERT(!bot_warp_due(&due, 60000u, 0, 120999));
    ASSERT(bot_warp_due(&due, 60000u, 0, 121000));

    due = 0;
    ASSERT(!bot_warp_due(&due, 60000u, 0, 0xFFFFF000u));
    ASSERT(!bot_warp_due(&due, 60000u, 0, 0xFFFFFFFFu));
    ASSERT(bot_warp_due(&due, 60000u, 0, 26000u));
}

/* A captain's warp is the message a player's game sends, and read as one. */
TEST(a_captains_warp_reads_as_a_players)
{
    static rc_world_t w;
    static const struct { const char *region, *script; } SAME[] = {
        { "Multi3", "Systems.Multi3.Multi3" }, { "Albirea1", "Systems.Albirea.Albirea1" },
        { "Poseidon2", "Systems.Poseidon.Poseidon2" } };
    for (int i = 0; i < 3; i++) {
        u8 msg[128];
        const int n = bot_build_warp(0x4003FFFF, SAME[i].region, (bc_vec3_t){ 1, 2, 3 }, msg,
                                     sizeof(msg));
        const int name = (int)strlen(SAME[i].script);
        const u8 head[17] = { 0x10, 0x2a, 0x81, 0, 0, 0xed, 0, 0x80, 0, 0, 0, 0, 0,
                              0xff, 0xff, 0x03, 0x40 };
        f32 end[4];
        ASSERT_EQ_INT(34 + name, n);
        ASSERT(memcmp(msg, head, 17) == 0 && msg[17] == name);
        ASSERT(memcmp(msg + 18, SAME[i].script, (size_t)name) == 0);
        memcpy(end, msg + 18 + name, 16);
        ASSERT(end[0] == 1.0f && end[1] == 2.0f && end[2] == 3.0f && end[3] == 5.0f);

        memset(&w, 0, sizeof(w));
        w.ships[0].present = true;
        w.ships[0].id = 0x4003FFFF;
        rc_on_message(&w, msg, n);
        ASSERT(strcmp(w.ships[0].region, "warp") == 0);
        ASSERT(strcmp(w.ships[0].bound, SAME[i].region) == 0);
        ASSERT(w.ships[0].arrives[2] == 3.0f);

        /* Out of warp, it is where the warp said: 0x1F tells no position, and a viewer
         * in another place hears no updates of it. */
        u8 out[9 + BC_MAP_NAME] = { 0x1F };
        const u32 id = 0x4003FFFF, len = (u32)strlen(SAME[i].region) + 1u;
        memcpy(out + 1, &id, 4);
        memcpy(out + 5, &len, 4);
        memcpy(out + 9, SAME[i].region, len);
        w.ships[0].pos[0] = w.ships[0].pos[1] = w.ships[0].pos[2] = 500.0f;
        rc_on_message(&w, out, 9 + (int)len);
        ASSERT(w.ships[0].pos[0] == 1.0f && w.ships[0].pos[2] == 3.0f);
        rc_on_message(&w, msg, n - 8);              /* cut short: bound for nowhere */
        ASSERT(w.ships[0].bound[0] == '\0' && !w.malformed);
    }
}

/* The captains spread over the places people are in, by how many are there. */
TEST(captains_spread_over_the_places_with_people)
{
    bot_crowd_t c = { .people = { 0, 1, 2, 0, 1 }, .captains = { 3 } };
    int roll = 0;
    ASSERT_EQ_INT(-1, bot_warp_choose(&(bot_crowd_t){ .captains = { 3 } }, 5, 7));
    for (int n = 0; n < 8; n++) {
        const int to = bot_warp_choose(&c, 5, roll += 7919);
        ASSERT(to > 0 && c.people[to] > 0);
        c.captains[to]++;
    }
    ASSERT(c.captains[1] == 2 && c.captains[2] == 4 && c.captains[4] == 2);
}

/* When one of them leaves a place without people. */
TEST(a_captain_leaves_a_place_without_people_after_a_while)
{
    bot_stay_t s = { 0 };
    ASSERT(!bot_warp_time_to_go(&s, true, 0, 1000));
    ASSERT(!bot_warp_time_to_go(&s, false, 5000, 2000));        /* 20 s of patience */
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 21000));
    ASSERT(bot_warp_time_to_go(&s, false, 0, 22000));
    s.hurt_ms = 21000;                                          /* not under fire, */
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 22000));
    s.hurt_ms = 81999;                                          /* but not for ever */
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 81999));
    ASSERT(bot_warp_time_to_go(&s, false, 0, 82000));
    ASSERT(!bot_warp_time_to_go(&s, true, 0, 82000));           /* somebody is back */
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 82100));

    /* Come after somebody who goes on at once, it stays a minute all the same. */
    memset(&s, 0, sizeof(s));
    s.came_ms = 100000;
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 100100));
    ASSERT(!bot_warp_time_to_go(&s, false, 0, 159900));
    ASSERT(bot_warp_time_to_go(&s, false, 0, 160000));
}

/* A planet is the end of a ship that touches it. Captains flew into them while going for
 * a target behind one, or pushed that way: they must go round, and still get there. */
TEST(a_ship_flies_round_a_planet_in_its_way)
{
    static bc_world_t world;
    static const char *const names[] = { "Shuttle", "Galaxy", "Sovereign", "KessokHeavy" };
    static const f32 radii[] = { 30.0f, 150.0f, 700.0f };
    ASSERT(load_ships());
    world.body_count = 1;
    world.bodies[0].kind = BC_BODY_PLANET;
    for (int n = 0; n < 4; n++) {
        for (int size = 0; size < 3; size++) {
            const f32 r = world.bodies[0].radius = radii[size];
            /* Dead ahead, a little off, and thrown at it by a blow */
            for (int way = 0; way < 3; way++) {
                bot_ship_t *s = armed(names[n], 0);
                ASSERT(s != NULL);
                const f32 from = -(r + 200.0f);
                s->st.pos = (bc_vec3_t){ way == 1 ? r * 0.3f : 0.0f, from, 0.0f };
                s->behavior = BOT_ATTACK;
                s->world = &world;
                if (way == 2) s->push = (bc_vec3_t){ 0.0f, 12.0f, 0.0f };
                bot_obstacle_t prey;
                memset(&prey, 0, sizeof(prey));
                prey.pos = (bc_vec3_t){ 0.0f, -from, 0.0f };
                prey.radius = prey.size = 3.0f;
                prey.mass = 100.0f;
                f32 least = 1e9f;
                int ticks = 0;
                while (ticks < 12000 && bc_vec3_dist(s->st.pos, prey.pos) > 80.0f) {
                    bot_ship_fly(s, &prey, 0.1f);
                    least = fminf(least, bc_vec3_len(s->st.pos) - r - s->cls->radius);
                    ticks++;
                }
                /* A position that is no number would end the flight as if it arrived */
                ASSERT(isfinite(s->st.pos.x) && isfinite(s->st.pos.y) && isfinite(s->st.pos.z));
                ASSERT(bc_vec3_dist(s->st.pos, prey.pos) <= 80.0f);
                if (least <= 0.0f || ticks >= 12000)
                    printf("%s, a planet of %.0f, way %d: nearest %.1f after %d ticks\n",
                           names[n], r, way, least, ticks);
                ASSERT(least > 0.0f);
                ASSERT(ticks < 12000);
            }
        }
    }
    /* One it only passes changes nothing. */
    bot_ship_t *s = armed("Galaxy", 0), alone;
    ASSERT(s != NULL);
    s->behavior = BOT_ATTACK;
    s->world = &world;
    world.bodies[0].radius = 30.0f;
    world.bodies[0].pos = (bc_vec3_t){ 80.0f, 100.0f, 0.0f };
    alone = *s;
    alone.world = NULL;
    bot_obstacle_t prey;
    memset(&prey, 0, sizeof(prey));
    prey.pos = (bc_vec3_t){ 0.0f, 400.0f, 0.0f };
    prey.radius = prey.size = 3.0f;
    for (int tick = 0; tick < 600; tick++) {
        bot_ship_fly(s, &prey, 0.1f);
        bot_ship_fly(&alone, &prey, 0.1f);
    }
    ASSERT(bc_vec3_dist(s->st.pos, alone.st.pos) < 0.01f);
}

/* The way past one body must not lead into the next. */
TEST(a_ship_does_not_fly_round_one_planet_into_another)
{
    static bc_world_t world;
    static bc_ship_class_t slow;
    static const bc_vec3_t planets[2] = { { 0.0f, 60.0f, 34.0f }, { 0.0f, 40.0f, -34.0f } };
    ASSERT(load_ships());
    world.body_count = 2;
    for (int i = 0; i < 2; i++) {
        world.bodies[i].kind = BC_BODY_PLANET;
        world.bodies[i].radius = 30.0f;
        world.bodies[i].pos = planets[i];
    }
    bot_ship_t *s = armed("Galaxy", 0);
    ASSERT(s != NULL);
    slow = *s->cls;
    slow.radius = 3.0f;
    slow.max_speed = 10.0f;
    slow.max_accel = 1.0f;
    slow.max_angular_velocity = 0.2f;
    s->cls = &slow;
    s->behavior = BOT_RAM;
    s->world = &world;
    bot_obstacle_t prey;
    memset(&prey, 0, sizeof(prey));
    prey.pos = (bc_vec3_t){ 0.0f, 250.0f, 0.0f };
    prey.radius = prey.size = 3.0f;
    prey.mass = 100.0f;
    f32 least = 1e9f;
    int ticks = 0;
    while (ticks < 3000 && bc_vec3_dist(s->st.pos, prey.pos) > 20.0f) {
        bot_ship_fly(s, &prey, 0.1f);
        for (int i = 0; i < 2; i++)
            least = fminf(least, bc_vec3_dist(s->st.pos, planets[i]) - 30.0f - 3.0f);
        ticks++;
    }
    if (least <= 0.0f || ticks >= 3000)
        printf("nearest %.1f after %d ticks\n", least, ticks);
    ASSERT(least > 0.0f);
    ASSERT(bc_vec3_dist(s->st.pos, prey.pos) <= 20.0f);
}

TEST_MAIN_BEGIN()
    RUN(a_captains_warp_reads_as_a_players);
    RUN(warps_come_about_every_so_often);
    RUN(captains_spread_over_the_places_with_people);
    RUN(a_captain_leaves_a_place_without_people_after_a_while);
    RUN(a_hung_capture_holds_up_no_bot);
    RUN(no_manoeuvre_flips_from_tick_to_tick);
    RUN(every_manoeuvre_begun_is_told_once);
    RUN(a_run_without_torpedoes_turns_away_when_it_arrives);
    RUN(a_mind_is_the_same_from_the_same_seed);
    RUN(a_captain_keeps_its_distance);
    RUN(every_ship_fights_and_says_only_what_a_client_says);
    RUN(spawn_matches_stock_akira_and_galaxy);
    RUN(a_ship_goes_where_the_map_is);
    RUN(every_ship_spawns_as_from_a_stock_client);
    RUN(a_ship_under_way_is_read_at_its_speed);
    RUN(a_bot_never_loses_its_own_place);
    RUN(a_ships_data_says_how_it_tells_its_health);
    RUN(a_mods_ship_with_many_parts_is_read);
    RUN(cloak_and_health_in_one_update);
    RUN(another_ship_is_cloaked_only_once_its_cloak_has_run);
    RUN(a_bots_cloak_costs_it_power);
    RUN(a_bots_cloak_ends_with_its_power);
    RUN(a_cloak_switched_off_runs_to_its_end);
    RUN(captains_take_only_what_the_menu_offers_their_side);
    RUN(captains_take_only_ships_that_fly_and_shoot);
    RUN(captains_divide_evenly_among_themselves);
    RUN(captains_go_for_the_other_side_only);
    RUN(captains_see_who_is_in_their_place);
    RUN(a_bot_told_to_stops_acknowledging);
    RUN(captains_have_names_and_answer_to_them);
    RUN(a_team_goes_with_its_player);
    RUN(players_and_ships_are_known_after_hours);
    RUN(updates_place_the_ship_where_it_is);
    RUN(ramming_reaches_the_target_and_coming_stops_short);
    RUN(ramming_something_alongside_does_not_circle_it);
    RUN(attackers_keep_clear_of_all_ships);
    RUN(orders_name_players_with_spaces);
    RUN(a_ship_inside_another_gets_out);
    RUN(a_starved_ship_comes_to_speed_as_a_players_does);
    RUN(a_wreck_is_stopped_by_a_ship_it_meets);
    RUN(being_rammed_pushes_the_bot_away);
    RUN(being_rammed_off_the_middle_turns_the_bot);
    RUN(a_slowed_bot_gets_out_as_fast);
    RUN(collision_reports_match_a_stock_client);
    RUN(hulls_meet_as_hulls);
    RUN(an_attacker_comes_close_to_a_stations_hull);
    RUN(a_ship_at_rest_by_a_station_fires_on_it);
    RUN(a_captain_does_not_fly_into_a_station_on_the_way);
    RUN(a_start_keeps_clear_of_the_ships_there);
    RUN(a_start_in_a_station_is_clear_of_it_however_it_lies);
    RUN(a_bot_told_to_appear_inside_a_station_appears_outside_it);
    RUN(a_start_far_out_on_a_station_is_moved_off_it);
    RUN(phasers_are_held_like_a_stock_client);
    RUN(torpedoes_leave_one_tube_at_a_time);
    RUN(cannons_wait_their_own_cooldown_on_the_weapon_update);
    RUN(a_single_fire_group_fires_one_cannon_a_weapon_update);
    RUN(a_cannon_fires_only_where_its_bolt_can_arrive_and_its_arcs_reach);
    RUN(a_tube_bears_on_where_the_target_is_within_a_square_arc);
    RUN(a_torpedo_leaves_along_its_tube_not_at_the_target);
    RUN(a_tube_holds_its_ready_torpedoes_and_reloads_each_place);
    RUN(a_ship_carries_only_so_many_torpedoes_of_a_kind);
    RUN(another_kind_of_torpedo_empties_the_tubes_and_leaves_at_its_own_speed);
    RUN(fragment_acks_do_not_swallow_the_next_message);
    RUN(idle_messages_have_no_length);
    RUN(joins_word_for_word_like_a_stock_client);
    RUN(each_connection_has_its_own_number);
    RUN(joins_a_server_that_checks_for_the_original_files);
    RUN(the_listed_files_are_taken_and_a_changed_one_is_refused);
    RUN(a_new_ship_waits_for_a_player_who_is_not_ready);
    RUN(bot_can_be_rammed_destroyed_and_rammed_again);
    RUN(bots_read_a_mods_ships_from_their_first_join);
    RUN(bots_answer_about_the_hosts_file);
    RUN(worn_engines_fly_the_bot_slower);
    RUN(a_bot_picks_what_its_sensors_show_or_have_identified);
    RUN(a_captain_leaves_a_docking_ship_alone);
    RUN(a_captain_finishes_a_target_before_the_next);
    RUN(a_captain_fires_torpedoes_where_the_games_pilot_would);
    RUN(a_captain_flies_at_the_speed_it_drew);
    RUN(orders_fly_turn_switch_and_fire_as_told);
    RUN(orders_aim_at_a_pod_or_nacelle);
    RUN(orders_go_on_looking_for_the_nearest);
    RUN(a_bot_leaves_when_its_time_is_up);
    RUN(a_ship_without_engines_drifts_to_a_stop);
    RUN(the_last_torpedo_goes_though_a_volley_is_two);
    RUN(a_new_ship_has_seen_nothing_and_a_slider_told_is_its_own);
    RUN(weapon_words_say_whether_pulses_fire);
    RUN(a_ship_flies_round_a_planet_in_its_way);
    RUN(a_ship_does_not_fly_round_one_planet_into_another);
TEST_MAIN_END()
