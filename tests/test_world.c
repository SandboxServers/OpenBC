/* ports: 29850-29856 */
/* Planets, suns, asteroids and nebulae: what they do to ships and shots.
 *
 * The rules are read from the rebuilt game. The places of the asteroids of Multi1 are
 * checked against where ships hit them in a recording of a stock server. */

#define TEST_CAN_SPLIT
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
#include "test_util.h"
#include "test_harness.h"
#include "openbc/track.h"
#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/world.h"
#include "ship_systems.h"

#include <math.h>
#include <string.h>

#ifdef _WIN32
#  include <direct.h>
#  define make_dir(path) _mkdir(path)
#else
#  include <sys/stat.h>
#  define make_dir(path) mkdir(path, 0700)
#endif

#define DATA     "data/vanilla-1.1"
#define PORT     test_part_port(29850)
#define MANIFEST "tests/fixtures/manifest.json"
#define GAME_DIR "tests/fixtures/"
#define MAPS     9

static bc_game_registry_t g_reg;
static bc_world_t g_world, g_maps[MAPS + 1];
static const bc_ship_class_t *g_galaxy;
static bc_ship_state_t g_ship;
static bool g_damaged;

static bool close_to(f32 a, f32 b, f32 tolerance) { return fabsf(a - b) <= tolerance; }

/* A Galaxy with this much of its radius between it and the surface of a body */
static void put_above(const bc_body_t *b, f32 height)
{
    bc_ship_init(&g_ship, g_galaxy, 0, bc_make_ship_id(0), 0, 0);
    g_ship.pos = (bc_vec3_t){ b->pos.x, b->pos.y, b->pos.z + b->radius + height };
}

/* A sun that burns, as on Multi4, alone at the origin */
static void one_sun(void)
{
    memset(&g_world, 0, sizeof(g_world));
    g_world.body_count = 1;
    g_world.bodies[0] = (bc_body_t){ BC_BODY_SUN, "Sun", { 0, 0, 0 }, 100, 227, 125, 10, 25, 0 };
}

/* The registry and every map. main() calls it, so that each case stands by itself. */
static bool load_data(void)
{
    static bool loaded;
    if (loaded) return true;
    if (!bc_registry_load_dir(&g_reg, DATA)) return false;
    g_galaxy = bc_registry_find_ship(&g_reg, 3);
    for (int m = 1; m <= MAPS; m++)
        if (!bc_world_load(&g_maps[m], DATA, m, &g_damaged)) return false;
    loaded = g_galaxy != NULL;
    return loaded;
}

TEST(data_loads)
{
    static const int bodies[MAPS + 1] = { 0, 54, 20, 0, 10, 0, 54, 10, 7, 4 };
    static const int nebulae[MAPS + 1] = { 0, 0, 0, 0, 0, 4, 1, 0, 0, 0 };
    ASSERT(load_data());
    for (int m = 1; m <= MAPS; m++) {
        ASSERT_EQ_INT(bodies[m], g_maps[m].body_count);
        ASSERT_EQ_INT(nebulae[m], g_maps[m].nebula_count);
    }
}

/* A map of one nebula with this figure for sensors. */
static bool loads_with_sensors(const char *sensors)
{
    make_dir("test_map_data");
    make_dir("test_map_data/maps");
    FILE *f = fopen("test_map_data/maps/system-1.json", "w");
    if (!f) return false;
    fprintf(f, "{\"name\":\"t\",\"nebulae\":[{\"spheres\":[[0,0,0,10]]%s%s}]}",
            sensors ? ",\"sensors\":" : "", sensors ? sensors : "");
    fclose(f);
    const bool ok = bc_world_load(&g_world, "test_map_data", 1, &g_damaged);
    remove("test_map_data/maps/system-1.json");
    return ok;
}

TEST(a_nebula_takes_any_figure_for_sensors_from_nothing_up)
{
    ASSERT(loads_with_sensors(NULL));
    ASSERT(loads_with_sensors("0.5"));
    ASSERT(loads_with_sensors("1"));
    ASSERT(loads_with_sensors("0"));
    ASSERT(loads_with_sensors("1.01"));
    ASSERT(loads_with_sensors("400"));
    ASSERT(!loads_with_sensors("-0.5"));
    ASSERT(!loads_with_sensors("1e999"));
    ASSERT(!loads_with_sensors("\"half\""));
    ASSERT(!loads_with_sensors("null"));
}

TEST(a_map_without_data_is_empty)
{
    one_sun();
    ASSERT(!bc_world_load(&g_world, DATA, 77, &g_damaged) && !g_damaged);
    ASSERT_EQ_INT(0, g_world.body_count);
    ASSERT_EQ_INT(0, bc_world_sources(&g_world));
    bc_vec3_t from = { -500, 0, 0 }, to = { 500, 0, 0 }, point;
    ASSERT(!bc_world_hides(&g_world, 0, from, to));
    ASSERT(bc_world_stops(&g_world, 0, from, to, false, &point) == NULL);
}

