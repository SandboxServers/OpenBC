#ifndef OPENBC_TEST_SHIP_SYSTEMS_H
#define OPENBC_TEST_SHIP_SYSTEMS_H

#include "openbc/ship_data.h"
#include "openbc/ship_power.h"

/* A made-up ship made whole, as the server passes one on: after its first 44 bytes
 * (class, number, species at 8, place, turn, heading) two empty names and every system
 * of its species in order. blob holds 256 bytes; returns the length, -1 for none. */
static inline int test_ship_systems(unsigned char *blob, int size)
{
    static bc_game_registry_t data;
    if (!data.loaded && !bc_registry_load_dir(&data, "data/vanilla-1.1")) return -1;
    const bc_ship_class_t *cls = bc_registry_find_ship(&data, blob[8]);
    if (!cls || size < 46) return -1;
    blob[44] = blob[45] = 0;
    int n = bc_ship_build_spawn_health(NULL, cls, blob + 46, size - 46);
    return n < 0 ? -1 : 46 + n;
}

#endif
