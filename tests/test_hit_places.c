/* Which systems of a ship a hit hurts: how far each beam reaches, where a system is
 * hurt that lies outside the hull, and that weapon groups are never hurt while pods
 * and nacelles are.
 *
 * The sizes and places are from the game's ship scripts, the rules from the rebuilt
 * game. The fight at the end was fought nine times on a stock server, and there the
 * Sovereign lost its first aft tractor every time and none of its aft tubes. */

#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/movement.h"
#include "openbc/hull.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/ship_power.h"
#include "openbc/tractor.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#   include <direct.h>
#else
#   include <sys/stat.h>
#endif

static bc_game_registry_t g_reg;

static const bc_ship_class_t *ship_named(const char *name)
{
    for (int i = 0; i < g_reg.ship_count; i++)
        if (strcmp(g_reg.ships[i].name, name) == 0) return &g_reg.ships[i];
    return NULL;
}

static int slot_named(const bc_ship_class_t *cls, const char *name)
{
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
        if (ss && strcmp(ss->name, name) == 0) return i;
    }
    return -1;
}

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
}

/* === How far a beam reaches === */

TEST(every_bank_has_its_ships_beam_size)
{
    static const struct { const char *ship; f32 size; } SIZES[] = {
        { "Akira", 0.15f }, { "Ambassador", 0.1f }, { "Galaxy", 0.15f },
        { "Nebula", 0.25f }, { "Sovereign", 0.15f }, { "Vorcha", 0.18f },
        { "Warbird", 0.1f }, { "Marauder", 0.08f }, { "KessokLight", 0.25f },
        { "Shuttle", 0.1f },
    };
    for (size_t i = 0; i < sizeof(SIZES) / sizeof(*SIZES); i++) {
        const bc_ship_class_t *cls = ship_named(SIZES[i].ship);
        ASSERT(cls != NULL && cls->phaser_banks > 0);
        for (int j = 0, bank = 0; j < cls->subsystem_count; j++) {
            const char *type = cls->subsystems[j].type;      /* cannons are counted too */
            if (strcmp(type, "phaser") == 0)
                ASSERT(fabsf(bc_combat_bank_hit_radius(cls, bank) - SIZES[i].size) < 1e-4f);
            if (strcmp(type, "phaser") == 0 || strcmp(type, "pulse_weapon") == 0) bank++;
        }
    }
    /* The Galor's forward beam is bigger than its others. */
    const bc_ship_class_t *galor = ship_named("Galor");
    int big = 0, small = 0;
    for (int bank = 0; bank < galor->phaser_banks; bank++) {
        f32 size = bc_combat_bank_hit_radius(galor, bank);
        if (fabsf(size - 0.15f) < 1e-4f) big++;
        if (fabsf(size - 0.1f) < 1e-4f) small++;
    }
    ASSERT_EQ_INT(big, 1);
    ASSERT_EQ_INT(small, galor->phaser_banks - 1);
}

/* A mod made before the data had it */
TEST(a_bank_without_a_size_has_the_games_default)
{
    static const char TEXT[] =
        "{\"ships\":[{\"name\":\"Mod\",\"species_id\":1,\"hull_hp\":100,"
        "\"subsystems\":[{\"name\":\"Beam\",\"type\":\"phaser\",\"position\":[0,1,0],"
        "\"radius\":0.1,\"max_condition\":10,\"is_targetable\":true},"
        "{\"name\":\"Hull\",\"type\":\"hull\",\"position\":[0,0,0],\"radius\":1,"
        "\"max_condition\":100,\"is_targetable\":true}],"
        "\"serialization_list\":[{\"format\":\"powered\",\"name\":\"Impulse Engines\","
        "\"max_condition\":50,\"children\":[{\"name\":\"Pod\",\"max_condition\":50}]}]}],"
        "\"projectiles\":[]}";
    static bc_game_registry_t reg;
    const char *path = "build/test_hit_places_mod.json";
    FILE *f = fopen(path, "wb");
    ASSERT(f != NULL);
    fwrite(TEXT, 1, sizeof(TEXT) - 1, f);
    fclose(f);
    bool loaded = bc_registry_load(&reg, path);
    remove(path);
    ASSERT(loaded && reg.ship_count == 1);
    const bc_ship_class_t *cls = &reg.ships[0];
    ASSERT(bc_combat_bank_hit_radius(cls, 0) == BC_PHASER_HIT_RADIUS);
    ASSERT(cls->subsystems[0].damage_point.y == cls->subsystems[0].position.y);

    /* Nor does it say where its pod is: nothing hits that. */
    ASSERT_EQ_INT(cls->engine_count, 0);
    int hit[BC_MAX_SUBSYSTEMS];
    ASSERT_EQ_INT(bc_combat_find_hit_subsystems(cls, (bc_vec3_t){ 0, 0, 0 }, 100.0f, 1.0f,
                                                hit, BC_MAX_SUBSYSTEMS), 1);
}

/* A beam leaves a bank at the point of its arc that faces the target. The yardsticks
 * are a Sovereign's beams at a Vor'cha in the original's hit log (scene underfire):
 * dead ahead they met the rear shield on the centre line; once the Vor'cha had turned,
 * what bled through met the hull 0.435 to the side. From the arc's middle they met the
 * shield 0.13 to the side and the hull 0.48 and 0.39. (The shield point the original
 * logs for a turned ship is shifted by a fault of its own, so the hull's is asked.) */
TEST(a_beam_leaves_the_arc_where_it_faces_the_target)
{
    const bc_ship_class_t *vorcha = ship_named("Vorcha"), *sov = ship_named("Sovereign");
    static bc_ship_state_t shooter, target;
    static const struct { f32 ahead_x, ahead_y, met_x, met_y; bool open; } SEEN[] = {
        { 0.0f, 1.0f, 0.0f, -3.142f, false }, { 0.323f, 0.946f, 0.435f, -0.557f, true },
    };
    for (size_t k = 0; k < sizeof(SEEN) / sizeof(*SEEN); k++) {
        bc_ship_init(&shooter, sov, 0, bc_make_ship_id(0), 0, 0);
        bc_ship_init(&target, vorcha, 1, bc_make_ship_id(1), 1, 1);
        bc_ship_place(&shooter, 0.0f, -15.0f, 0.0f);
        target.fwd = (bc_vec3_t){ SEEN[k].ahead_x, SEEN[k].ahead_y, 0.0f };
        if (SEEN[k].open) memset(target.shield_hp, 0, sizeof(target.shield_hp));
        bc_vec3_t aim = bc_combat_ship_to_world(
            &target, vorcha->subsystems[bc_ship_hull_index(vorcha)].position);
        int banks = 0;
        for (int i = 0, bank = 0; i < sov->subsystem_count; i++) {
            if (strcmp(sov->subsystems[i].type, "phaser") != 0) continue;
            if (strcmp(sov->subsystems[i].name, "Dorsal Phaser 2") == 0 ||
                strcmp(sov->subsystems[i].name, "Dorsal Phaser 3") == 0) {
                bc_vec3_t from = bc_combat_beam_start(&shooter, sov, bank, aim), at;
                bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(aim, from));
                int facing;
                ASSERT(bc_combat_strike(&target, vorcha, from,
                                        bc_vec3_add(aim, bc_vec3_scale(way, 10.0f)),
                                        &facing, &at) ==
                       (SEEN[k].open ? BC_STRIKE_HULL : BC_STRIKE_SHIELD));
                printf("    met %.3f %.3f %.3f\n", at.x, at.y, at.z);
                ASSERT(fabsf(at.x - SEEN[k].met_x) < 0.02f);
                ASSERT(fabsf(at.y - SEEN[k].met_y) < 0.02f);
                banks++;
            }
            bank++;
        }
        ASSERT_EQ_INT(banks, 2);
    }
}