/* A region's name goes to the clients whole, or the map is not taken. */
TEST(a_map_is_taken_whole_or_not_at_all)
{
#ifdef _WIN32
    _mkdir("test_world_data");
    _mkdir("test_world_data/maps");
#else
    mkdir("test_world_data", 0755);
    mkdir("test_world_data/maps", 0755);
#endif
    static const struct { int name, bodies; bool good; } MAPS_[] = {
        { 40, 1, true }, { BC_MAP_NAME - 1, BC_MAX_BODIES, true }, { BC_MAP_NAME, 1, false },
        { 0, 1, false }, { 5, BC_MAX_BODIES + 1, false },
    };
    const char *path = "test_world_data/maps/system-1.json";
    int right = 0, all = (int)(sizeof(MAPS_) / sizeof(MAPS_[0]));
    for (int i = 0; i < all; i++) {
        FILE *f = fopen(path, "w");
        ASSERT(f != NULL);
        fprintf(f, "{\"name\":\"%.*s\",\"bodies\":[", MAPS_[i].name,
                "aaaaaaaaaabbbbbbbbbbccccccccccddddddddddeeeeeeeeeeffffffffffgggggggggg");
        for (int k = 0; k < MAPS_[i].bodies; k++)
            fprintf(f, "%s{\"kind\":\"planet\",\"name\":\"P\",\"position\":[1,2,3],\"radius\":5}",
                    k ? "," : "");
        fputs("],\"nebulae\":[]}", f);
        fclose(f);
        bool ok = bc_world_load(&g_world, "test_world_data", 1, &g_damaged);
        if (ok == MAPS_[i].good && g_damaged == !ok &&
            (int)strlen(g_world.name) == (ok ? MAPS_[i].name : 0) &&
            g_world.body_count == (ok ? MAPS_[i].bodies : 0)) right++;
        else printf("name %d, bodies %d: %d\n", MAPS_[i].name, MAPS_[i].bodies, ok);
    }
    remove(path);
    ASSERT_EQ_INT(right, all);
}

/* Where three stock ships hit an asteroid, from what their clients reported. The hull
 * of one that touches lies at the surface: between 0.8 of the model's size and all. */
TEST(asteroids_are_where_stock_ships_hit_them)
{
    static const struct { int asteroid; bc_vec3_t at; } hits[] = {
        { 6, { 28.21f, -54.19f, -30.09f } },  { 6, { 28.98f, -52.32f, -30.19f } },
        { 6, { 28.31f, -53.76f, -30.16f } },  { 6, { 28.72f, -53.17f, -30.42f } },
        { 30, { 61.67f, 43.40f, -71.19f } },  { 30, { 62.45f, 42.12f, -70.17f } },
        { 30, { 62.26f, 42.29f, -70.21f } },  { 50, { -70.08f, 25.53f, -35.86f } },
    };
    for (size_t i = 0; i < sizeof(hits) / sizeof(hits[0]); i++) {
        const bc_body_t *b = &g_maps[1].bodies[hits[i].asteroid];
        f32 away = bc_vec3_dist(hits[i].at, b->pos);
        ASSERT(away > 0.8f * b->extent && away < b->extent);
        ASSERT(close_to(away, b->radius, 0.1f * b->radius));
    }
}

/* From a list of the objects on a running original. These two lie so close to others
 * that they would have been moved, had the game asked for room for their full size. */
TEST(two_asteroids_of_multi6_lie_close_to_others)
{
    const bc_vec3_t a = { -12, -36, -32 }, b = { 97, -34, -18 };
    ASSERT(bc_vec3_dist(g_maps[6].bodies[29].pos, a) < 0.001f);
    ASSERT(bc_vec3_dist(g_maps[6].bodies[35].pos, b) < 0.001f);
}

TEST(touching_a_planet_or_sun_counts_from_hull_to_surface)
{
    one_sun();
    put_above(&g_world.bodies[0], g_galaxy->radius + 0.1f);
    ASSERT(bc_world_touched(&g_world, &g_ship, g_galaxy) == NULL);
    put_above(&g_world.bodies[0], g_galaxy->radius - 0.1f);
    ASSERT(bc_world_touched(&g_world, &g_ship, g_galaxy) == &g_world.bodies[0]);
    g_world.bodies[0].kind = BC_BODY_PLANET;
    ASSERT(bc_world_touched(&g_world, &g_ship, g_galaxy) != NULL);
    /* What hitting a rock does is for the ship's client to report. */
    g_world.bodies[0].kind = BC_BODY_ASTEROID;
    ASSERT(bc_world_touched(&g_world, &g_ship, g_galaxy) == NULL);
}

TEST(an_atmosphere_burns_by_depth_and_speed)
{
    f32 shields, hull;
    one_sun();
    put_above(&g_world.bodies[0], 25.0f);                   /* four fifths deep */
    ASSERT(!bc_world_burn(&g_world, 0, &g_ship, g_galaxy, &shields, &hull));
    g_ship.vel.x = 0.5f;
    ASSERT(!bc_world_burn(&g_world, 0, &g_ship, g_galaxy, &shields, &hull));
    g_ship.vel.x = 3.75f;
    ASSERT(bc_world_burn(&g_world, 0, &g_ship, g_galaxy, &shields, &hull));
    ASSERT(close_to(shields, 4.0f, 0.01f) && close_to(hull, 10.0f, 0.01f));
    g_ship.vel.x = 20.0f;
    ASSERT(bc_world_burn(&g_world, 0, &g_ship, g_galaxy, &shields, &hull));
    ASSERT(close_to(shields, 8.0f, 0.01f) && close_to(hull, 20.0f, 0.01f));

    put_above(&g_world.bodies[0], 125.5f);
    g_ship.vel.x = 20.0f;
    ASSERT(!bc_world_burn(&g_world, 0, &g_ship, g_galaxy, &shields, &hull));
}

