/*
 * test_serialization_parity.c -- each stock ship's subsystem list, as the
 * flag-0x20 round-robin walks it.
 *
 * The list holds the ship's top-level systems. Weapon mounts and engine
 * nacelles are children: their conditions follow their parent's and they have
 * no index of their own. The start index a client receives counts top-level
 * systems, so one extra or missing entry puts every later value on the wrong
 * system. Captured stock bytes confirm the nesting (test_stock_vectors.c).
 */
#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/json_parse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REGISTRY_DIR  "data/vanilla-1.1"
#define SHIPS_DIR     REGISTRY_DIR "/ships"

static bc_game_registry_t g_reg;

/* One "<format><children>" pair per top-level system, in order:
 * B = base, P = powered, R = reactor, S = shield generator. */
typedef struct {
    u16 species_id;
    const char *layout;
    int cycle_bytes;   /* bytes for one full cycle, one bit byte per powered or
                       * shield entry */
} expected_ship_t;

static int compute_cycle_bytes(const bc_ss_list_t *sl)
{
    int total = 0;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        int own = e->format == BC_SS_FORMAT_BASE ? 1
                : e->format == BC_SS_FORMAT_SHIELD ? 2 + BC_MAX_SHIELD_FACINGS : 3;
        total += own + e->child_count;
    }
    return total;
}

/* From docs/wire-formats/per-ship-subsystem-wire-format/
 * 05-per-ship-subsystem-lists.md. Species 37 (Enterprise) is not in the
 * registry. The shield entry is from the stock captures instead: that page
 * listed it as a plain base entry. */
static const expected_ship_t EXPECTED[] = {
    { 1, "B0 S0 P0 R0 P2 P8 P2 P6 P0 P2 B0",       54 },  /* Akira */
    { 2, "B0 S0 P0 R0 P2 P8 P2 P4 P0 B0 P2",       52 },  /* Ambassador */
    { 3, "B0 R0 S0 P0 P6 P8 P3 P2 P4 B0 P0",       57 },  /* Galaxy */
    { 4, "B0 S0 P0 R0 P2 P8 P2 P6 P0 P2 B0",       54 },  /* Nebula */
    { 5, "B0 S0 P0 R0 P2 P6 P0 P8 P4 P2 B0",       56 },  /* Sovereign */
    { 6, "B0 S0 R0 P2 P1 P1 P2 P0 P0 P0",          39 },  /* Bird of Prey */
    { 7, "B0 S0 R0 P1 P2 P3 P2 P2 P0 P0 P0 P2",    51 },  /* Vor'cha */
    { 8, "B0 S0 R0 P1 P4 P2 P2 P2 P0 P0 P0 B0 P2", 53 },  /* Warbird */
    { 9, "B0 S0 R0 P1 P2 P2 P2 P0 P0 P2",          42 },  /* Marauder */
    {10, "B0 S0 R0 P4 P1 P2 P1 P0 P0",             38 },  /* Galor */
    {11, "B0 S0 R0 P4 P2 P4 P1 P0 P0 P2",          46 },  /* Keldon */
    {12, "B0 R0 P3 P0 S0 P0 P2 P3 P7 P1 P2",       54 },  /* CardHybrid */
    {13, "B0 R0 P2 P2 P8 P2 P0 S0 P0 P0",          47 },  /* KessokHeavy */
    {14, "B0 R0 P1 P0 S0 P0 P2 P2 P8 P0",          46 },  /* KessokLight */
    {15, "B0 P2 R0 P0 S0 P1 P0 P2 P1",             36 },  /* Shuttle */
};

#define EXPECTED_COUNT  (int)(sizeof(EXPECTED) / sizeof(EXPECTED[0]))

/* === Tests === */

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, REGISTRY_DIR));
    ASSERT(g_reg.loaded);
}

TEST(all_stock_ships_present)
{
    for (int i = 0; i < EXPECTED_COUNT; i++) {
        const expected_ship_t *exp = &EXPECTED[i];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, exp->species_id);
        ASSERT(cls != NULL);
    }
}

