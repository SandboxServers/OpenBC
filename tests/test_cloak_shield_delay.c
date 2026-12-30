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
/* The original's rule: an idle device looks at its switch every 0.33 s, at a phase of
 * its own, so over many ships the start lies evenly in 0 to 0.33 s after. */
/* The original raises no facing when a ship comes out of its cloak, and lets a cloak
 * go below 0.8 of its power. */
TEST(a_decloak_raises_no_empty_facing_and_low_power_ends_a_cloak)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ASSERT(bc_cloak_start(&ship, cls));
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ship.shield_hp[BC_SHIELD_FRONT] = 0.0f;
    bc_cloak_tick(&ship, 0.81f, 0.1f);
    ASSERT_EQ_INT(ship.cloak_state, BC_CLOAK_CLOAKED);
    bc_cloak_tick(&ship, 0.79f, 0.1f);
    ASSERT_EQ_INT(ship.cloak_state, BC_CLOAK_DECLOAKING);
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ASSERT_EQ_INT(ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == 0.0f);
}

TEST(a_switched_on_cloak_starts_at_the_devices_next_tick)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);
    enum { SHIPS = 3000, THIRDS = 3 };
    int in[THIRDS] = { 0 };
    static bc_ship_state_t ship;
    for (int i = 0; i < SHIPS; i++) {
        bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
        bc_ship_shuffle_clocks(&ship);
        ASSERT(bc_cloak_ask(&ship, cls));
        ASSERT(ship.cloak_state == BC_CLOAK_DECLOAKED && bc_cloak_shields_active(&ship));
        f32 waited = 0.0f;
        while (!bc_cloak_device_tick(&ship, cls, 0.001f)) {
            waited += 0.001f;
            ASSERT(waited < 0.35f);
        }
        ASSERT(ship.cloak_state == BC_CLOAK_CLOAKING && !bc_cloak_shields_active(&ship));
        int third = (int)(waited / (BC_CLOAK_TICK / THIRDS));
        in[third < THIRDS ? third : THIRDS - 1]++;
    }
    for (int k = 0; k < THIRDS; k++)
        ASSERT(in[k] > SHIPS / THIRDS * 8 / 10 && in[k] < SHIPS / THIRDS * 12 / 10);

    /* Switched off before the tick: no trace. Death before it: no cloak. */
    for (int dies = 0; dies < 2; dies++) {
        bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
        ASSERT(bc_cloak_ask(&ship, cls));
        if (dies) ship.alive = false;
        else ASSERT(!bc_cloak_stop(&ship));
        for (int i = 0; i < 100; i++) ASSERT(!bc_cloak_device_tick(&ship, cls, 0.01f));
        ASSERT(ship.cloak_state == BC_CLOAK_DECLOAKED && bc_cloak_shields_active(&ship));
    }

    /* One still coming down goes up again at once. */
    bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
    ASSERT(bc_cloak_start(&ship, cls) && bc_cloak_stop(&ship));
    ASSERT(bc_cloak_ask(&ship, cls) && ship.cloak_state == BC_CLOAK_CLOAKING);
}

/* Switched off again, the shields go back up only for a cloak that had started: one
 * never begun, for want of a working device too, leaves them as the owner had them. */
TEST(a_cloak_that_never_began_leaves_the_shields_alone)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);
    static bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
    ASSERT(bc_cloak_ask(&ship, cls));
    ASSERT(!bc_cloak_cancel(&ship));             /* before the device's tick */

    /* Disabled before the tick: the cloak waits, and the owner gives it up. */
    bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
    ASSERT(bc_cloak_ask(&ship, cls));
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].type, "cloak") == 0) ship.subsystem_hp[i] = 0.0f;
    for (int i = 0; i < 100; i++) ASSERT(!bc_cloak_device_tick(&ship, cls, 0.01f));
    ASSERT(ship.cloak_waiting);
    ASSERT(!bc_cloak_cancel(&ship) && !ship.cloak_waiting);

    /* One that did start has lowered them, also when it is over by itself before the
     * owner says so. */
    bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
    ASSERT(bc_cloak_ask(&ship, cls));
    while (!bc_cloak_device_tick(&ship, cls, 0.01f)) {}
    ASSERT(bc_cloak_stop(&ship));
    for (int i = 0; i < 2000; i++) bc_cloak_tick(&ship, 1.0f, 0.01f);
    ASSERT(ship.cloak_state == BC_CLOAK_DECLOAKED);
    ASSERT(bc_cloak_cancel(&ship));
}

/* A second cloak asked for while the first one's shields are still on their way back,
 * and given up before it starts: the generator is switched on all the same. So too with
 * one that waits for a disabled device. */
TEST(a_cloak_given_up_before_it_starts_loses_no_shields)
{
    const bc_ship_class_t *cls = find_cloaker();
    ASSERT(cls != NULL);
    for (int disabled = 0; disabled < 2; disabled++) {
        static bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, 0x3FFFFFFF, 0, 0);
        ASSERT(bc_cloak_ask(&ship, cls));
        ship.cloak_said = true;
        int told = 0;
        while (told != -1) told = bc_cloak_step(&ship, cls, 1.0f, 0.01f);
        ASSERT(bc_cloak_cancel(&ship));
        ship.cloak_said = false;
        while (ship.cloak_state != BC_CLOAK_DECLOAKED)
            ASSERT(bc_cloak_step(&ship, cls, 1.0f, 0.01f) == 0);
        for (int i = 0; i < 90; i++)
            ASSERT(bc_cloak_step(&ship, cls, 1.0f, 0.01f) == 0);

        /* A tenth of a second before the shields are due, the device a third away. */
        ship.cloak_clock = 0.0f;
        if (disabled) {
            for (int i = 0; i < cls->subsystem_count; i++)
                if (strcmp(cls->subsystems[i].type, "cloak") == 0)
                    ship.subsystem_hp[i] = 0.0f;
            ship.cloak_waiting = true;          /* as the server does (0x1C) */
            ship.cloak_began = false;
        } else {
            ASSERT(bc_cloak_ask(&ship, cls));
        }
        ship.cloak_said = true;
        int on = 0;
        for (int i = 0; i < 20; i++)
            on += bc_cloak_step(&ship, cls, 1.0f, 0.01f) == 1;
        ASSERT(on == 1);
        ASSERT(!bc_cloak_cancel(&ship));
    }
}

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
    RUN(a_decloak_raises_no_empty_facing_and_low_power_ends_a_cloak);
    RUN(a_switched_on_cloak_starts_at_the_devices_next_tick);
    RUN(a_cloak_that_never_began_leaves_the_shields_alone);
    RUN(a_cloak_given_up_before_it_starts_loses_no_shields);
    RUN(damage_gate_respects_the_cloak);
TEST_MAIN_END()