TEST(only_the_suns_of_multi4_burn)
{
    for (int m = 1; m <= MAPS; m++)
        for (int i = 0; i < g_maps[m].body_count; i++) {
            const bc_body_t *b = &g_maps[m].bodies[i];
            ASSERT(close_to(b->shield_damage, m == 4 ? 10.0f : 0.0f, 0.001f));
            ASSERT(close_to(b->hull_damage, m == 4 ? 25.0f : 0.0f, 0.001f));
        }
}

/* Its four clouds reach over each other, but it is one nebula. */
TEST(the_nebula_of_multi6_burns_once)
{
    const bc_world_t *w = &g_maps[6];
    bc_ship_init(&g_ship, g_galaxy, 0, bc_make_ship_id(0), 0, 0);
    g_ship.pos = (bc_vec3_t){ 50, 0, 0 };
    f32 shields = 0.0f, hull = 0.0f, s, h;
    for (int i = 0; i < bc_world_sources(w); i++)
        if (bc_world_burn(w, i, &g_ship, g_galaxy, &s, &h)) { shields += s; hull += h; }
    ASSERT(close_to(shields, 1.0f, 0.001f) && close_to(hull, 1.0f, 0.001f));

    /* The ship's own size counts. */
    int nebula = w->body_count;
    g_ship.pos = (bc_vec3_t){ 50, 150, 400 + g_galaxy->radius - 0.1f };
    ASSERT(bc_world_burn(w, nebula, &g_ship, g_galaxy, &s, &h));
    g_ship.pos.z += 0.2f;
    ASSERT(!bc_world_burn(w, nebula, &g_ship, g_galaxy, &s, &h));
    ASSERT(!bc_world_burn(&g_maps[5], 0, &g_ship, g_galaxy, &s, &h));
}

TEST(shields_burn_before_the_hull)
{
    bc_ship_init(&g_ship, g_galaxy, 0, bc_make_ship_id(0), 0, 0);
    f32 hull = g_ship.hull_hp;
    ASSERT(!bc_combat_apply_burn(&g_ship, g_galaxy, 10.0f, 25.0f));
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ASSERT(close_to(g_ship.shield_hp[i], g_galaxy->shield_hp[i] - 10.0f, 0.01f));
    ASSERT(close_to(g_ship.hull_hp, hull, 0.01f));

    g_ship.shield_hp[2] = 4.0f;                             /* one down is enough */
    ASSERT(bc_combat_apply_burn(&g_ship, g_galaxy, 10.0f, 25.0f));
    ASSERT(g_ship.shield_hp[2] == 0.0f);
    ASSERT(close_to(g_ship.hull_hp, hull - 25.0f, 0.01f));

    /* A cloaked ship has none. */
    bc_ship_init(&g_ship, g_galaxy, 0, bc_make_ship_id(0), 0, 0);
    g_ship.shield_active_now = 0;
    ASSERT(bc_combat_apply_burn(&g_ship, g_galaxy, 10.0f, 25.0f));
    ASSERT(close_to(g_ship.shield_hp[0], g_galaxy->shield_hp[0], 0.01f));
    ASSERT(close_to(g_ship.hull_hp, hull - 25.0f, 0.01f));

    ASSERT(bc_combat_apply_burn(&g_ship, g_galaxy, 0.0f, hull));
    ASSERT(!g_ship.alive);
}

TEST(what_stops_a_shot)
{
    bc_vec3_t point, a = { -300, 0, 0 }, b = { 300, 0, 0 };
    one_sun();
    /* A sun stops it at the glow, on the way in. */
    ASSERT(bc_world_stops(&g_world, 0, a, b, false, &point) == &g_world.bodies[0]);
    ASSERT(close_to(point.x, -227.0f, 0.1f));
    ASSERT(bc_world_hides(&g_world, 0, a, b));
    /* Not reached, or beside it */
    b.x = -230;
    ASSERT(bc_world_stops(&g_world, 0, a, b, false, &point) == NULL);
    ASSERT(!bc_world_hides(&g_world, 0, a, b));
    a = (bc_vec3_t){ -300, 228, 0 }; b = (bc_vec3_t){ 300, 228, 0 };
    ASSERT(bc_world_stops(&g_world, 0, a, b, false, &point) == NULL);
    ASSERT(!bc_world_hides(&g_world, 0, a, b));
    /* Within the glow beams work and torpedoes do not. */
    a = (bc_vec3_t){ -20, 200, 0 }; b = (bc_vec3_t){ 20, 200, 0 };
    ASSERT(!bc_world_hides(&g_world, 0, a, b));
    ASSERT(bc_world_stops(&g_world, 0, a, b, false, &point) != NULL);
    ASSERT(close_to(point.x, -20.0f, 0.01f));

    /* A rock never keeps a phaser from firing, but takes what it does. */
    g_world.bodies[0].kind = BC_BODY_ASTEROID;
    a = (bc_vec3_t){ -300, 0, 0 }; b = (bc_vec3_t){ 300, 0, 0 };
    ASSERT(!bc_world_hides(&g_world, 0, a, b));
    ASSERT(bc_world_stops(&g_world, 0, a, b, true, &point) != NULL);
    ASSERT(close_to(point.x, -100.0f, 0.1f));
    g_world.bodies[0].kind = BC_BODY_PLANET;
    ASSERT(bc_world_stops(&g_world, 0, a, b, true, &point) == NULL);
}