TEST(layouts_match_spec)
{
    for (int i = 0; i < EXPECTED_COUNT; i++) {
        const expected_ship_t *exp = &EXPECTED[i];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, exp->species_id);
        ASSERT(cls != NULL);

        char got[128];
        int n = 0;
        got[0] = '\0';
        for (int j = 0; j < cls->ser_list.count; j++) {
            const bc_ss_entry_t *e = &cls->ser_list.entries[j];
            char f = e->format == BC_SS_FORMAT_BASE ? 'B'
                   : e->format == BC_SS_FORMAT_POWERED ? 'P'
                   : e->format == BC_SS_FORMAT_SHIELD ? 'S' : 'R';
            n += snprintf(got + n, sizeof(got) - (size_t)n, "%s%c%d",
                          j ? " " : "", f, e->child_count);
            ASSERT(n < (int)sizeof(got));
        }
        if (strcmp(got, exp->layout) != 0) {
            printf("FAIL\n    species %d (%s): %s\n    expected %s\n",
                   exp->species_id, cls->name, got, exp->layout);
            test_fail++;
            return;
        }
    }
}

TEST(cycle_bytes_match)
{
    for (int i = 0; i < EXPECTED_COUNT; i++) {
        const expected_ship_t *exp = &EXPECTED[i];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, exp->species_id);
        ASSERT(cls != NULL);
        int actual = compute_cycle_bytes(&cls->ser_list);
        if (actual != exp->cycle_bytes) {
            printf("FAIL\n    species %d (%s): cycle_bytes=%d, expected=%d\n",
                   exp->species_id, cls->name, actual, exp->cycle_bytes);
            test_fail++;
            return;
        }
    }
}

TEST(children_are_the_right_mounts)
{
    /* Galaxy: 6 torpedo tubes, 8 phasers and 4 tractors, each under its own
     * system and none of them top-level. */
    static const struct { int entry; const char *type; int count; } groups[] = {
        { 4, "torpedo_tube", 6 }, { 5, "phaser", 8 }, { 8, "tractor_beam", 4 },
    };
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    for (int g = 0; g < 3; g++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[groups[g].entry];
        ASSERT_EQ_INT(e->child_count, groups[g].count);
        for (int c = 0; c < e->child_count; c++) {
            int hp = e->child_hp_index[c];
            ASSERT(hp >= 0 && hp < cls->subsystem_count);
            ASSERT(strcmp(cls->subsystems[hp].type, groups[g].type) == 0);
        }
        for (int i = 0; i < cls->ser_list.count; i++) {
            int hp = cls->ser_list.entries[i].hp_index;
            ASSERT(hp >= cls->subsystem_count ||
                   strcmp(cls->subsystems[hp].type, groups[g].type) != 0);
        }
    }
}

TEST(reactor_entry_format_is_power)
{
    for (int i = 0; i < EXPECTED_COUNT; i++) {
        const expected_ship_t *exp = &EXPECTED[i];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, exp->species_id);
        ASSERT(cls != NULL);
        int ri = cls->ser_list.reactor_entry_idx;
        ASSERT(ri >= 0 && ri < cls->ser_list.count);
        ASSERT_EQ(cls->ser_list.entries[ri].format, BC_SS_FORMAT_POWER);
    }
}

/* Load a registry of one ship with so many systems in groups of 32. They are in the list
 * only, so each takes a fresh slot, and nothing else about the ship is out of the ordinary:
 * neither the groups nor what is in one come near their own limits. */
static bool load_ship_with(bc_game_registry_t *reg, int systems)
{
    const char *path = "test_oversized_ship.json";
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fputs("{ \"ships\": [ { \"name\": \"full\", \"species_id\": 9,\n"
          "  \"serialization_list\": [\n", f);
    for (int i = 0; i < systems; i++) {
        bool group = i % 32 == 0, last = i % 32 == 31 || i + 1 == systems;
        fprintf(f, "%s{ \"name\": \"synth_%d\", \"format\": \"base\", \"max_condition\": 100.0%s",
                i % 32 > 1 || (group && i) ? ", " : "", i, group ? ", \"children\": [" : " }");
        if (last) fputs("] }\n", f);
    }
    fputs("  ] } ] }\n", f);
    fclose(f);
    bool ok = bc_registry_load(reg, path);
    remove(path);
    return ok;
}