/* A Vor'cha's bolts from astern on a Sovereign, along a stretch of hull they almost
 * graze: the original's hit log has them 0.300 behind the middle of the ship, 0.030 to
 * each side. The lines are the server's own, from a flight of the scene. */
TEST(a_grazing_bolt_stops_where_the_originals_does)
{
    const bc_ship_class_t *cls = ship_named("Sovereign");
    ASSERT(cls != NULL);
    for (f32 side = -1.0f; side <= 1.0f; side += 2.0f) {
        bc_vec3_t from = { side * 0.072397f, -0.734560f, -0.011679f };
        bc_vec3_t to = { side * -0.066765f, 0.677422f, 0.010771f }, at;
        ASSERT(bc_hull_trace(cls, from, to, &at));
        ASSERT(fabsf(at.y + 0.300f) < 0.005f);
    }
}

/* A small measured hull: 3 cells of side 1 each way, the filled ones with their point
 * in the middle. */
static const bc_ship_class_t *small_hull(const int *cells, int n)
{
    static bc_ship_class_t cls;
    bc_hull_shape_t *h = &cls.hull;
    memset(h, 0, sizeof(*h));
    h->known = true;
    h->high = (bc_vec3_t){ 3.0f, 3.0f, 3.0f };
    h->cells[0] = h->cells[1] = h->cells[2] = 3;
    for (int i = 0; i < n; i++) {
        h->filled[cells[i] / 8] |= (u8)(1 << (cells[i] % 8));
        h->point[i] = 0x888;
    }
    h->points = n;
    return &cls;
}

/* The plane through a few cells goes on past them and past the end of a short shot.
 * Neither is the hull: the point stays by the cells and on the shot. */
TEST(a_measured_hulls_plane_is_not_followed_past_its_cells)
{
    static const int four[] = { 12, 13, 15, 16 };
    static const int flat[] = { 9, 10, 11, 12, 13, 14, 15, 16, 17 };
    bc_vec3_t at;
    /* It left the four cells at y = 1 and the plane met it at y = 0.49 */
    ASSERT(bc_hull_trace(small_hull(four, 4), (bc_vec3_t){ 0.5f, 1.5f, 1.1f },
                         (bc_vec3_t){ 0.5f, 0.1f, 1.7f }, &at));
    ASSERT(at.y > 0.99f);
    /* It ends at x = 1.2, short of the points it crosses at x = 2.36: not met by this step,
     * and met by the line that goes on */
    ASSERT(!bc_hull_trace(small_hull(flat, 9), (bc_vec3_t){ 0.2f, 1.5f, 1.1f },
                          (bc_vec3_t){ 1.2f, 1.5f, 1.3f }, &at));
    ASSERT(bc_hull_trace(small_hull(flat, 9), (bc_vec3_t){ 0.2f, 1.5f, 1.1f },
                         (bc_vec3_t){ 3.2f, 1.5f, 1.7f }, &at));
    ASSERT(fabsf(at.x - 2.356f) < 0.01f);
}

/* === Where the hull is === */

/* A hull like an egg, and the grid a survey would make of it: every cell that the
 * surface passes through. */
static void egg(bc_ship_class_t *cls, bc_vec3_t half)
{
    memset(cls, 0, sizeof(*cls));
    bc_hull_shape_t *h = &cls->hull;
    h->known = true;
    h->low = (bc_vec3_t){ -half.x, -half.y, -half.z };
    h->high = half;
    h->cells[0] = 48;
    h->cells[1] = 80;
    h->cells[2] = 96;
    for (int n = 0; n < 48 * 80 * 96; n++) {
        int at[3] = { n % 48, n / 48 % 80, n / 48 / 80 };
        f32 nearest = 0.0f, farthest = 0.0f;
        for (int i = 0; i < 3; i++) {
            f32 a = fabsf((f32)at[i] * 2.0f / (f32)h->cells[i] - 1.0f);
            f32 b = fabsf((f32)(at[i] + 1) * 2.0f / (f32)h->cells[i] - 1.0f);
            nearest += fminf(a, b) * fminf(a, b);
            farthest += fmaxf(a, b) * fmaxf(a, b);
        }
        if (nearest <= 1.0f && farthest >= 1.0f) h->filled[n / 8] |= (u8)(1 << (n % 8));
    }
}

static f32 part_of(f32 from, f32 to, unsigned *seed)
{
    *seed = *seed * 1103515245u + 12345u;
    return from + (to - from) * (f32)(*seed >> 16 & 0x7FFF) / 32767.0f;
}

/* A shot along a flat hull goes through many of its cells before it gets there. It used
 * to be stopped by the first of them, 0.06 to 0.08 too early on the average. */
TEST(shots_along_a_hull_meet_it_where_it_is)
{
    static const bc_vec3_t EGGS[] = { { 1.45f, 2.2f, 0.3f }, { 1.5f, 3.2f, 0.42f },
                                      { 0.6f, 2.5f, 0.25f }, { 1.0f, 1.0f, 1.0f } };
    static bc_ship_class_t cls;
    unsigned seed = 4;
    for (int e = 0; e < 4; e++) {
        bc_vec3_t half = EGGS[e];
        egg(&cls, half);
        f32 off = 0.0f;
        int shots = 0;
        for (int i = 0; i < 500; i++) {
            f32 x = part_of(-0.7f, 0.7f, &seed), z = part_of(-0.9f, 0.9f, &seed);
            if (x * x + z * z >= 0.98f) continue;
            bc_vec3_t from = { x * half.x, -12.0f, z * half.z }, to = from, at;
            to.y = 12.0f;
            ASSERT(bc_hull_trace(&cls, from, to, &at));
            off += fabsf(at.y + half.y * sqrtf(1.0f - x * x - z * z));
            shots++;
        }
        printf("    hull %.1f x %.1f x %.1f: %.3f off\n", half.x * 2, half.y * 2,
               half.z * 2, off / (f32)shots);
        ASSERT(off / (f32)shots < 0.035f);
    }
}

/* Lines from 15 units away, and how far along them the original's own hulls were met
 * (- for never): every seventh of 400 for each ship, measured on a running copy. */