TEST(fixed_asteroids_stop_beams_and_torpedoes_on_multi1_and_multi6)
{
    static const int maps[] = { 1, 6 };
    for (int m = 0; m < 2; m++) {
        const bc_world_t *world = &g_maps[maps[m]];
        ASSERT_EQ_INT(54, world->body_count);
        for (int i = 0; i < world->body_count; i++) {
            const bc_body_t *rock = &world->bodies[i];
            ASSERT_EQ_INT(BC_BODY_ASTEROID, rock->kind);

            bc_vec3_t from = rock->pos, to = rock->pos;
            from.y -= rock->radius + 0.5f;
            to.y += rock->radius + 0.5f;
            bc_vec3_t surface = rock->pos;
            surface.y -= rock->radius;
            bc_vec3_t short_of_rock = surface;
            short_of_rock.y -= 0.25f;
            bc_vec3_t beside_from = from, beside_to = to;
            beside_from.x += rock->radius + 0.5f;
            beside_to.x = beside_from.x;

            ASSERT(!bc_world_hides(world, rock->place, from, to));
            /* Beams check rocks only. Torpedoes check all solid bodies. */
            for (int beam = 0; beam < 2; beam++) {
                bc_vec3_t point;
                ASSERT(bc_world_stops(world, rock->place, from, to,
                                      beam != 0, &point) == rock);
                ASSERT(bc_vec3_dist(point, surface) < 0.001f);
                ASSERT(bc_world_stops(world, rock->place, from, short_of_rock,
                                      beam != 0, &point) == NULL);
                ASSERT(bc_world_stops(world, rock->place, beside_from, beside_to,
                                      beam != 0, &point) == NULL);
            }
        }
    }

    /* Cross two rocks in either direction, including the later entry first. */
    static const int pairs[][2] = { { 12, 29 }, { 2, 35 } };
    const bc_world_t *world = &g_maps[6];
    for (int i = 0; i < 2; i++) {
        const bc_body_t *a = &world->bodies[pairs[i][0]];
        const bc_body_t *b = &world->bodies[pairs[i][1]];
        ASSERT_EQ_INT(a->place, b->place);
        bc_vec3_t dir = bc_vec3_normalize(bc_vec3_sub(b->pos, a->pos));
        bc_vec3_t from = bc_vec3_sub(a->pos, bc_vec3_scale(dir, a->radius + 0.5f));
        bc_vec3_t to = bc_vec3_add(b->pos, bc_vec3_scale(dir, b->radius + 0.5f));

        for (int beam = 0; beam < 2; beam++) {
            bc_vec3_t point;
            ASSERT(bc_world_stops(world, a->place, from, to, beam != 0, &point) == a);
            ASSERT(close_to(bc_vec3_dist(from, point), 0.5f, 0.001f));
            ASSERT(bc_world_stops(world, b->place, to, from, beam != 0, &point) == b);
            ASSERT(close_to(bc_vec3_dist(to, point), 0.5f, 0.001f));
        }
    }
}

TEST(a_hidden_bank_does_not_fire_and_keeps_its_charge)
{
    static bc_ship_state_t target;
    bc_ship_init(&g_ship, g_galaxy, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&target, g_galaxy, 2, bc_make_ship_id(1), 1, 1);
    g_ship.fwd = (bc_vec3_t){ 0, 1, 0 };
    g_ship.up = (bc_vec3_t){ 0, 0, 1 };
    target.pos.y = 30.0f;
    ASSERT(bc_combat_phasers_ready(&g_ship, g_galaxy, &target));
    f32 charge = 0.0f, after = 0.0f, damage = 0.0f;
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
        g_ship.phaser_hidden[i] = true;
        charge += g_ship.phaser_charge[i];
    }
    ASSERT(!bc_combat_phasers_ready(&g_ship, g_galaxy, &target));
    for (int i = 0; i < 60; i++)
        damage += bc_combat_phaser_hold_tick(&g_ship, g_galaxy, &target, 1.0f / 30.0f, NULL);
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) after += g_ship.phaser_charge[i];
    ASSERT(damage == 0.0f && after == charge);
}

/* A client looks for a start within 100 of the middle that the game calls empty. None
 * of those may be the end of the ship, for any ship on any map. */
