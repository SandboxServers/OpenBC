/*
 * test_cloak_shield_delay.c — the shields around a cloak (Issue #192)
 *
 * The original switches them off as a cloak starts: its host sends the switch about
 * 0.1 s after the owner reports it, and shots that arrive then reach the hull. Its
 * ShieldDelay (1.0 s) holds back the cloaking there, not the shields. After a decloak
 * they come on again 1.0 s after the transition is over.
 */

#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include <string.h>
#include <math.h>

#define REGISTRY_DIR "data/vanilla-1.1"

static bc_game_registry_t g_reg;

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, REGISTRY_DIR));
}

/* Find a cloak-capable ship class in the registry. */
static const bc_ship_class_t *find_cloaker(void)
{
    for (int i = 0; i < g_reg.ship_count; i++) {
        if (g_reg.ships[i].can_cloak) return &g_reg.ships[i];
    }
    return NULL;
}

/*
 * #192-A: Fresh ship spawns with shields active and no pending change.
 */
TEST(spawn_shields_active)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_cloak_shields_active(&ship));
    ASSERT(ship.shield_delay_timer == 0.0f);
}

/* The shields go as the cloak starts, and keep their charge. */
TEST(cloak_takes_the_shields_at_once)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.5f);
    ASSERT(!bc_cloak_shields_active(&ship));
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ASSERT(ship.shield_hp[i] == cls->shield_hp[i]);
}

/*
 * #192-C: Decloak grace window.
 * After the decloak transition completes, the ship is fully visible but shields
 * stay INACTIVE for ~1.0s, then re-enable.
 */
TEST(decloak_grace_window)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);

    /* Cloak fully: start + run through CloakTime + ShieldDelay. */
    ASSERT(bc_cloak_start(&ship, cls));
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME + BC_CLOAK_SHIELD_DELAY);
    ASSERT(ship.cloak_state == BC_CLOAK_CLOAKED);
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Begin decloak and run the full decloak transition (no ShieldDelay yet). */
    ASSERT(bc_cloak_stop(&ship));
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ASSERT(ship.cloak_state == BC_CLOAK_DECLOAKED);

    /* Decloak just completed: fully visible, but shields STILL down (grace). */
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Advance 0.5s — still inside the grace window. */
    bc_cloak_tick(&ship, 1.0f, 0.5f);
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Advance past the 1.0s ShieldDelay (total 1.1s): shields re-enable. */
    bc_cloak_tick(&ship, 1.0f, 0.6f);
    ASSERT(bc_cloak_shields_active(&ship));
}

/* A hit just after a cloak started reaches the hull. */
TEST(damage_gate_respects_the_cloak)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);

    bc_vec3_t dir = { 0.0f, 1.0f, 0.0f }; /* front facing */
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ASSERT(bc_cloak_start(&ship, cls));

    f32 front_before = ship.shield_hp[BC_SHIELD_FRONT];
    f32 hull_before  = ship.hull_hp;
    bc_combat_apply_damage(&ship, cls, 10.0f, 0.0f, dir, false, 1.0f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == front_before);
    ASSERT(ship.hull_hp < hull_before);
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(spawn_shields_active);
    RUN(cloak_takes_the_shields_at_once);
    RUN(decloak_grace_window);
    RUN(damage_gate_respects_the_cloak);
TEST_MAIN_END()