TEST(lines_meet_the_hulls_where_the_original_says)
{
    FILE *f = fopen("tests/fixtures/hull_lines.txt", "r");
    ASSERT(f != NULL);
    int species, lines = 0, met = 0, wrong = 0, astray = 0;
    f32 near_hull = 0.0f;
    bc_vec3_t from, to;
    char part[16];
    while (fscanf(f, "%d %f %f %f %f %f %f %15s", &species, &from.x, &from.y, &from.z,
                  &to.x, &to.y, &to.z, part) == 8) {
        const bc_ship_class_t *cls = NULL;
        for (int i = 0; i < g_reg.ship_count; i++)
            if (g_reg.ships[i].species_id == species) cls = &g_reg.ships[i];
        ASSERT(cls != NULL);
        bc_vec3_t at;
        bool ours = bc_hull_trace(cls, from, to, &at), theirs = part[0] != '-';
        lines++;
        if (ours != theirs) wrong++;
        if (!ours || !theirs) continue;
        bc_vec3_t way = bc_vec3_sub(to, from);
        f32 off = bc_vec3_dist(at, bc_vec3_add(from, bc_vec3_scale(way, strtof(part, NULL))));
        met++;
        if (off > 0.2f) astray++;
        if (off <= 0.05f) near_hull += 1.0f;
    }
    fclose(f);
    printf("    %d lines: %d met by one only, %d of %d over 0.2 off, %.0f%% within 0.05\n",
           lines, wrong, astray, met, 100.0f * near_hull / (f32)met);
    ASSERT(lines > 800);
    ASSERT(wrong * 100 < lines * 1);
    ASSERT(astray * 100 < met * 2);
    ASSERT(near_hull * 100.0f > (f32)met * 88.0f);
}

/* The search for the nearest of a hull leaves out what cannot be nearer: it has to find
 * what looking at every cell finds, inside, beside and far from every ship. */
TEST(the_nearest_of_a_hull_is_what_every_cell_would_say)
{
    static const f32 far[] = { 0.3f, 1.0f, 4.0f };
    unsigned seed = 7;
    int looked = 0;
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        const bc_hull_shape_t *h = &cls->hull;
        if (!h->known) continue;
        const bc_hull_pose_t pose = { cls, { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        const f32 low[3] = { h->low.x, h->low.y, h->low.z };
        const f32 high[3] = { h->high.x, h->high.y, h->high.z };
        for (int n = 0; n < 12; n++) {
            f32 at[3];
            for (int a = 0; a < 3; a++) {
                seed = seed * 1103515245u + 12345u;
                f32 u = (f32)(seed >> 16 & 0x7fff) / 32767.0f;
                at[a] = (low[a] + high[a]) * 0.5f +
                        (u - 0.5f) * (high[a] - low[a]) * far[n % 3];
            }
            bc_vec3_t from = { at[0], at[1], at[2] }, near = { 0, 0, 0 }, got;
            f32 best = -1.0f;
            for (int cell = 0; cell < h->cells[0] * h->cells[1] * h->cells[2]; cell++) {
                if (!(h->filled[cell / 8] >> (cell % 8) & 1)) continue;
                const int in[3] = { cell % h->cells[0], cell / h->cells[0] % h->cells[1],
                                    cell / h->cells[0] / h->cells[1] };
                f32 p[3];
                for (int a = 0; a < 3; a++)
                    p[a] = low[a] + ((f32)in[a] + 0.5f) *
                                    ((high[a] - low[a]) / (f32)h->cells[a]);
                bc_vec3_t d = bc_vec3_sub((bc_vec3_t){ p[0], p[1], p[2] }, from);
                f32 off = bc_vec3_dot(d, d);
                if (best >= 0.0f && off >= best) continue;
                best = off;
                near = (bc_vec3_t){ p[0], p[1], p[2] };
            }
            f32 is = bc_hull_nearest(&pose, from, &got);
            ASSERT(fabsf(is - sqrtf(best)) < 1e-4f);
            ASSERT(bc_vec3_dist(got, near) < 1e-3f);
            looked++;
        }
    }
    ASSERT(looked >= 180);
}

/* Starbase 12 has the ships' grid, measured on the running original: on the 40 x 48 x 96 it
 * was first measured on, many of these lines met it units from where the original does. The
 * lines were put to the original's host: where each meets the station, or "-". */
TEST(the_starbase_is_met_where_the_original_says)
{
    const bc_ship_class_t *cls = NULL;
    for (int i = 0; i < g_reg.ship_count; i++)
        if (g_reg.ships[i].species_id == 30) cls = &g_reg.ships[i];
    ASSERT(cls != NULL);
    FILE *f = fopen("tests/fixtures/starbase_lines.txt", "r");
    ASSERT(f != NULL);
    bc_vec3_t from, to;
    char where[32];
    int lines = 0, met = 0, missed = 0, extra = 0, within = 0;
    while (fscanf(f, "%f %f %f %f %f %f %31s", &from.x, &from.y, &from.z, &to.x, &to.y, &to.z,
                  where) == 7) {
        bc_vec3_t at;
        bool ours = bc_hull_trace(cls, from, to, &at);
        lines++;
        if (where[0] == '-' && where[1] == '\0') { extra += ours; continue; }
        met++;
        if (!ours) { missed++; continue; }
        bc_vec3_t there = bc_vec3_add(from, bc_vec3_scale(bc_vec3_sub(to, from),
                                                          (f32)atof(where)));
        if (bc_vec3_dist(at, there) <= 1.0f) within++;
    }
    fclose(f);
    printf("    %d lines, the original meets %d: ours misses %d, meets %d more, %d within 1\n",
           lines, met, missed, extra, within);
    ASSERT_EQ_INT(400, lines);
    ASSERT(missed <= 2);
    /* Ours is a little larger: it met all 6 the original passed. */
    ASSERT(extra <= 8);
    ASSERT(within * 100 >= met * 75);     /* 307 of 394; 198 on the coarse grid */
}

/* The Shuttle's flat nose is at the very edge of its box: a survey that stopped there
 * left it out, and a level shot went through the ship and struck its stern. The
 * original meets these lines between 0.1162 and 0.1166. */
TEST(a_level_shot_meets_the_shuttles_nose)
{
    const bc_ship_class_t *cls = NULL;
    for (int i = 0; i < g_reg.ship_count; i++)
        if (g_reg.ships[i].species_id == 15) cls = &g_reg.ships[i];
    ASSERT(cls != NULL);
    for (int i = -2; i <= 2; i++) {
        bc_vec3_t from = { 0.005f, 25.0f, 0.001f * (f32)i };
        bc_vec3_t to = { 0.005f, -10.0f, 0.001f * (f32)i }, at;
        ASSERT(bc_hull_trace(cls, from, to, &at));
        ASSERT(at.y > 0.113f && at.y < 0.119f);
    }
}

/* === Systems outside the hull === */

TEST(a_system_outside_the_hull_is_hurt_on_it)
{
    static bc_ship_class_t cls;
    egg(&cls, (bc_vec3_t){ 1.0f, 2.0f, 0.5f });
    static const bc_vec3_t PLACES[] = { { 0.0f, 3.0f, 0.0f }, { 0.0f, 0.3f, 0.2f },
                                        { 0.0f, 0.0f, -0.6f }, { 1.5f, 0.0f, 0.0f } };
    cls.subsystem_count = 4;
    for (int i = 0; i < 4; i++) {
        cls.subsystems[i].position = PLACES[i];
        cls.subsystems[i].is_targetable = true;
    }
    bc_hull_place_systems(&cls);
    /* On the surface, and 0.05 on toward the middle */
    ASSERT(fabsf(cls.subsystems[0].damage_point.y - 1.95f) < 0.03f);
    ASSERT(fabsf(cls.subsystems[2].damage_point.z + 0.45f) < 0.03f);
    ASSERT(fabsf(cls.subsystems[3].damage_point.x - 0.95f) < 0.03f);
    /* One within stays where it is. */
    ASSERT(bc_vec3_dist(cls.subsystems[1].damage_point, PLACES[1]) == 0.0f);

    /* Holes in the survey let nothing out: one cell in fifty is missing. */
    for (int n = 0; n < 48 * 80 * 96; n += 50)
        cls.hull.filled[n / 8] &= (u8)~(1 << (n % 8));
    bc_hull_place_systems(&cls);
    ASSERT(bc_vec3_dist(cls.subsystems[1].damage_point, PLACES[1]) == 0.0f);
    ASSERT(fabsf(cls.subsystems[0].damage_point.y - 1.95f) < 0.05f);
}

TEST(stock_systems_are_on_or_in_their_hulls)
{
    int moved = 0;
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
            if (!ss) continue;
            f32 by = bc_vec3_dist(ss->position, ss->damage_point);
            if (by > 1e-3f) {
                moved++;
                printf("    %s %s by %.2f\n", cls->name, ss->name, by);
                /* always toward the middle, but on the starbase: the original hurts
                 * a ventral bank there further out than its place */
                ASSERT((cls->species_id == 30 && strncmp(ss->name, "Ventral", 7) == 0) ||
                       bc_vec3_len(ss->damage_point) < bc_vec3_len(ss->position) + 0.05f ||
                       by > bc_vec3_len(ss->position));
            }
            /* What every ship has within it, but a Bird of Prey's hull and warp core:
             * the original has them outside, behind the neck */
            if (cls->species_id == 6) continue;
            if (strcmp(ss->type, "power") == 0 || strcmp(ss->type, "hull") == 0 ||
                strcmp(ss->type, "shield") == 0)
                if (strcmp(ss->name, "Bridge") != 0) ASSERT(by < 1e-3f);
        }
    }
    ASSERT(moved > 0);

    /* Both halves of a ship are hurt at the same places. */
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        for (int i = 0; i < cls->subsystem_count; i++)
            for (int j = 0; j < i; j++) {
                const bc_subsystem_def_t *a = &cls->subsystems[i], *b = &cls->subsystems[j];
                bc_vec3_t place = { -b->position.x, b->position.y, b->position.z };
                bc_vec3_t point = { -b->damage_point.x, b->damage_point.y, b->damage_point.z };
                if (a->is_targetable && b->is_targetable &&
                    bc_vec3_dist(a->position, place) < 1e-4f)
                    ASSERT(bc_vec3_dist(a->damage_point, point) < 0.25f);
            }
    }

    /* The Sovereign's first aft tractor lies above and behind its saucer. The original
     * hurts it at 0, -0.016, -0.0055. */
    const bc_ship_class_t *sovereign = ship_named("Sovereign");
    const bc_subsystem_def_t *tractor =
        bc_ship_own_part(sovereign, slot_named(sovereign, "Aft Tractor 1"));
    ASSERT(bc_vec3_dist(tractor->damage_point,
                        (bc_vec3_t){ 0.0f, -0.016f, -0.0055f }) < 1e-3f);

    /* A tube outside the hull fires from it, too. */
    const bc_ship_class_t *akira = ship_named("Akira");
    int tube = slot_named(akira, "Forward Torp 1");
    ASSERT(bc_vec3_dist(akira->subsystems[tube].damage_point,
                        akira->subsystems[tube].position) > 0.0f);
    static bc_ship_state_t ship;
    bc_ship_init(&ship, akira, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_assign_subsystem_ids(&ship, akira);
    bc_vec3_t from;
    f32 speed;
    bc_combat_torpedo_launch(&ship, akira, ship.subsys_obj_id[tube], 19.0f, &from, &speed);
    ASSERT(bc_vec3_dist(from, akira->subsystems[tube].damage_point) < 1e-4f);
}