TEST(no_ship_dies_where_it_starts)
{
    for (int m = 1; m <= MAPS; m++) {
        int starts = 0;
        for (int s = 0; s < g_reg.ship_count; s++) {
            const bc_ship_class_t *cls = &g_reg.ships[s];
            bc_ship_init(&g_ship, cls, s, bc_make_ship_id(0), 0, 0);
            g_ship.vel.y = 10.0f;
            for (int n = 0; n < 21 * 21 * 21; n++) {
                g_ship.pos = (bc_vec3_t){ (f32)(n % 21 * 10 - 100),
                                          (f32)(n / 21 % 21 * 10 - 100),
                                          (f32)(n / 441 * 10 - 100) };
                if (!bc_world_is_free(&g_maps[m], 0, g_ship.pos, cls->radius)) continue;
                starts++;
                ASSERT(bc_world_touched(&g_maps[m], &g_ship, cls) == NULL);
                f32 shields, hull;
                for (int i = 0; i < g_maps[m].body_count; i++)
                    ASSERT(!bc_world_burn(&g_maps[m], i, &g_ship, cls, &shields, &hull));
            }
        }
        ASSERT(starts > g_reg.ship_count * 500);
    }
}

/* --- With a server --- */

static bc_test_server_t g_srv;
static bc_test_client_t g_cli[3];

/* An Akira that faces +Y */
static bool spawn_at(int slot, bc_vec3_t at)
{
    bc_test_client_t *c = &g_cli[slot];
    u8 blob[256] = { 0 }, msg[320];
    bc_buffer_t b;
    bc_buf_init(&b, blob, sizeof(blob));
    bool ok = bc_buf_write_i32(&b, 0x8008) && bc_buf_write_i32(&b, bc_make_ship_id(slot)) &&
              bc_buf_write_u8(&b, 1) && bc_buf_write_f32(&b, at.x) &&
              bc_buf_write_f32(&b, at.y) && bc_buf_write_f32(&b, at.z) &&
              bc_buf_write_f32(&b, 1.0f);
    for (int i = 0; i < 3; i++) ok = ok && bc_buf_write_f32(&b, 0.0f);
    int len = bc_build_object_create_team(msg, sizeof(msg), (u8)slot, (u8)(slot + 2), blob,
                                          test_ship_systems(blob, (int)sizeof(blob)));
    return ok && len > 0 && test_client_send_reliable(c, msg, len);
}

/* What the second player hears about the first one's end */
static int g_explosions, g_scores, g_repairs;
static bool g_lowered;      /* the first ship has its shields off in the next game */

static void hear(void *ctx, const u8 *msg, int len)
{
    (void)ctx;
    i32 head[5] = { 0 };
    if (len >= 21 && msg[0] == BC_OP_PYTHON_EVENT) {
        memcpy(head, msg + 1, sizeof(head));     /* factory, event, source, ship, killer */
        if (head[1] == BC_EVENT_OBJECT_EXPLODING && head[3] == bc_make_ship_id(0) &&
            head[4] == 0) g_explosions++;
        if (head[1] == BC_EVENT_REPAIR_COMPLETED && head[3] == bc_make_ship_id(0))
            g_repairs++;
    }
    if (len >= 5 && msg[0] == BC_MSG_SCORE_CHANGE) {
        memcpy(head, msg + 1, 4);
        if (head[0] == 0) g_scores++;
    }
}

/* Fly a server on this map with a ship for each place, and fire from the first at the
 * second with all it has. The server's record goes to build/world_test.tsv. */
