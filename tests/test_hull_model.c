/* The hull of a modded ship as triangles (hull_model.h): where shots meet it, that the tree
 * over them finds what looking at each finds, and that a file made to do harm does none. */

#include "test_util.h"
#include "openbc/hull.h"
#include "openbc/hull_model.h"
#include "openbc/ship_data.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#   include <direct.h>
#else
#   include <sys/stat.h>
#endif

#define HEAD 16

static const bc_vec3_t LOW = { -1.0f, -2.0f, -0.5f }, HIGH = { 1.0f, 2.0f, 0.5f };

static void put_number(u8 *at, u32 v)
{
    for (int i = 0; i < 4; i++) at[i] = (u8)(v >> (8 * i));
}

static void put_float(u8 *at, f32 v)
{
    u32 bits;
    memcpy(&bits, &v, sizeof(bits));
    put_number(at, bits);
}

/* A file of these points and triangles; the caller frees it. */
static u8 *written(const f32 (*point)[3], u32 points, const u32 (*corner)[3], u32 triangles,
                   size_t *size)
{
    *size = HEAD + ((size_t)points + triangles) * 12;
    u8 *data = malloc(*size), *at = data + HEAD;
    if (!data) abort();
    memcpy(data, "OBCHULL1", 8);
    put_number(data + 8, points);
    put_number(data + 12, triangles);
    for (u32 i = 0; i < points; i++)
        for (int a = 0; a < 3; a++, at += 4) put_float(at, point[i][a]);
    for (u32 i = 0; i < triangles; i++)
        for (int a = 0; a < 3; a++, at += 4) put_number(at, corner[i][a]);
    return data;
}

/* A box from LOW to HIGH, two triangles a side. */
static u8 *a_box(size_t *size)
{
    static const f32 POINT[8][3] = {
        { -1, -2, -0.5f }, { 1, -2, -0.5f }, { -1, 2, -0.5f }, { 1, 2, -0.5f },
        { -1, -2, 0.5f }, { 1, -2, 0.5f }, { -1, 2, 0.5f }, { 1, 2, 0.5f } };
    static const u32 CORNER[12][3] = {
        { 0, 1, 3 }, { 0, 3, 2 }, { 4, 5, 7 }, { 4, 7, 6 }, { 0, 1, 5 }, { 0, 5, 4 },
        { 2, 3, 7 }, { 2, 7, 6 }, { 0, 2, 6 }, { 0, 6, 4 }, { 1, 3, 7 }, { 1, 7, 5 } };
    return written(POINT, 8, CORNER, 12, size);
}

static bc_hull_model_t *read_it(const u8 *data, size_t size, const char **why)
{
    size_t left = BC_HULL_MODELS_BYTES;
    return bc_hull_model_read(data, size, LOW, HIGH, &left, why);
}

/* A number from 0 to 1, the same ones on every system. */
static u32 s_seed;
static f32 part(void)
{
    s_seed = s_seed * 1664525u + 1013904223u;
    return (f32)(s_seed >> 8) / 16777216.0f;
}

TEST(a_shot_meets_the_side_it_comes_to)
{
    size_t size;
    const char *why;
    u8 *data = a_box(&size);
    bc_hull_model_t *m = read_it(data, size, &why);
    free(data);
    ASSERT(m != NULL);
    f32 at = -1.0f;
    /* from behind, right through where the two triangles of a side meet */
    bool met = bc_hull_model_meets(m, (bc_vec3_t){ 0, -10, 0 }, (bc_vec3_t){ 0, 20, 0 }, &at);
    const bool behind = met && fabsf(at - 0.4f) < 1e-6f;
    /* from within, going out */
    met = bc_hull_model_meets(m, (bc_vec3_t){ 0.3f, 0, 0 }, (bc_vec3_t){ 0, 0, 5 }, &at);
    const bool within = met && fabsf(at - 0.1f) < 1e-6f;
    /* a way that ends before the hull, one past it, and one of no length */
    const bool shorter = bc_hull_model_meets(m, (bc_vec3_t){ 0, -10, 0 },
                                             (bc_vec3_t){ 0, 7.99f, 0 }, &at);
    const bool past = bc_hull_model_meets(m, (bc_vec3_t){ 1.01f, -10, 0 },
                                          (bc_vec3_t){ 0, 20, 0 }, &at);
    const bool none = bc_hull_model_meets(m, (bc_vec3_t){ 0, -10, 0 }, (bc_vec3_t){ 0, 0, 0 },
                                          &at);
    bc_hull_model_free(m);
    ASSERT(behind);
    ASSERT(within);
    ASSERT(!shorter);
    ASSERT(!past);
    ASSERT(!none);
}