/* === Weapon groups, pods and nacelles === */

TEST(weapon_groups_are_never_hit)            /* those of stock ships */
{
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        static bc_ship_state_t ship;
        bc_ship_init(&ship, cls, s, bc_make_ship_id(0), 0, 0);
        bc_combat_apply_damage_local(&ship, cls, 10.0f, 50.0f, (bc_vec3_t){ 0, 0, 0 },
                                     false, 1.0f);
        memset(ship.shield_hp, 0, sizeof(ship.shield_hp));
        bc_combat_apply_damage_local(&ship, cls, 10.0f, 50.0f, (bc_vec3_t){ 0, 0, 0 },
                                     false, 1.0f);
        for (int i = cls->subsystem_count; i < BC_MAX_SUBSYSTEMS; i++) {
            f32 max = 0.0f;
            if (!bc_ship_part(cls, i, &max)) continue;
            f32 lost = max - ship.subsystem_hp[i];
            ASSERT(fabsf(lost - (bc_ship_own_part(cls, i) ? 10.0f : 0.0f)) < 0.01f);
        }
    }
}

/* A made-up ship with a group of beams and a tow; `place` is what the data says of where
 * the groups are. */
static const bc_ship_class_t *ship_with_groups(const char *place)
{
    static bc_game_registry_t reg;
    const char *path = "test_hit_places_groups.json";
    FILE *f = fopen(path, "w");
    if (!f) return NULL;
    fprintf(f, "{\"ships\":[{\"name\":\"Heron\",\"species_id\":1,\"hull_hp\":9000,\"max_repair_points\":10,"
            "\"num_repair_teams\":2,\"damage_radius_multiplier\":1,\"subsystems\":["
            "{\"name\":\"Hull\",\"type\":\"hull\",\"max_condition\":9000,\"is_critical\":true},"
            "{\"name\":\"Beam\",\"type\":\"phaser\",\"max_condition\":100,\"position\":[0,9,0],"
            "\"radius\":0.1,\"is_targetable\":true,\"disabled_pct\":0.75,\"max_charge\":5,"
            "\"recharge_rate\":1},"
            "{\"name\":\"Tow Beam\",\"type\":\"tractor_beam\",\"max_condition\":100,"
            "\"position\":[0,-9,0],\"radius\":0.1,\"is_targetable\":true,\"disabled_pct\":0.75}],"
            "\"serialization_list\":[{\"format\":\"base\",\"name\":\"Hull\",\"max_condition\":9000},"
            "{\"format\":\"powered\",\"name\":\"Beams\",\"max_condition\":200%s,"
            "\"children\":[{\"name\":\"Beam\",\"max_condition\":100}]},"
            "{\"format\":\"powered\",\"name\":\"Tow\",\"max_condition\":200%s,"
            "\"children\":[{\"name\":\"Tow Beam\",\"max_condition\":100}]}]}]}", place, place);
    fclose(f);
    bool loaded = bc_registry_load(&reg, path);
    remove(path);
    return loaded ? &reg.ships[0] : NULL;
}