static bool play(int port, const char *system, const bc_vec3_t *places, int ships,
                 bool fire, int seconds)
{
    static const char *const names[] = { "Ann", "Ben", "Cat" };
    static char track[64];
    snprintf(track, sizeof(track), "build/world_test%s.tsv", test_part_tag());
    const char *args[] = { "--system", system, "--no-collision", "--track", track };
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    memcpy(g_test_server_args, args, sizeof(args));
    memset(g_cli, 0, sizeof(g_cli));
    remove(track);

    if (!bc_net_init()) return false;
    bool ok = test_server_start(&g_srv, (u16)port, MANIFEST);
    int joined = 0;
    for (; ok && joined < ships; joined++)
        ok = test_client_connect(&g_cli[joined], (u16)port, names[joined], (u8)joined,
                                 GAME_DIR);
    g_explosions = g_scores = g_repairs = 0;
    g_cli[1].on_msg = hear;
    for (int i = 0; ok && i < ships; i++) ok = spawn_at(i, places[i]);
    if (ok && g_lowered) {
        const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
        bc_ship_init(&g_ship, akira, 0, bc_make_ship_id(0), 0, 0);
        bc_ship_assign_subsystem_ids(&g_ship, akira);
        int shields = 0;
        while (shields < akira->subsystem_count &&
               strcmp(akira->subsystems[shields].type, "shield") != 0) shields++;
        u8 msg[24];
        bc_buffer_t b;
        bc_buf_init(&b, msg, sizeof(msg));
        ok = shields < akira->subsystem_count &&
             bc_buf_write_u8(&b, BC_OP_SUBSYS_STATUS) && bc_buf_write_i32(&b, 0x104) &&
             bc_buf_write_i32(&b, BC_EVENT_SUBSYS_STATUS) && bc_buf_write_i32(&b, 0) &&
             bc_buf_write_i32(&b, g_ship.subsys_obj_id[shields]) &&
             bc_buf_write_u8(&b, 0) && test_client_send_reliable(&g_cli[0], msg, (int)b.pos);
    }
    if (ok && fire) {
        Sleep(300);
        i32 shooter = bc_make_ship_id(0), target = bc_make_ship_id(1);
        const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
        bc_ship_init(&g_ship, akira, 0, shooter, 0, 0);
        bc_ship_assign_subsystem_ids(&g_ship, akira);
        bc_hull_point_t middle = { 0, 0, 0, 0 };
        u8 msg[64];
        int len = bc_build_torpedo_fire(msg, sizeof(msg), g_ship.subsys_obj_id[7], 2,
                                        0, 1, 0, true, target, middle);
        ok = len > 0 && test_client_send_reliable(&g_cli[0], msg, len);
        bc_buffer_t b;
        bc_buf_init(&b, msg, sizeof(msg));
        ok = ok && bc_buf_write_u8(&b, BC_OP_START_FIRING) &&
             bc_buf_write_i32(&b, 0x8128) && bc_buf_write_i32(&b, 0x008000D8) &&
             bc_buf_write_i32(&b, 0) && bc_buf_write_i32(&b, shooter + 6) &&
             bc_buf_write_i32(&b, target) && bc_buf_write_i32(&b, 0) &&
             test_client_send_reliable(&g_cli[0], msg, (int)b.pos);
    }
    u32 start = bc_ms_now();
    while (ok && bc_ms_now() - start < (u32)seconds * 1000)
        for (int i = 0; i < ships; i++) test_client_drain(&g_cli[i], 50);

    for (int i = 0; i < joined; i++) test_client_disconnect(&g_cli[i]);
    Sleep(100);
    test_server_stop(&g_srv);
    bc_net_shutdown();
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    return ok;
}

/* The least of its six shields a player's ship had, in percent; -1 = never seen */
static f32 weakest_shield(const char *name)
{
    static char line[8192];
    f32 least = -1.0f;
    char track[64];
    snprintf(track, sizeof(track), "build/world_test%s.tsv", test_part_tag());
    FILE *f = fopen(track, "r");
    if (!f) return least;
    while (fgets(line, sizeof(line), f)) {
        char kind[16], who[32], sides[128];
        if (sscanf(line, "%*s %*s %15s %*s %31s %*s %*s %*s %*s %*s %*s %127s",
                   kind, who, sides) != 3 ||
            strcmp(kind, "ship") != 0 || strcmp(who, name) != 0) continue;
        for (char *p = sides; *p; p++) {
            f32 v = strtof(p, &p);
            if (least < 0.0f || v < least) least = v;
            if (*p != ',') break;
        }
    }
    fclose(f);
    return least;
}

/* Of a ship's rows: the hull at its death, the hull of the first and the number of the rows
 * of its wreck, and whether one of those came before the death. */
static bool wreck_rows(const char *name, f32 *death, f32 *first, int *rows)
{
    static char line[8192];
    bool early = false, died = false;
    char track[64];
    *death = *first = -1.0f;
    *rows = 0;
    snprintf(track, sizeof(track), "build/world_test%s.tsv", test_part_tag());
    FILE *f = fopen(track, "r");
    while (f && fgets(line, sizeof(line), f)) {
        char kind[16], who[32], hull[16];
        if (sscanf(line, "%*s %*s %15s %*s %31s %*s %*s %*s %*s %*s %15s",
                   kind, who, hull) != 3 || strcmp(who, name) != 0) continue;
        if (!strcmp(kind, "death")) { died = true; *death = strtof(hull, NULL); }
        if (strcmp(kind, "ship") != 0 || !strstr(line, "\t" BC_TRACK_WRECK)) continue;
        early = early || !died;
        if ((*rows)++ == 0) *first = strtof(hull, NULL);
    }
    if (f) fclose(f);
    return died && !early;
}

static int log_lines(int port, const char *text)
{
    char path[64], line[1024];
    snprintf(path, sizeof(path), "server_test_%d%s.log", port, test_part_tag());
    FILE *f = fopen(path, "r");
    int found = 0;
    while (f && fgets(line, sizeof(line), f))
        if (strstr(line, text)) found++;
    if (f) fclose(f);
    return found;
}

/* The collision setting is off here, and does not matter. */
TEST(a_planet_ends_a_ship_and_nobody_gets_points)
{
    const bc_body_t *b = &g_maps[2].bodies[3];
    bc_vec3_t places[2] = { b->pos, { 0, 0, 0 } };
    places[0].z += b->radius;
    ASSERT(play(PORT, "2", places, 2, false, 2));
    ASSERT_EQ_INT(1, log_lines(PORT, "Ann flew into Planet 4"));
    ASSERT_EQ_INT(0, log_lines(PORT, "Ben flew into"));

    /* The other player hears of the explosion and of a score, both without a killer. */
    ASSERT_EQ_INT(1, g_explosions);
    ASSERT_EQ_INT(1, g_scores);

    /* The record goes on with the wreck, with the hull as it is. */
    f32 death, first;
    int rows;
    ASSERT(wreck_rows("Ann", &death, &first, &rows));
    ASSERT(rows > 3);
    ASSERT(death < 100.0f && first <= death);
    ASSERT(!wreck_rows("Ben", &death, &first, &rows) && rows == 0);
}