TEST(oversized_tree_is_refused)
{
    static bc_game_registry_t reg;      /* too large for the stack on Windows */
    ASSERT(load_ship_with(&reg, BC_MAX_SUBSYSTEMS));    /* just fits */
    ASSERT(reg.loaded);
    ASSERT_EQ(reg.ships[0].ser_list.total_hp_slots, BC_MAX_SUBSYSTEMS);

    ASSERT(!load_ship_with(&reg, BC_MAX_SUBSYSTEMS + 1));
    ASSERT(!reg.loaded);

    /* What was read before that still points nowhere outside its arrays. */
    const bc_ss_list_t *sl = &reg.ships[0].ser_list;
    ASSERT(sl->count > 0 && sl->count <= BC_SS_MAX_ENTRIES);
    ASSERT(sl->total_hp_slots <= BC_MAX_SUBSYSTEMS);
    for (int i = 0; i < sl->count; i++) {
        ASSERT(sl->entries[i].hp_index >= 0);
        ASSERT(sl->entries[i].hp_index < BC_MAX_SUBSYSTEMS);
    }
}

/* The same systems named again and again would use up a ship's numbers, and the search
 * for a free one would never end. */
TEST(a_system_is_listed_once)
{
    static bc_game_registry_t reg;
    static bc_ship_state_t ship;
    const char *path = "test_repeated_system.json";
    for (int times = 1; times <= 13; times += 12) {
        FILE *f = fopen(path, "wb");
        ASSERT(f != NULL);
        fputs("{ \"ships\": [ { \"name\": \"again\", \"species_id\": 9, \"subsystems\": [\n", f);
        for (int i = 0; i < 21; i++)
            fprintf(f, "  { \"name\": \"part_%d\", \"type\": \"hull\", \"max_condition\": 100.0 }%s\n",
                    i, i < 20 ? "," : "");
        fputs("  ], \"serialization_list\": [\n", f);
        for (int t = 0; t < times; t++) {
            fprintf(f, "%s  { \"name\": \"part_0\", \"format\": \"base\", \"children\": [", t ? ",\n" : "");
            for (int i = 1; i < 21; i++) fprintf(f, "%s{ \"name\": \"part_%d\" }", i > 1 ? ", " : "", i);
            fputs("] }", f);
        }
        fputs("  ] } ] }\n", f);
        fclose(f);
        bool ok = bc_registry_load(&reg, path);
        remove(path);
        ASSERT_EQ(ok, times == 1);
        ASSERT_EQ(reg.ships[0].ser_list.count, 1);
    }

    /* And with such a list all the same, giving the numbers out ends. */
    bc_ss_list_t *sl = &reg.ships[0].ser_list;
    for (int i = 1; i < 13; i++) sl->entries[i] = sl->entries[0];
    sl->count = 13;
    bc_ship_assign_subsystem_ids(&ship, &reg.ships[0]);
    ASSERT(ship.subsys_obj_id[0] > 0);
}

/* === Registry-wide regression guards (cover ALL loaded ships) ===
 *
 * The EXPECTED[] table above keys off species_id and only enumerates the 15
 * combat ships.  The two tests below instead iterate the FULL loaded registry
 * (every ship folder in the manifest, including non-combat hulls such as the
 * Cardassian freighter) so a newly added or re-authored ship cannot slip past
 * the parity checks.  They are the per-ship guards required by #205's
 * verification item: confirm the order is sane for every ship, not just
 * galaxy. */

/* Check a loaded list against the ship's serialization.json: one entry per
 * parent, holding all of that parent's children. Returns the number of
 * parents, -1 if the file cannot be read, -2 if a child count differs. */
static int authored_parent_count(const char *ship_folder, const bc_ss_list_t *sl)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s/serialization.json", SHIPS_DIR, ship_folder);

    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return -1; }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return -1; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';

    json_value_t *arr = json_parse(buf);
    free(buf);
    if (!arr || arr->type != JSON_ARRAY) { json_free(arr); return -1; }

    int n = (int)json_array_len(arr);
    int result = n;
    for (int i = 0; i < n && i < sl->count; i++) {
        const json_value_t *children = json_get(json_array_get(arr, (size_t)i), "children");
        int want = children && children->type == JSON_ARRAY
                 ? (int)json_array_len(children) : 0;
        if (sl->entries[i].child_count != want) result = -2;
    }
    json_free(arr);
    return result;
}

/* The manifest folder list, matched 1:1 to load order so authored_parent_count()
 * can be cross-checked against the corresponding loaded ship class. */
static const char *const SHIP_FOLDERS[] = {
    "akira", "ambassador", "galaxy", "nebula", "sovereign", "birdofprey",
    "vorcha", "warbird", "marauder", "galor", "keldon", "cardhybrid",
    "kessokheavy", "kessoklight", "shuttle", "cardfreighter", "fedstarbase",
    "fedoutpost", "cardstation", "cardstarbase", "cardoutpost", "drydock", "commlight",
    "commarray", "spacefacility", "biranustation",
};
#define SHIP_FOLDER_COUNT (int)(sizeof(SHIP_FOLDERS) / sizeof(SHIP_FOLDERS[0]))