/* In some mods a weapon group has a place and can be hit there, as the original does it. */
TEST(a_mods_weapon_group_is_hit_at_its_place)
{
    static bc_ship_state_t ship;
    const bc_vec3_t middle = { 0, 0, 0 };
    enum { BEAMS = 3, TOW = 4 };

    /* Without a place nothing hits it, and it is whatever its first weapon is. */
    const bc_ship_class_t *cls = ship_with_groups("");
    ASSERT(cls != NULL);
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    bc_combat_apply_damage_local(&ship, cls, 60.0f, 0.2f, middle, false, 1.0f);
    ASSERT(bc_ship_own_part(cls, BEAMS) == NULL && bc_ship_own_part(cls, TOW) == NULL);
    ASSERT(ship.subsystem_hp[BEAMS] == 200.0f && ship.subsystem_hp[TOW] == 200.0f);
    ship.subsystem_hp[TOW] = 140.0f;            /* 70 %, and its beam works from 75 % */
    ASSERT(!bc_tractor_works(&ship, cls));

    /* Nor one that cannot be targeted, or that has no size. */
    static const char *const NOT_HIT[] = {
        ",\"position\":[0,0,0],\"radius\":0.25,\"disabled_pct\":0.5,\"is_targetable\":false",
        ",\"position\":[0,0,0],\"radius\":0,\"disabled_pct\":0.5,\"is_targetable\":true" };
    for (int i = 0; i < 2; i++) {
        cls = ship_with_groups(NOT_HIT[i]);
        ASSERT(cls != NULL);
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        bc_combat_apply_damage_local(&ship, cls, 60.0f, 0.2f, middle, false, 1.0f);
        ASSERT(ship.subsystem_hp[BEAMS] == 200.0f && ship.subsystem_hp[TOW] == 200.0f);
    }

    cls = ship_with_groups(",\"position\":[0,0,0],\"radius\":0.25,\"disabled_pct\":0.5,"
                           "\"is_targetable\":true,\"repair_complexity\":2");
    ASSERT(cls != NULL);
    const bc_subsystem_def_t *group = bc_ship_own_part(cls, TOW);
    ASSERT(group && strcmp(group->name, "Tow") == 0 && strcmp(group->type, "tractor_beam") == 0);
    ASSERT(strcmp(bc_ship_own_part(cls, BEAMS)->type, "phaser") == 0);
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ship.phaser_charge[0] = 0.0f;

    /* Each takes the whole hit; the weapons, far off, take none. It works to its own half. */
    bc_combat_apply_damage_local(&ship, cls, 60.0f, 0.2f, middle, false, 1.0f);
    ASSERT(ship.subsystem_hp[BEAMS] == 140.0f && ship.subsystem_hp[TOW] == 140.0f);
    ASSERT(ship.subsystem_hp[1] == 100.0f && ship.subsystem_hp[2] == 100.0f);
    ASSERT(bc_tractor_works(&ship, cls) && !bc_ship_part_disabled(&ship, cls, BEAMS));
    bc_combat_charge_tick(&ship, cls, 1.0f, 1.0f);
    const f32 charge = ship.phaser_charge[0];
    ASSERT(charge > 0.0f);

    /* Below its half it is out, and its weapons with it, though nothing hit them. */
    bc_combat_apply_damage_local(&ship, cls, 60.0f, 0.2f, middle, false, 1.0f);
    ASSERT(ship.subsystem_hp[TOW] == 80.0f && bc_ship_part_disabled(&ship, cls, BEAMS));
    ASSERT(!bc_tractor_works(&ship, cls));
    ASSERT(bc_combat_weapon_disabled(&ship, cls, 1) && !bc_combat_can_fire_phaser(&ship, cls, 0));
    bc_combat_charge_tick(&ship, cls, 1.0f, 1.0f);
    ASSERT(ship.phaser_charge[0] == charge);

    /* Players are told of it, and it is repaired at the pace of its own complexity. */
    u8 health[64];
    ASSERT(bc_ship_build_spawn_health(&ship, cls, health, sizeof(health)) > 0);
    ASSERT(bc_repair_add(&ship, TOW));
    ship.repair_queue[0] = TOW;
    ship.repair_count = 1;
    const f32 before = ship.subsystem_hp[TOW];
    bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[TOW] > before);

    /* It goes with the ship, like any weapon group. */
    bc_combat_apply_damage_local(&ship, cls, 1e6f, 0.1f, (bc_vec3_t){ 5, 0, 0 }, false, 1.0f);
    ASSERT(!ship.alive && ship.subsystem_hp[BEAMS] == 0.0f && ship.subsystem_hp[TOW] == 0.0f);
    ASSERT(ship.subsystem_hp[1] == 100.0f);
}

TEST(pods_and_nacelles_are_hit_at_their_place)
{
    const bc_ship_class_t *cls = ship_named("Sovereign");
    static bc_ship_state_t ship;
    int port = slot_named(cls, "Port Warp"), star = slot_named(cls, "Star Warp");
    ASSERT(port >= cls->subsystem_count && star >= cls->subsystem_count);

    /* From above onto the port nacelle */
    bc_shot_t shot = { { -0.88f, -2.3f, 10.0f }, { -0.88f, -2.3f, -10.0f },
                       1000.0f, 0.15f, false, false };
    bc_hits_t hits;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    memset(ship.shield_hp, 0, sizeof(ship.shield_hp));
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(ship.subsystem_hp[port] == 3500.0f);
    ASSERT(ship.subsystem_hp[star] == 4500.0f);

    /* It is repaired like any other system... */
    ASSERT(bc_repair_add(&ship, (u8)port));
    bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[port] > 3500.0f);

    /* ...and stays when the ship is lost, unlike the weapon groups. */
    bc_combat_apply_collision(&ship, cls, 1e6f, &(bc_vec3_t){ 0, 1000, 0 }, 1);
    ASSERT(!ship.alive);
    ASSERT(ship.subsystem_hp[port] > 3500.0f && ship.subsystem_hp[star] == 4500.0f);

    /* Every engine that a client lists has a place. */
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *any = &g_reg.ships[s];
        for (int e = 0; e < any->ser_list.count; e++) {
            const bc_ss_entry_t *entry = &any->ser_list.entries[e];
            for (int c = 0; c < entry->child_count; c++) {
                const bc_subsystem_def_t *ss =
                    bc_ship_own_part(any, entry->child_hp_index[c]);
                ASSERT(ss && ss->radius > 0.0f);
                if (entry->child_hp_index[c] >= any->subsystem_count)
                    ASSERT(ss->is_targetable && bc_vec3_len(ss->position) > 0.0f);
            }
        }
    }
}

