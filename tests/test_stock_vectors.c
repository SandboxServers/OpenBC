/*
 * test_stock_vectors.c -- server output compared byte for byte with captures
 * of a stock server.
 *
 * Every other serializer test checks our code against our own idea of the
 * format, so a wrong idea passes. These cases only use bytes that stock sent.
 * If one fails, the code is wrong, not the vector.
 *
 * Sources of the health windows, all server to the ship's owner:
 * - Akira: docs/wire-formats/stateupdate-wire-format/14-decoded-packet-examples.md,
 *   Example 2. The ship is the one in test_battle.c's CADY_SHIP_DATA: same
 *   object ID, and its spawn position matches Example 1.
 * - The others: a stock server and a stock client recorded on 2026-12-26, one
 *   full cycle for each of the three ships flown, before they took damage.
 */
#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include <string.h>

#define SPECIES_AKIRA  1
#define SPECIES_GALAXY 3
#define SPECIES_NEBULA 4
#define SPECIES_SOVEREIGN 5

static bc_game_registry_t g_reg;

/* The has_power bits of a window are all clear for the owner and share a byte
 * (0x20 = one bit, 0x40 = two, 0x60 = three), even with unpowered systems
 * between them. The shield generator has such a bit too, followed by one byte
 * per shield facing. */