TEST(all_ships_hp_index_in_range)
{
    /* Core OOB guard: for EVERY loaded ship, no entry or child may carry an
     * hp_index outside the addressable HP-slot range.  subsystem_hp[] has
     * exactly BC_MAX_SUBSYSTEMS slots; synthetic containers legitimately use
     * slots in [subsystem_count, total_hp_slots).  An out-of-range hp_index
     * would corrupt unrelated memory at StateUpdate time. */
    ASSERT(g_reg.ship_count > 0);
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, i);
        ASSERT(cls != NULL);
        const bc_ss_list_t *sl = &cls->ser_list;

        ASSERT(sl->count <= BC_SS_MAX_ENTRIES);
        ASSERT(sl->total_hp_slots <= BC_MAX_SUBSYSTEMS);

        for (int j = 0; j < sl->count; j++) {
            int hp = sl->entries[j].hp_index;
            if (hp < 0 || hp >= sl->total_hp_slots || hp >= BC_MAX_SUBSYSTEMS) {
                printf("FAIL\n    ship '%s' entry %d: hp_index=%d "
                       "(total_hp_slots=%d, max=%d)\n",
                       cls->name, j, hp, sl->total_hp_slots, BC_MAX_SUBSYSTEMS);
                test_fail++;
                return;
            }
            ASSERT(sl->entries[j].child_count >= 0);
            ASSERT(sl->entries[j].child_count <= BC_SS_MAX_CHILDREN);
            for (int c = 0; c < sl->entries[j].child_count; c++) {
                int child = sl->entries[j].child_hp_index[c];
                ASSERT(child >= 0 && child < sl->total_hp_slots);
            }
        }
    }
}

TEST(nesting_matches_authored_tree)
{
    ASSERT_EQ_INT(g_reg.ship_count, SHIP_FOLDER_COUNT);
    for (int i = 0; i < SHIP_FOLDER_COUNT; i++) {
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, i);
        ASSERT(cls != NULL);
        ASSERT_EQ_INT(cls->ser_list.count,
                      authored_parent_count(SHIP_FOLDERS[i], &cls->ser_list));
    }
}

/* nesting_matches_authored_tree pairs registry index i with SHIP_FOLDERS[i],
 * which only holds if the registry loads ships in SHIP_FOLDERS order. That order
 * comes from the manifest, so verify SHIP_FOLDERS matches the manifest's ship
 * enumeration exactly -- if the manifest is reordered, fail loudly here instead
 * of silently comparing mismatched ship/folder pairs downstream. */
TEST(ship_folders_match_manifest_order)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/manifest.json", REGISTRY_DIR);

    FILE *f = fopen(path, "rb");
    ASSERT(f != NULL);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    ASSERT(sz > 0);
    char *buf = (char *)malloc((size_t)sz + 1);
    ASSERT(buf != NULL);
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';

    json_value_t *root = json_parse(buf);
    free(buf);
    ASSERT(root != NULL);

    const json_value_t *ships = json_get(root, "ships");
    ASSERT(ships != NULL && ships->type == JSON_ARRAY);
    ASSERT((int)json_array_len(ships) == SHIP_FOLDER_COUNT);

    for (int i = 0; i < SHIP_FOLDER_COUNT; i++) {
        const json_value_t *e = json_array_get(ships, (size_t)i);
        ASSERT(e != NULL && e->type == JSON_STRING);
        const char *folder = json_string(e);
        if (!folder || strcmp(folder, SHIP_FOLDERS[i]) != 0) {
            printf("FAIL\n    manifest ship[%d]='%s' != SHIP_FOLDERS[%d]='%s'\n",
                   i, folder ? folder : "(null)", i, SHIP_FOLDERS[i]);
            test_fail++;
            json_free(root);
            return;
        }
    }
    json_free(root);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(all_stock_ships_present);
    RUN(layouts_match_spec);
    RUN(cycle_bytes_match);
    RUN(children_are_the_right_mounts);
    RUN(reactor_entry_format_is_power);
    RUN(oversized_tree_is_refused);
    RUN(a_system_is_listed_once);
    RUN(all_ships_hp_index_in_range);
    RUN(nesting_matches_authored_tree);
    RUN(ship_folders_match_manifest_order);
TEST_MAIN_END()