/* A hurt nacelle goes on the repair list, is repaired with the pace its complexity
 * allows, and what clients are told of it follows. */
TEST(a_hurt_nacelle_is_repaired_and_told)
{
    static const struct { const char *ship; f32 nacelle, pod; } HEALTH[] = {
        { "Sovereign", 4500.0f, 3000.0f }, { "Galaxy", 5000.0f, 2600.0f },
        { "Akira", 4000.0f, 2000.0f }, { "Vorcha", 5000.0f, 3000.0f },
        { "KessokHeavy", 7000.0f, 5000.0f }, { "Warbird", 4000.0f, 2200.0f },
    };
    for (size_t i = 0; i < sizeof(HEALTH) / sizeof(*HEALTH); i++) {
        const bc_ship_class_t *cls = ship_named(HEALTH[i].ship);
        int slot = slot_named(cls, "Port Warp"), pod = slot_named(cls, "Port Impulse");
        f32 max = 0.0f;
        ASSERT(slot >= 0 && pod >= 0);
        ASSERT(bc_ship_part(cls, pod, &max) != NULL && max == HEALTH[i].pod);
        const bc_subsystem_def_t *part = bc_ship_part(cls, slot, &max);
        ASSERT(part != NULL && max == HEALTH[i].nacelle);
        ASSERT(part->repair_complexity == 3.0f);

        int entry = -1;
        for (int e = 0; e < cls->ser_list.count; e++)
            if (cls->ser_list.entries[e].child_count > 0 &&
                cls->ser_list.entries[e].child_hp_index[0] == slot) entry = e;
        ASSERT(entry >= 0);

        static bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        ASSERT(ship.subsystem_hp[slot] == max);
        ship.subsystem_hp[slot] = max * 0.5f;
        bc_repair_auto_queue(&ship, cls);
        ASSERT_EQ_INT(ship.repair_count, 1);
        ASSERT_EQ_INT(ship.repair_queue[0], slot);

        int told[2];
        for (int after = 0; after < 2; after++) {
            u8 buf[128], next = 0;
            int len = bc_ship_build_health_update(&ship, cls, 1.0f, (u8)entry, &next, true,
                                                  buf, (int)sizeof(buf));
            /* The place in the list, the group's health, then the children's */
            ASSERT(len > 13);
            ASSERT_EQ_INT(buf[10], entry);
            told[after] = buf[12];
            if (after) break;
            f32 was = ship.subsystem_hp[slot];
            bc_repair_tick(&ship, cls, 60.0f, NULL, 0, NULL);
            f32 gain = fminf(cls->max_repair_points * 60.0f / 3.0f, max - was);
            ASSERT(fabsf(ship.subsystem_hp[slot] - was - gain) < 0.1f);
        }
        ASSERT(told[0] >= 126 && told[0] <= 128);
        ASSERT(told[1] > told[0]);
    }
}

/* === A fight that was recorded === */

typedef struct {
    f32 core, hull, tractor, tubes, gone_at;
    bool others_whole;
} outcome_t;

static f32 percent(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int slot)
{
    f32 max = 1.0f;
    bc_ship_part(cls, slot, &max);
    return ship->subsystem_hp[slot] / max * 100.0f;
}

static void hit(bc_ship_state_t *target, const bc_ship_class_t *cls, const bc_shot_t *shot)
{
    f32 before[BC_MAX_SUBSYSTEMS];
    bc_hits_t hits;
    memcpy(before, target->subsystem_hp, sizeof(before));
    bc_combat_apply_shot(target, cls, shot, &hits);
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        if (target->subsystem_hp[i] < before[i] && target->subsystem_hp[i] > 0.0f)
            bc_repair_add(target, (u8)i);
}

/* A Vor'cha 15 behind a Sovereign holds its beam on the middle of it, with two
 * cannons and a torpedo now and then, as in the lab's fight for the teams: the times
 * are of one of its runs, up to the torpedo that ended it. */
static outcome_t fight(void)
{
    static const f32 PULSES[] = {       /* a hit by each cannon */
        37.95f, 38.95f, 39.94f, 40.92f, 43.38f, 46.34f, 49.2f, 52.61f, 55.58f,
        58.55f, 61.45f, 64.48f, 67.7f };
    static const f32 TORPEDOES[] = { 38.45f, 39.11f };
    const bc_ship_class_t *vorcha = ship_named("Vorcha"), *cls = ship_named("Sovereign");
    static bc_ship_state_t shooter, target;
    bc_ship_init(&shooter, vorcha, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&target, cls, 1, bc_make_ship_id(1), 1, 1);
    bc_ship_shuffle_clocks(&shooter);
    bc_ship_place(&target, 0.0f, 15.0f, 0.0f);

    int bank = 0;
    for (int i = 0, n = 0; i < vorcha->subsystem_count; i++) {
        bool beam = strcmp(vorcha->subsystems[i].type, "phaser") == 0;
        if (beam) bank = n;
        if (beam || strcmp(vorcha->subsystems[i].type, "pulse_weapon") == 0) n++;
    }
    const bc_projectile_def_t *torpedo = bc_registry_get_torpedo(&g_reg, vorcha, 0);

    const f32 dt = 1.0f / 30.0f;
    outcome_t out = { 0 };
    f32 charge = 0.0f;
    size_t pulse = 0, torp = 0;
    int tractor = slot_named(cls, "Aft Tractor 1");
    for (f32 t = 29.72f; t < 69.0f; t += dt) {
        f32 hits[BC_MAX_PHASER_BANKS] = { 0 };
        shooter.phaser_aim = t < 36.0f ? cls->subsystems[bc_ship_hull_index(cls)].position
                                       : (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        if (t < 35.7f || t >= 37.69f)
            bc_combat_phaser_hold_tick(&shooter, vorcha, &target, dt, hits);
        else
            bc_combat_phaser_release(&shooter, vorcha, &target, hits);
        for (charge += dt; charge >= 0.33f; charge -= 0.33f)
            bc_combat_charge_tick(&shooter, vorcha, 1.0f, 0.33f);
        if (hits[bank] > 0.0f) {
            bc_vec3_t at = bc_combat_ship_to_world(&target, shooter.phaser_aim);
            bc_shot_t beam = { bc_combat_beam_start(&shooter, vorcha, bank, at), at,
                               hits[bank], bc_combat_bank_hit_radius(vorcha, bank),
                               false, false };
            bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(beam.to, beam.from));
            beam.to = bc_vec3_add(beam.to, bc_vec3_scale(way, 10.0f));
            hit(&target, cls, &beam);
        }
        if (pulse < sizeof(PULSES) / sizeof(*PULSES) && t >= PULSES[pulse]) {
            pulse++;
            for (int i = 0; i < vorcha->subsystem_count; i++) {
                const bc_subsystem_def_t *gun = &vorcha->subsystems[i];
                if (strcmp(gun->type, "pulse_weapon") != 0) continue;
                const bc_projectile_def_t *kind =
                    bc_registry_find_projectile(&g_reg, gun->projectile);
                bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(target.pos,
                                                              gun->damage_point));
                bc_shot_t shot = { gun->damage_point,
                                   bc_vec3_add(target.pos, bc_vec3_scale(way, 10.0f)),
                                   kind->damage * BC_PULSE_DAMAGE,
                                   kind->damage_radius_factor, true, false };
                hit(&target, cls, &shot);
            }
        }
        if (torp < 2 && t >= TORPEDOES[torp]) {
            torp++;
            bc_vec3_t from = vorcha->subsystems[slot_named(vorcha, "Fwd Torpedo 1")]
                                 .damage_point;
            bc_shot_t shot = { from, { 0.0f, 25.0f, 0.0f }, torpedo->damage,
                               torpedo->damage_radius_factor, true, false };
            hit(&target, cls, &shot);
        }
        bc_combat_shield_tick(&target, cls, 1.0f, dt);
        bc_repair_tick(&target, cls, dt, NULL, 0, NULL);
        if (out.gone_at == 0.0f && target.subsystem_hp[tractor] <= 0.0f) out.gone_at = t;
    }
    int core = slot_named(cls, "Warp Core"), hull = bc_ship_hull_index(cls);
    out.core = percent(&target, cls, core);
    out.hull = percent(&target, cls, hull);
    out.tractor = percent(&target, cls, tractor);
    out.tubes = fminf(percent(&target, cls, slot_named(cls, "Aft Torpedo 1")),
                      percent(&target, cls, slot_named(cls, "Aft Torpedo 2")));
    out.others_whole = true;
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max;
        if (i == core || i == hull || i == tractor || !bc_ship_part(cls, i, &max)) continue;
        if (target.subsystem_hp[i] < max) {
            out.others_whole = false;
            const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
            printf("    %s %.1f\n", ss ? ss->name : "?", percent(&target, cls, i));
        }
    }
    return out;
}