TEST(no_shot_slips_through_a_closed_hull)
{
    size_t size;
    const char *why;
    u8 *data = a_box(&size);
    bc_hull_model_t *m = read_it(data, size, &why);
    free(data);
    ASSERT(m != NULL);
    int through = 0;
    s_seed = 1;
    for (int i = 0; i < 20000; i++) {
        bc_vec3_t from = { part() * 40 - 20, part() * 40 - 20, part() * 20 + 1 };
        bc_vec3_t to = { part() * 1.9f - 0.95f, part() * 3.9f - 1.95f, part() * 0.9f - 0.45f };
        if (i % 2) to.y = to.x * 2;         /* along the edges the triangles share */
        const bc_vec3_t way = { to.x - from.x, to.y - from.y, to.z - from.z };
        f32 at;
        through += !bc_hull_model_meets(m, from, way, &at);
    }
    bc_hull_model_free(m);
    ASSERT_EQ_INT(through, 0);
}

/* As a triangle alone would be met: a model of just that one. */
static bool one_by_one(bc_hull_model_t *const *alone, int n, bc_vec3_t from, bc_vec3_t way,
                       f32 *at)
{
    bool met = false;
    for (int i = 0; i < n; i++) {
        f32 here;
        if (bc_hull_model_meets(alone[i], from, way, &here) && (!met || here < *at)) {
            *at = here;
            met = true;
        }
    }
    return met;
}

TEST(the_tree_finds_what_looking_at_each_finds)
{
    enum { TRIANGLES = 600, SHOTS = 4000 };
    static f32 point[TRIANGLES * 3][3];
    static u32 corner[TRIANGLES][3];
    static bc_hull_model_t *alone[TRIANGLES];
    s_seed = 7;
    for (int i = 0; i < TRIANGLES; i++) {
        f32 at[3] = { part() * 1.6f - 0.8f, part() * 3.6f - 1.8f, part() * 0.6f - 0.3f };
        if (i % 5 == 0) at[0] = at[1] = 0.0f;   /* many of them in one place */
        for (int k = 0; k < 3; k++) {
            corner[i][k] = (u32)(3 * i + k);
            for (int a = 0; a < 3; a++)
                point[3 * i + k][a] = at[a] + (part() - 0.5f) * 0.3f;
        }
    }
    size_t size;
    const char *why;
    u8 *data = written((const f32 (*)[3])point, TRIANGLES * 3, (const u32 (*)[3])corner,
                       TRIANGLES, &size);
    bc_hull_model_t *m = read_it(data, size, &why);
    free(data);
    ASSERT(m != NULL);
    bool all = true;
    static const u32 FIRST[1][3] = { { 0, 1, 2 } };
    for (int i = 0; i < TRIANGLES; i++) {
        data = written((const f32 (*)[3])&point[3 * i], 3, FIRST, 1, &size);
        alone[i] = read_it(data, size, &why);
        free(data);
        all = all && alone[i] != NULL;
    }
    int met = 0, other = 0;
    for (int i = 0; all && i < SHOTS; i++) {
        bc_vec3_t from = { part() * 6 - 3, part() * 6 - 3, part() * 6 - 3 };
        bc_vec3_t way = { (part() * 1.6f - 0.8f - from.x) * 2, (part() * 3.6f - 1.8f - from.y) * 2,
                          (part() * 0.6f - 0.3f - from.z) * 2 };
        if (i % 7 == 0) way.x = 0.0f;
        if (i % 11 == 0) way.z = 0.0f;
        f32 tree = 0.0f, each = 0.0f;
        bool a = bc_hull_model_meets(m, from, way, &tree);
        bool b = one_by_one(alone, TRIANGLES, from, way, &each);
        met += b;
        other += a != b || (a && tree != each);
    }
    for (int i = 0; i < TRIANGLES; i++) bc_hull_model_free(alone[i]);
    bc_hull_model_free(m);
    ASSERT(all);
    ASSERT(met > SHOTS / 10);
    ASSERT_EQ_INT(other, 0);
}

/* Is it refused, with this in the reason? */
static bool refused(const u8 *data, size_t size, size_t room, const char *said)
{
    const char *why = NULL;
    size_t left = room;
    bc_hull_model_t *m = bc_hull_model_read(data, size, LOW, HIGH, &left, &why);
    bool good = !m && left == room && why && strstr(why, said);
    bc_hull_model_free(m);
    return good;
}