static const struct {
    u16 species;
    u8  start, next;
    int len;
    u8  bytes[32];
} STOCK_OWNER_WINDOWS[] = {
    { SPECIES_AKIRA, 8, 2, 25, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0xA0, 0x1B, 0x42, 0x20, 0x08, 0xFF,
        0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF,
    } },
    { SPECIES_GALAXY, 0, 3, 23, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x80, 0x37, 0x42, 0x20, 0x00, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0x20, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_GALAXY, 3, 5, 20, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x80, 0x38, 0x42, 0x20, 0x03, 0xFF,
        0x40, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_GALAXY, 5, 6, 21, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x00, 0x39, 0x42, 0x20, 0x05, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x20,
    } },
    { SPECIES_GALAXY, 6, 9, 24, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x80, 0x39, 0x42, 0x20, 0x06, 0xFF,
        0xFF, 0xFF, 0xFF, 0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_GALAXY, 9, 3, 25, {
        0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x00, 0x3A, 0x42, 0x20, 0x09, 0xFF,
        0xFF, 0x40, 0xFF, 0xFF, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF,
    } },
    { SPECIES_NEBULA, 0, 2, 20, {
        0x1C, 0x44, 0x00, 0x00, 0x40, 0x00, 0xC0, 0xF1, 0x42, 0x20, 0x00, 0xFF,
        0xFF, 0x20, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_NEBULA, 2, 6, 28, {
        0x1C, 0x44, 0x00, 0x00, 0x40, 0x00, 0x00, 0xF2, 0x42, 0x20, 0x02, 0xFF,
        0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_NEBULA, 6, 8, 22, {
        0x1C, 0x44, 0x00, 0x00, 0x40, 0x00, 0x40, 0xF2, 0x42, 0x20, 0x06, 0xFF,
        0xFF, 0xFF, 0x40, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_NEBULA, 8, 2, 25, {
        0x1C, 0x44, 0x00, 0x00, 0x40, 0x00, 0x80, 0xF2, 0x42, 0x20, 0x08, 0xFF,
        0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF,
    } },
    { SPECIES_SOVEREIGN, 0, 2, 20, {
        0x1C, 0x22, 0x00, 0x00, 0x40, 0x00, 0x40, 0xC0, 0x42, 0x20, 0x00, 0xFF,
        0xFF, 0x20, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_SOVEREIGN, 2, 6, 26, {
        0x1C, 0x22, 0x00, 0x00, 0x40, 0x00, 0x80, 0xC0, 0x42, 0x20, 0x02, 0xFF,
        0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF,
    } },
    { SPECIES_SOVEREIGN, 6, 8, 22, {
        0x1C, 0x22, 0x00, 0x00, 0x40, 0x00, 0xC0, 0xC0, 0x42, 0x20, 0x06, 0xFF,
        0x40, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_SOVEREIGN, 8, 10, 20, {
        0x1C, 0x22, 0x00, 0x00, 0x40, 0x00, 0x00, 0xC1, 0x42, 0x20, 0x08, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0x40, 0xFF, 0xFF, 0xFF,
    } },
    { SPECIES_SOVEREIGN, 10, 2, 21, {
        0x1C, 0x22, 0x00, 0x00, 0x40, 0x00, 0x40, 0xC1, 0x42, 0x20, 0x0A, 0xFF,
        0xFF, 0xFF, 0x20, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    } },
};
#define STOCK_WINDOW_COUNT \
    (int)(sizeof(STOCK_OWNER_WINDOWS) / sizeof(STOCK_OWNER_WINDOWS[0]))

static void print_bytes(const char *label, const u8 *p, int len)
{
    printf("\n    %s:", label);
    for (int i = 0; i < len; i++) printf(" %02X", p[i]);
}

TEST(registry_loads)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
}

TEST(owner_health_windows_match_stock)
{
    int wrong = 0;
    for (int w = 0; w < STOCK_WINDOW_COUNT; w++) {
        const u8 *stock = STOCK_OWNER_WINDOWS[w].bytes;
        int stock_len = STOCK_OWNER_WINDOWS[w].len;
        const bc_ship_class_t *cls =
            bc_registry_find_ship(&g_reg, STOCK_OWNER_WINDOWS[w].species);
        ASSERT(cls != NULL);

        i32 id;
        f32 game_time;
        memcpy(&id, &stock[1], sizeof(id));
        memcpy(&game_time, &stock[5], sizeof(game_time));

        static bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, id, 0, 0);
        /* One window caught the main battery a step below full. */
        if (stock_len > 17 && stock[10] == 9 && stock[16] == 0xFE)
            ship.main_battery = cls->main_battery_limit * 254.5f / 255.0f;

        u8 out[128];
        u8 next = 0;
        int len = bc_ship_build_health_update(&ship, cls, game_time,
                                              STOCK_OWNER_WINDOWS[w].start, &next,
                                              true, out, sizeof(out));
        if (len != stock_len || memcmp(out, stock, (size_t)stock_len) != 0 ||
            next != STOCK_OWNER_WINDOWS[w].next) {
            printf("\n    %s from %d: next %d, stock %d", cls->name,
                   STOCK_OWNER_WINDOWS[w].start, next, STOCK_OWNER_WINDOWS[w].next);
            print_bytes("stock", stock, stock_len);
            print_bytes("ours ", out, len);
            wrong++;
        }
    }
    if (wrong) printf("\n");
    ASSERT_EQ_INT(wrong, 0);
}

/* The two captured spawn blobs (test_battle.c) hold each system as its own
 * condition, then its children, then its power byte. The child counts between
 * power bytes give the order and nesting of the whole list. */
static void check_children(int species, const int *children, int count)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, (u16)species);
    ASSERT(cls != NULL);
    ASSERT_EQ_INT(cls->ser_list.count, count);
    for (int i = 0; i < count; i++)
        ASSERT_EQ_INT(cls->ser_list.entries[i].child_count, children[i]);
}

TEST(list_nesting_matches_stock_spawn_blobs)
{
    static const int akira[]  = { 0, 0, 0, 0, 2, 8, 2, 6, 0, 2, 0 };
    static const int galaxy[] = { 0, 0, 0, 0, 6, 8, 3, 2, 4, 0, 0 };
    check_children(SPECIES_AKIRA, akira, 11);
    check_children(SPECIES_GALAXY, galaxy, 11);
}

TEST_MAIN_BEGIN()
    RUN(registry_loads);
    RUN(owner_health_windows_match_stock);
    RUN(list_nesting_matches_stock_spawn_blobs);
TEST_MAIN_END()