TEST(a_sovereign_loses_what_it_lost_on_a_stock_server)
{
    f32 low = 100.0f, high = 0.0f;
    srand(1);
    for (int run = 0; run < 9; run++) {
        outcome_t o = fight();
        printf("    core %.1f hull %.1f tractor %.1f (gone %.1f s) aft tubes %.1f\n",
               o.core, o.hull, o.tractor, o.gone_at, o.tubes);
        /* It goes in the last second, by chance: of 2000 such fights 154 ended just
         * before that, with at most 3.6 percent of it left. */
        ASSERT(o.tractor < 5.0f);
        ASSERT(o.tubes == 100.0f);
        ASSERT(o.others_whole);
        low = fminf(low, o.core);
        high = fmaxf(high, o.core);
    }
    /* Never twice the same */
    ASSERT(high - low > 0.5f);
}

/* The same two ships, the shields switched off, and the beam held for 5 seconds on the
 * middle of the hull, which lies lower. Six times over a stock server took 921 to 974
 * points off the hull, both nacelles (4500) and the second aft tractor (1500), and
 * nothing off anything else. */
TEST(a_beam_from_astern_hurts_both_nacelles)
{
    const bc_ship_class_t *vorcha = ship_named("Vorcha"), *cls = ship_named("Sovereign");
    static bc_ship_state_t shooter, target;
    int hull = bc_ship_hull_index(cls);
    srand(2);
    for (int run = 0; run < 6; run++) {
        bc_ship_init(&shooter, vorcha, 0, bc_make_ship_id(0), 0, 0);
        bc_ship_init(&target, cls, 1, bc_make_ship_id(1), 1, 1);
        bc_ship_shuffle_clocks(&shooter);
        bc_ship_place(&target, 0.0f, 15.0f, 0.0f);
        memset(target.shield_hp, 0, sizeof(target.shield_hp));
        shooter.phaser_aim = cls->subsystems[hull].position;
        f32 hits[BC_MAX_PHASER_BANKS];
        for (int step = 0; step <= 150; step++) {
            if (step < 150)
                bc_combat_phaser_hold_tick(&shooter, vorcha, &target, 1.0f / 30.0f, hits);
            else
                bc_combat_phaser_release(&shooter, vorcha, &target, hits);
            for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) {
                if (hits[bank] <= 0.0f) continue;
                bc_vec3_t aim = bc_combat_ship_to_world(&target, shooter.phaser_aim);
                bc_vec3_t from = bc_combat_beam_start(&shooter, vorcha, bank, aim);
                bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(aim, from));
                bc_shot_t shot = { from, bc_vec3_add(aim, bc_vec3_scale(way, 10.0f)),
                                   hits[bank], bc_combat_bank_hit_radius(vorcha, bank),
                                   false, false };
                bc_hits_t done;
                bc_combat_apply_shot(&target, cls, &shot, &done);
            }
        }
        f32 lost = cls->hull_hp - target.hull_hp;
        printf("    %.0f points, nacelles %.1f\n", lost,
               percent(&target, cls, slot_named(cls, "Port Warp")));
        ASSERT(lost > 900.0f && lost < 1000.0f);
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            f32 max;
            const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
            if (!bc_ship_part(cls, i, &max)) continue;
            bool hurt = i == hull || (ss && (strcmp(ss->name, "Port Warp") == 0 ||
                                             strcmp(ss->name, "Star Warp") == 0 ||
                                             strcmp(ss->name, "Aft Tractor 2") == 0));
            ASSERT(fabsf(max - target.subsystem_hp[i] - (hurt ? lost : 0.0f)) < 0.1f);
        }
    }
}

/* === The data's two forms of a hull === */

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