/* The same fight just above a planet and with its edge between the two */
TEST(a_planet_stops_beams_and_torpedoes)
{
    const bc_body_t *b = &g_maps[2].bodies[3];
    for (int hidden = 0; hidden < 2; hidden++) {
        f32 z = b->pos.z + b->radius + (hidden ? -2.0f : 12.0f);
        bc_vec3_t places[2] = { { b->pos.x, b->pos.y - 45.0f, z },
                                { b->pos.x, b->pos.y + 45.0f, z } };
        int port = PORT + 2 + hidden;
        ASSERT(play(port, "2", places, 2, true, 9));
        ASSERT_EQ_INT(0, log_lines(port, "flew into"));
        ASSERT_EQ_INT(1, log_lines(port, "holds phasers on Ben"));
        ASSERT_EQ_INT(hidden ? 0 : 1, log_lines(port, "torpedo hit: Ann -> Ben"));
        f32 left = weakest_shield("Ben");
        ASSERT(hidden ? left == 100.0f : left > 0.0f && left < 99.0f);
    }
}

/* An asteroid takes what was meant for the ship behind it, and so does a third ship. */
TEST(what_is_in_between_takes_the_shot)
{
    const bc_body_t *rock = &g_maps[1].bodies[0];
    bc_vec3_t behind_rock[2] = { rock->pos, rock->pos };
    behind_rock[0].y -= 12.0f;
    behind_rock[1].y += 12.0f;
    ASSERT(play(PORT + 4, "1", behind_rock, 2, true, 5));
    ASSERT_EQ_INT(1, log_lines(PORT + 4, "holds phasers on Ben"));
    ASSERT_EQ_INT(0, log_lines(PORT + 4, "torpedo hit"));
    ASSERT(weakest_shield("Ben") == 100.0f);

    const bc_vec3_t in_line[3] = { { 0, 0, 0 }, { 0, 40, 0 }, { 0, 20, 0 } };
    ASSERT(play(PORT + 5, "3", in_line, 3, true, 5));
    ASSERT_EQ_INT(1, log_lines(PORT + 5, "torpedo hit: Ann -> Cat"));
    ASSERT(weakest_shield("Ben") == 100.0f);
    f32 cat = weakest_shield("Cat");
    ASSERT(cat >= 0.0f && cat < 99.0f);
}

/* The hull burns all the time, but is repaired, and that announced, three times a
 * second as in the original. */
TEST(a_burning_hull_is_not_announced_at_every_tick)
{
    const bc_vec3_t places[2] = { { 50, 0, 0 }, { 50, 2000, 0 } };
    g_lowered = true;
    bool ok = play(PORT + 6, "6", places, 2, false, 5);
    g_lowered = false;
    ASSERT(ok);
    printf("    %d repairs in 5 s\n", g_repairs);
    ASSERT(g_repairs >= 9 && g_repairs <= 17);
}

/* Albirea has three places and Poseidon two; the players start in the last. What is
 * in one does nothing to a ship in another. */
/* For one map of them all: twelve places, and each body in its own. */
TEST(all_maps_fit_beside_each_other)
{
    int bodies = 0, nebulae = 0;
    ASSERT(bc_world_load(&g_world, DATA, 3, &g_damaged));
    for (int m = 1; m <= MAPS; m++)
        if (m != 3) ASSERT(bc_world_add(&g_world, DATA, m, &g_damaged));
    ASSERT_EQ_INT(12, g_world.place_count);
    ASSERT_EQ_INT(0, bc_world_place(&g_world, "Multi3", 6));
    ASSERT(strcmp(g_world.name, "Multi3") == 0);
    for (int m = 1; m <= MAPS; m++) {
        static bc_world_t one;
        ASSERT(bc_world_load(&one, DATA, m, &g_damaged));
        bodies += one.body_count;
        nebulae += one.nebula_count;
        for (int p = 0; p < one.place_count; p++) {
            const int at = bc_world_place(&g_world, one.places[p], (int)strlen(one.places[p]));
            int here = 0, there = 0;
            ASSERT(at >= 0);
            for (int i = 0; i < one.body_count; i++) here += one.bodies[i].place == p;
            for (int i = 0; i < g_world.body_count; i++) there += g_world.bodies[i].place == at;
            ASSERT_EQ_INT(here, there);
        }
    }
    ASSERT_EQ_INT(bodies, g_world.body_count);
    ASSERT_EQ_INT(nebulae, g_world.nebula_count);
    ASSERT(!bc_world_add(&g_world, DATA, 77, &g_damaged) && !g_damaged);
    ASSERT_EQ_INT(12, g_world.place_count);
}