TEST(a_file_that_is_no_good_is_refused_with_its_reason)
{
    size_t size;
    u8 *data = a_box(&size), *own;
    int bad = 0;
    for (size_t n = 0; n < size; n++) {     /* cut off anywhere; its own room, for ASan */
        own = malloc(n ? n : 1);
        if (!own) abort();
        memcpy(own, data, n);
        bad += !refused(own, n, BC_HULL_MODELS_BYTES, n < HEAD ? "no hull model" : "not as long");
        free(own);
    }
    const struct { size_t at; u32 number; const char *said; } CASES[] = {
        { 0, 0x4F424358u, "no hull model" },
        { 8, 0, "too many points" }, { 8, 2, "too many points" }, { 8, 9, "not as long" },
        { 8, 0xFFFFFFFFu, "too many points" }, { 8, BC_HULL_MODEL_POINTS + 1, "too many points" },
        { 12, 0, "too many points" }, { 12, 13, "not as long" },
        { 12, 0xFFFFFFF8u, "too many points" }, { 12, 0x80000000u, "too many points" },
        { HEAD, 0x7FC00000u, "outside of the ship" },       /* no number */
        { HEAD, 0x7F800000u, "outside of the ship" }, { HEAD + 4, 0xFF800000u, "outside" },
        { HEAD + 8, 0x40000000u, "outside of the ship" },   /* 2.0 up, where it ends at 0.5 */
        { HEAD + 96, 8, "a corner that is not there" },
        { size - 4, 0xFFFFFFFFu, "a corner that is not there" },
    };
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        u8 kept[4];
        memcpy(kept, data + CASES[i].at, 4);
        put_number(data + CASES[i].at, CASES[i].number);
        if (!refused(data, size, BC_HULL_MODELS_BYTES, CASES[i].said)) {
            printf("[case %d] ", (int)i);
            bad++;
        }
        memcpy(data + CASES[i].at, kept, 4);
    }
    bad += !refused(data, size, 100, "too much memory");
    const char *why;
    bc_hull_model_t *m = read_it(data, size, &why);
    const bool good = m != NULL && why == NULL;
    bc_hull_model_free(m);
    free(data);
    ASSERT_EQ_INT(bad, 0);
    ASSERT(good);
}

TEST(a_file_with_anything_in_it_does_no_harm)
{
    enum { FILES = 3000 };
    size_t size;
    u8 *data = a_box(&size);
    int taken = 0;
    s_seed = 3;
    for (int i = 0; i < FILES; i++) {
        u8 *own = malloc(size);
        if (!own) abort();
        memcpy(own, data, size);
        for (int k = 0; k < 1 + i % 3; k++)
            own[HEAD + (size_t)(part() * (f32)(size - HEAD - 1))] = (u8)(part() * 255.0f);
        const char *why;
        bc_hull_model_t *m = read_it(own, size, &why);
        free(own);
        if (!m) continue;
        taken++;
        f32 at;
        for (int s = 0; s < 20; s++)
            bc_hull_model_meets(m, (bc_vec3_t){ part() * 9 - 4, part() * 9 - 4, part() * 9 - 4 },
                                (bc_vec3_t){ part() * 9 - 4, part() * 9 - 4, part() * 9 - 4 }, &at);
        bc_hull_model_free(m);
    }
    free(data);
    ASSERT(taken > 50 && taken < FILES);
}

/* The most triangles there may be, all in one place: the tree is as deep as it gets. */
TEST(the_most_triangles_in_one_place_are_no_trouble)
{
    static const f32 POINT[3][3] = { { -0.1f, 0, 0 }, { 0.1f, 0, 0 }, { 0, 0, 0.2f } };
    u32 (*corner)[3] = malloc(BC_HULL_MODEL_TRIANGLES * sizeof(*corner));
    ASSERT(corner != NULL);
    for (u32 i = 0; i < BC_HULL_MODEL_TRIANGLES; i++)
        for (u32 k = 0; k < 3; k++) corner[i][k] = k;
    size_t size, left = BC_HULL_MODELS_BYTES;
    const char *why;
    u8 *data = written(POINT, 3, (const u32 (*)[3])corner,
                       BC_HULL_MODEL_TRIANGLES, &size);
    free(corner);
    bc_hull_model_t *m = bc_hull_model_read(data, size, LOW, HIGH, &left, &why);
    free(data);
    ASSERT(m != NULL);
    f32 at = 0.0f;
    bool met = bc_hull_model_meets(m, (bc_vec3_t){ 0, -1, 0.05f }, (bc_vec3_t){ 0, 2, 0 }, &at);
    bc_hull_model_free(m);
    ASSERT(met && fabsf(at - 0.5f) < 1e-6f);
    ASSERT(left < BC_HULL_MODELS_BYTES);
}