static void folder(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

/* A grid of 8 by 4 by 2, so 32 cells a layer */
/* The files every ship of a set of data has, with nothing in them. */
static void ship_without_systems(int i)
{
    static const struct { const char *file, *text; } EMPTY[] = {
        { "subsystems", "[]" }, { "serialization", "[]" }, { "power", "{}" },
    };
    char path[128];
    for (int k = 0; k < 3; k++) {
        snprintf(path, sizeof(path), "build/hulls/ships/h%d/%s.json", i, EMPTY[k].file);
        put(path, EMPTY[k].text);
    }
}

TEST(a_hull_loads_packed_as_from_digits_and_a_broken_one_is_refused)
{
    static const struct { const char *cells, *key, *layers; bool loads; } HULLS[] = {
        { "8,4,2", "filled", "\"0f000001\",\"00000000\"", true },
        { "8,4,2", "runs",   "\"BAQXAQ\",\"IA\"",         true },
        { "8,4,2", "runs",   "\"BAQXAQ\",\"IQ\"",         false },  /* a run too long */
        { "8,4,2", "runs",   "\"BAQXAQ\",\"Hw\"",         false },  /* short of a layer */
        { "8,4,2", "runs",   "\"BAQXAQ\",\"gA\"",         false },  /* a length cut off */
        { "8,4,2", "runs",   "\"BAQXAQ\",\"!!\"",         false },
        { "8,4,2", "runs",   "\"BAQXAQ\",\"/////////w\"", false },  /* past a number */
        { "2000000,2000000,2", "runs", "\"IA\",\"IA\"",   false },
        { "8,4,2", "filled", "\"00000000\",\"00000000\"", false },  /* nothing in it */
    };
    enum { HULL_COUNT = (int)(sizeof(HULLS) / sizeof(HULLS[0])) };
    folder("build");
    folder("build/hulls");
    folder("build/hulls/ships");
    /* The second ship's blast is one; the rest are none a ship could have. */
    static const char *const BLASTS[HULL_COUNT] = { "",
        ",\"blast_damage\":70.5,\"blast_reach\":30", ",\"blast_damage\":1e999,\"blast_reach\":30",
        ",\"blast_damage\":70,\"blast_reach\":1e999", ",\"blast_damage\":-1,\"blast_reach\":30",
        ",\"blast_damage\":\"70\",\"blast_reach\":30", ",\"blast_damage\":70" };
    char path[128], text[512], names[256] = "";
    for (int i = 0; i < HULL_COUNT; i++) {
        snprintf(names + strlen(names), sizeof(names) - strlen(names), "%s\"h%d\"",
                 i ? "," : "", i);
        snprintf(path, sizeof(path), "build/hulls/ships/h%d", i);
        folder(path);
        snprintf(path, sizeof(path), "build/hulls/ships/h%d/ship.json", i);
        snprintf(text, sizeof(text), "{\"name\":\"h%d\",\"species_id\":%d%s}", i, i + 1,
                 BLASTS[i] ? BLASTS[i] : "");
        put(path, text);
        ship_without_systems(i);
        snprintf(path, sizeof(path), "build/hulls/ships/h%d/hull.json", i);
        snprintf(text, sizeof(text), "{\"low\":[-1,-2,-1],\"high\":[1,2,1],"
                 "\"cells\":[%s],\"%s\":[%s]}", HULLS[i].cells, HULLS[i].key,
                 HULLS[i].layers);
        put(path, text);
    }
    snprintf(text, sizeof(text), "{\"ships\":[%s]}", names);
    put("build/hulls/manifest.json", text);

    /* A tube that says no direction, or none to speak of, points over the bow; a cannon stays. */
    put("build/hulls/ships/h0/subsystems.json",
        "[{\"name\":\"A\",\"type\":\"torpedo_tube\"},{\"name\":\"B\",\"type\":\"torpedo_tube\",\"direction\":[0,0,0]},"
        "{\"name\":\"C\",\"type\":\"torpedo_tube\",\"direction\":[0,-1,0]},{\"name\":\"D\",\"type\":\"pulse_weapon\"}]");

    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "build/hulls"));
    ASSERT_EQ_INT(reg.ship_count, HULL_COUNT);
    static const f32 AHEAD[] = { 1.0f, 1.0f, -1.0f, 0.0f };
    ASSERT_EQ_INT(4, reg.ships[0].subsystem_count);
    for (int i = 0; i < 4; i++) {
        const bc_vec3_t out = reg.ships[0].subsystems[i].direction;
        ASSERT(out.x == 0.0f && out.y == AHEAD[i] && out.z == 0.0f);
    }
    for (int i = 0; i < HULL_COUNT; i++)
        ASSERT_EQ_INT(reg.ships[i].hull.known, HULLS[i].loads);
    ASSERT(memcmp(reg.ships[0].hull.filled, reg.ships[1].hull.filled, 8) == 0);
    ASSERT(HULL_COUNT >= 7);
    for (int i = 0; i < HULL_COUNT; i++) ASSERT(reg.ships[i].blast_known == (i == 1));
    ASSERT(reg.ships[1].blast_damage == 70.5f && reg.ships[1].blast_reach == 30.0f);
    ASSERT_EQ_INT(reg.ships[1].hull.filled[0], 0xF0);
    ASSERT_EQ_INT(reg.ships[1].hull.filled[3], 0x80);
}

/* A file that cannot be used fails the load, and so does one that is not there. */
TEST(a_data_file_that_cannot_be_read_fails_the_load)
{
    folder("build");
    folder("build/unread");
    folder("build/unread/ships");
    folder("build/unread/ships/a");
    put("build/unread/manifest.json", "{\"ships\":[\"a\"]}");
    put("build/unread/ships/a/ship.json", "{\"name\":\"a\",\"species_id\":1}");
    static bc_game_registry_t reg;
    put("build/unread/ships/a/subsystems.json", "[]");
    put("build/unread/ships/a/power.json", "{}");
    put("build/unread/ships/a/serialization.json", "[]");
    ASSERT(bc_registry_load_dir(&reg, "build/unread"));
    put("build/unread/ships/a/serialization.json", "[{\"part\":");
    ASSERT(!bc_registry_load_dir(&reg, "build/unread"));
    put("build/unread/ships/a/serialization.json", "");
    ASSERT(!bc_registry_load_dir(&reg, "build/unread"));
    remove("build/unread/ships/a/serialization.json");
    ASSERT(!bc_registry_load_dir(&reg, "build/unread"));
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(a_beam_leaves_the_arc_where_it_faces_the_target);
    RUN(a_grazing_bolt_stops_where_the_originals_does);
    RUN(a_measured_hulls_plane_is_not_followed_past_its_cells);
    RUN(every_bank_has_its_ships_beam_size);
    RUN(a_bank_without_a_size_has_the_games_default);
    RUN(shots_along_a_hull_meet_it_where_it_is);
    RUN(lines_meet_the_hulls_where_the_original_says);
    RUN(the_nearest_of_a_hull_is_what_every_cell_would_say);
    RUN(the_starbase_is_met_where_the_original_says);
    RUN(a_level_shot_meets_the_shuttles_nose);
    RUN(a_system_outside_the_hull_is_hurt_on_it);
    RUN(stock_systems_are_on_or_in_their_hulls);
    RUN(weapon_groups_are_never_hit);
    RUN(a_mods_weapon_group_is_hit_at_its_place);
    RUN(pods_and_nacelles_are_hit_at_their_place);
    RUN(a_hurt_nacelle_is_repaired_and_told);
    RUN(a_sovereign_loses_what_it_lost_on_a_stock_server);
    RUN(a_beam_from_astern_hurts_both_nacelles);
    RUN(a_hull_loads_packed_as_from_digits_and_a_broken_one_is_refused);
    RUN(a_data_file_that_cannot_be_read_fails_the_load);
TEST_MAIN_END()