TEST(a_map_of_several_places_loads_them_all)
{
    ASSERT(bc_world_load(&g_world, DATA, 8, &g_damaged));
    ASSERT_EQ_INT(3, g_world.place_count);
    ASSERT(strcmp(g_world.name, "Albirea3") == 0);
    ASSERT_EQ_INT(0, bc_world_place(&g_world, "Albirea3", 8));
    ASSERT_EQ_INT(1, bc_world_place(&g_world, "Albirea1", 8));
    ASSERT_EQ_INT(2, bc_world_place(&g_world, "Albirea2", 8));
    ASSERT_EQ_INT(-1, bc_world_place(&g_world, "Albirea", 7));

    /* Each body does its harm in its own place only. */
    for (int i = 0; i < g_world.body_count; i++) {
        const bc_body_t *b = &g_world.bodies[i];
        bc_ship_state_t ship;
        memset(&ship, 0, sizeof(ship));
        ship.pos = b->pos;
        ship.place = b->place;
        ASSERT(bc_world_touched(&g_world, &ship, g_galaxy) != NULL);
        ship.place = BC_PLACE_WARPING;
        ASSERT(bc_world_touched(&g_world, &ship, g_galaxy) == NULL);
        bc_vec3_t from = b->pos, to = b->pos, point;
        from.y -= b->extent + 100.0f;
        to.y += b->extent + 100.0f;
        ASSERT(bc_world_stops(&g_world, b->place, from, to, false, &point) != NULL);
        ASSERT(bc_world_stops(&g_world, BC_PLACE_WARPING, from, to, false, &point) == NULL);
    }

    ASSERT(bc_world_load(&g_world, DATA, 9, &g_damaged));
    ASSERT_EQ_INT(2, g_world.place_count);
    ASSERT_EQ_INT(1, bc_world_place(&g_world, "Poseidon1", 9));
    ASSERT(bc_world_load(&g_world, DATA, 1, &g_damaged));
    ASSERT_EQ_INT(1, g_world.place_count);
}

/* A warp to a region of another map: a place of its own, the same for the same name. */
TEST(a_region_of_another_map_is_a_place_of_its_own)
{
    ASSERT(bc_world_load(&g_world, DATA, 9, &g_damaged));
    ASSERT_EQ_INT(1, bc_world_visit(&g_world, "Poseidon1", 9));
    const int old = bc_world_visit(&g_world, "Albirea3", 8);
    ASSERT_EQ_INT(BC_MAX_PLACES, old);
    ASSERT_EQ_INT(old, bc_world_visit(&g_world, "Albirea3", 8));
    ASSERT_EQ_INT(old + 1, bc_world_visit(&g_world, "Multi1", 6));
    ASSERT(strcmp(bc_world_place_name(&g_world, (u8)old), "Albirea3") == 0);
    ASSERT(strcmp(bc_world_place_name(&g_world, 0), "Poseidon2") == 0);
    ASSERT(strcmp(bc_world_place_name(&g_world, BC_PLACE_WARPING), "") == 0);
    ASSERT(!bc_places_meet((u8)old, 0) && bc_places_meet((u8)old, (u8)old));

    char name[] = "Other00";
    for (int i = 0; i < BC_MAX_ELSEWHERE; i++) {        /* past the table: no other's place */
        name[5] = (char)('0' + i / 10);
        name[6] = (char)('0' + i % 10);
        const int at = bc_world_visit(&g_world, name, 7);
        ASSERT_EQ_INT(BC_MAX_PLACES + (i + 2 < BC_MAX_ELSEWHERE ? i + 2 : BC_MAX_ELSEWHERE), at);
    }
    ASSERT(strcmp(bc_world_place_name(&g_world, BC_MAX_PLACES + BC_MAX_ELSEWHERE), "") == 0);

    memset(&g_world, 0, sizeof(g_world));               /* a server without the data */
    ASSERT_EQ_INT(-1, bc_world_visit(&g_world, "Albirea3", 8));
}

TEST_MAIN_BEGIN()
    if (!load_data()) return 1;
    RUN(all_maps_fit_beside_each_other);
    RUN(a_region_of_another_map_is_a_place_of_its_own);
    RUN(a_map_of_several_places_loads_them_all);
    RUN(data_loads);
    RUN(a_nebula_takes_any_figure_for_sensors_from_nothing_up);
    RUN(a_map_without_data_is_empty);
    RUN(a_map_is_taken_whole_or_not_at_all);
    RUN(asteroids_are_where_stock_ships_hit_them);
    RUN(two_asteroids_of_multi6_lie_close_to_others);
    RUN(touching_a_planet_or_sun_counts_from_hull_to_surface);
    RUN(an_atmosphere_burns_by_depth_and_speed);
    RUN(only_the_suns_of_multi4_burn);
    RUN(the_nebula_of_multi6_burns_once);
    RUN(shields_burn_before_the_hull);
    RUN(what_stops_a_shot);
    RUN(fixed_asteroids_stop_beams_and_torpedoes_on_multi1_and_multi6);
    RUN(a_hidden_bank_does_not_fire_and_keeps_its_charge);
    RUN(no_ship_dies_where_it_starts);
    RUN(a_planet_ends_a_ship_and_nobody_gets_points);
    RUN(a_planet_stops_beams_and_torpedoes);
    RUN(what_is_in_between_takes_the_shot);
    RUN(a_burning_hull_is_not_announced_at_every_tick);
TEST_MAIN_END()