/* --- in a mod's data --- */

static void folder(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

static void put(const char *path, const void *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, size, f) != size) abort();
    fclose(f);
}

static void put_text(const char *path, const char *text) { put(path, text, strlen(text)); }

#define SHIP "build/hull_model/ships/a/"

/* Where a shot from behind meets the ship, or -99 */
static f32 met_from_behind(const bc_game_registry_t *reg)
{
    bc_vec3_t at;
    bc_hull_hit_t hit = bc_hull_trace(&reg->ships[0], (bc_vec3_t){ 0.01f, -10, 0.01f },
                                      (bc_vec3_t){ 0.01f, 10, 0.01f }, &at);
    return hit == BC_HULL_MISS ? -99.0f : at.y;
}

TEST(only_a_mods_data_has_its_models_used)
{
    bc_game_registry_t reg = {0};
    folder("build");
    folder("build/hull_model");
    folder("build/hull_model/ships");
    folder("build/hull_model/ships/a");
    put_text(SHIP "ship.json", "{\"name\":\"A\",\"species_id\":1,\"hull_hp\":100}");
    put_text(SHIP "subsystems.json", "[]");
    put_text(SHIP "serialization.json", "[]");
    put_text(SHIP "power.json", "{}");
    /* two cells across: the hull is in the rear one, and the grid has it in its middle */
    put_text(SHIP "hull.json", "{\"low\":[-1,-2,-0.5],\"high\":[1,2,0.5],\"cells\":[4,2,1],"
                               "\"filled\":[\"f0\"]}");
    remove(SHIP "hull.model");

    put_text("build/hull_model/manifest.json", "{\"version\":\"modded\",\"ships\":[\"a\"]}");
    ASSERT(bc_registry_load_dir(&reg, "build/hull_model"));
    const f32 grid = met_from_behind(&reg);
    ASSERT(reg.ships[0].hull.model == NULL);
    ASSERT(grid > -2.0f && grid < 0.0f);

    size_t size;
    u8 *data = a_box(&size);
    put(SHIP "hull.model", data, size);
    ASSERT(bc_registry_load_dir(&reg, "build/hull_model"));
    ASSERT(reg.ships[0].hull.model != NULL);
    ASSERT(fabsf(met_from_behind(&reg) + 2.0f) < 1e-5f);

    /* the game as sold: the file is not even looked at, good or bad */
    put_text("build/hull_model/manifest.json", "{\"version\":\"1.1\",\"ships\":[\"a\"]}");
    ASSERT(bc_registry_load_dir(&reg, "build/hull_model"));
    ASSERT(reg.ships[0].hull.model == NULL);
    ASSERT(met_from_behind(&reg) == grid);
    put(SHIP "hull.model", data, size - 1);
    ASSERT(bc_registry_load_dir(&reg, "build/hull_model"));
    ASSERT(met_from_behind(&reg) == grid);

    /* a broken one of a mod stops the load: no crash, and no ship that is hit as a grid */
    put_text("build/hull_model/manifest.json", "{\"version\":\"modded\",\"ships\":[\"a\"]}");
    ASSERT(!bc_registry_load_dir(&reg, "build/hull_model"));
    put(SHIP "hull.model", data, 0);
    ASSERT(!bc_registry_load_dir(&reg, "build/hull_model"));
    put(SHIP "hull.model", data, size);
    ASSERT(bc_registry_load_dir(&reg, "build/hull_model"));
    free(data);
    bc_registry_free(&reg);
}

TEST_MAIN_BEGIN()
    RUN(a_shot_meets_the_side_it_comes_to);
    RUN(no_shot_slips_through_a_closed_hull);
    RUN(the_tree_finds_what_looking_at_each_finds);
    RUN(a_file_that_is_no_good_is_refused_with_its_reason);
    RUN(a_file_with_anything_in_it_does_no_harm);
    RUN(the_most_triangles_in_one_place_are_no_trouble);
    RUN(only_a_mods_data_has_its_models_used);
TEST_MAIN_END()
