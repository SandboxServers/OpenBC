/* Phasers held on a target, and torpedoes in flight.
 *
 * The messages, the ship and torpedo data and the part numbers are stock, and
 * the rules are read from the rebuilt game. The size and rhythm of the damage of
 * a bank, that they fire one at a time, a torpedo's damage and the recharge of
 * shields were measured on a stock server (tools/staged_fights.py --stock). */

#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/combat.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/game_builders.h"
#include <string.h>
#include <math.h>

#define STEP (1.0f / 30.0f)

/* The time a beam takes to get to its target */
#define BEAM_RISE (BC_BEAM_CHARGE_SEC + BC_BEAM_GROW_SEC)

static bc_game_registry_t g_reg;
static const bc_ship_class_t *g_galaxy;
static bc_ship_state_t g_shooter, g_target;

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
    g_galaxy = bc_registry_find_ship(&g_reg, 3);
    ASSERT(g_galaxy != NULL);
}

/* Open fire at once, and discharge for the first time 0.05 s after the beam is charged
 * up: the full 5 of a bank are then 4.75 s on target. */
static void set_clocks(void)
{
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
        g_shooter.phaser_look[i] = BC_BEAM_STEP_SEC;
        g_shooter.phaser_drain[i] = 2.0f * BC_BEAM_STEP_SEC - BC_BEAM_CHARGE_SEC - 0.05f;
    }
}

/* Two Galaxies, the shooter at the origin facing +Y, the target at (x, y, z). */
static void face_off(f32 x, f32 y, f32 z)
{
    bc_ship_init(&g_shooter, g_galaxy, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&g_target, g_galaxy, 2, bc_make_ship_id(1), 1, 1);
    bc_ship_assign_subsystem_ids(&g_shooter, g_galaxy);
    g_shooter.fwd = (bc_vec3_t){0, 1, 0};
    g_shooter.up = (bc_vec3_t){0, 0, 1};
    g_target.pos = (bc_vec3_t){x, y, z};
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++)
        g_shooter.phaser_charge[i] = 5.0f;
    set_clocks();
}

/* Hold the phasers for a time, and let go. Returns all the damage. */
static f32 fire(f32 seconds)
{
    f32 total = 0.0f;
    int steps = (int)(seconds / STEP + 0.5f);
    for (int i = 0; i < steps; i++)
        total += bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, STEP,
                                            NULL);
    return total + bc_combat_phaser_release(&g_shooter, g_galaxy, &g_target, NULL);
}

static bool near(f32 a, f32 b, f32 tolerance)
{
    return fabsf(a - b) <= tolerance;
}

TEST(phaser_group_is_told_from_the_others)
{
    face_off(0, 30, 0);
    i32 id = g_shooter.object_id;
    ASSERT(bc_combat_is_phaser_group(&g_shooter, g_galaxy, id + 12));
    ASSERT(!bc_combat_is_phaser_group(&g_shooter, g_galaxy, id + 28)); /* tractors */
    ASSERT(!bc_combat_is_phaser_group(&g_shooter, g_galaxy, id + 5));  /* torpedoes */
    ASSERT(!bc_combat_is_phaser_group(&g_shooter, g_galaxy, bc_make_ship_id(1) + 12));

    const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
    ASSERT(akira != NULL);
    static bc_ship_state_t ship;
    bc_ship_init(&ship, akira, 0, bc_make_ship_id(2), 2, 0);
    bc_ship_assign_subsystem_ids(&ship, akira);
    ASSERT(bc_combat_is_phaser_group(&ship, akira, bc_make_ship_id(2) + 6));
    ASSERT(!bc_combat_is_phaser_group(&ship, akira, bc_make_ship_id(1) + 7));
}

/* A client aims at the middle of the hull. The Galaxy's is half a unit below its
 * centre, which at this range lies between the arcs of the Akira's upper and lower
 * banks: the original game fires none of them either. */
TEST(banks_are_chosen_by_the_point_aimed_at)
{
    face_off(0, 28, 0);
    const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
    static bc_ship_state_t ship;
    bc_ship_init(&ship, akira, 0, bc_make_ship_id(2), 2, 0);
    ship.pos = g_shooter.pos;
    ship.fwd = g_shooter.fwd;
    ship.up = g_shooter.up;
    ASSERT(bc_combat_phasers_ready(&ship, akira, &g_target));
    ship.phaser_aim = g_galaxy->subsystems[bc_ship_hull_index(g_galaxy)].position;
    ASSERT(!bc_combat_phasers_ready(&ship, akira, &g_target));
}

/* The data has the limits of the Akira's lower banks the wrong way round. In the
 * original game they fire at a ship below. */
TEST(lower_banks_fire_downwards)
{
    static const u16 ships[] = { 1, 2 };            /* Akira, Ambassador */
    face_off(0, 20, -20);
    for (int i = 0; i < 2; i++) {
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, ships[i]);
        ASSERT(cls != NULL);
        static bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(2), 2, 0);
        ship.pos = g_shooter.pos;
        ship.fwd = g_shooter.fwd;
        ship.up = g_shooter.up;
        ASSERT(bc_combat_phasers_ready(&ship, cls, &g_target));
    }
}

/* What every phaser bank of every ship can hit, as an original host answered it: 2000
 * directions, evenly spread, 30 units off, the first the highest bit of its digit. Made by
 * the survey 7 of tools/stock_pilot. */
TEST(every_bank_hits_what_it_does_on_the_original)
{
    static bc_ship_state_t ship, target;
    static char line[1024];
    FILE *f = fopen("tests/fixtures/phaser_arcs.txt", "r");
    int banks = 0, wrong = 0;
    ASSERT(f != NULL);
    while (fgets(line, sizeof(line), f)) {
        char *name = strchr(line, '\t');
        char *hits = name ? strchr(name + 1, '\t') : NULL;
        if (!hits) break;
        *name++ = *hits++ = '\0';
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, (u16)atoi(line));
        int bank = -1, seen = 0;
        for (int i = 0; cls && i < cls->subsystem_count; i++) {
            bool beam = strcmp(cls->subsystems[i].type, "phaser") == 0;
            if (beam && strcmp(cls->subsystems[i].name, name) == 0) bank = seen;
            if (beam || strcmp(cls->subsystems[i].type, "pulse_weapon") == 0) seen++;
        }
        if (bank < 0) break;
        banks++;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        bc_ship_init(&target, cls, 0, bc_make_ship_id(1), 1, 0);
        ship.pos = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
        ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
        for (int i = 0; i < BC_MAX_PHASER_BANKS; i++)
            if (i != bank) ship.phaser_charge[i] = 0.0f;
        for (int way = 0; way < 2000; way++) {
            f64 up = 1.0 - (2.0 * way + 1.0) / 2000.0;
            f64 flat = 30.0 * sqrt(1.0 - up * up), turn = way * 2.3999632;
            char c = hits[way / 4];
            int digit = c >= 'a' ? c - 'a' + 10 : c - '0';
            target.pos = (bc_vec3_t){ (f32)(flat * cos(turn)), (f32)(flat * sin(turn)),
                                      (f32)(30.0 * up) };
            if (bc_combat_phasers_ready(&ship, cls, &target) != ((digit >> (3 - way % 4)) & 1))
                wrong++;
        }
    }
    fclose(f);
    printf("[%d banks, %d wrong] ", banks, wrong);
    ASSERT_EQ_INT(banks, 75);
    ASSERT(wrong <= 15);        /* one in ten thousand, for another compiler's rounding */
}

/* A made-up cube with a beam in each corner, pointing out of it, and two in its right
 * side. The corner beams' forward and up are not at right angles, as on some mods' ships. */
static const bc_ship_class_t *a_cube_with_corner_beams(void)
{
    static bc_ship_class_t cube;
    memset(&cube, 0, sizeof(cube));
    for (int i = 0; i < 10; i++) {
        bc_subsystem_def_t *ss = &cube.subsystems[cube.subsystem_count++];
        strcpy(ss->type, "phaser");
        ss->arc_centre = i < 8 ? (bc_vec3_t){ i & 1 ? 5.0f : -5.0f, i & 2 ? 5.0f : -5.0f, i & 4 ? 5.0f : -5.0f }
                               : (bc_vec3_t){ 5.0f, i == 8 ? 2.0f : -2.0f, 0.0f };
        ss->forward = i < 8 ? bc_vec3_normalize(ss->arc_centre) : (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
        ss->up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
        ss->length = ss->width = 0.02f;
        ss->arc_width[0] = ss->arc_height[0] = -0.78f;
        ss->arc_width[1] = ss->arc_height[1] = 0.78f;
    }
    return &cube;
}

/* How many beams of a cube hit first, and where the other ship then was from it: four
 * fights on an original host, two of them from the same places. */
TEST(slanted_banks_measure_as_on_the_original)
{
    static const struct { bc_vec3_t at; int beams; } FIGHT[] = {
        { { 500.0f, -56.0f, -96.0f }, 2 }, { { 500.0f, -60.0f, 73.0f }, 2 },
        { { 500.0f, -56.0f, -96.0f }, 2 }, { { 500.0f, 224.0f, 155.0f }, 3 } };
    const bc_ship_class_t *cube = a_cube_with_corner_beams();
    static bc_ship_state_t ship;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    for (int i = 0; i < 4; i++) {
        int beams = 0;
        for (int hp = 0; hp < cube->subsystem_count; hp++)
            beams += bc_combat_weapon_bears(&ship, cube, hp, FIGHT[i].at);
        ASSERT_EQ_INT(beams, FIGHT[i].beams);
    }
}

/* A forward longer than 1 widens the arc: up to where its share along the line to the
 * target falls below 1, the original finds the target straight ahead. */
TEST(a_long_forward_widens_the_arc)
{
    bc_ship_class_t cls = *a_cube_with_corner_beams();
    bc_subsystem_def_t *ss = &cls.subsystems[8];
    static bc_ship_state_t ship;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    ss->arc_centre = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    ss->arc_width[0] = -0.3f;
    ss->arc_width[1] = 0.3f;
    const bc_vec3_t aside = { 300.0f, 240.0f, 0.0f };
    ASSERT(!bc_combat_weapon_bears(&ship, &cls, 8, aside));
    ss->forward.x = 1.5f;
    ASSERT(bc_combat_weapon_bears(&ship, &cls, 8, aside));
}

/* The rule as it was before slanted banks had their own, good for right angles only. */
static bool bears_at_right_angles(const bc_subsystem_def_t *ss, bc_vec3_t local)
{
    const f32 pi = 3.14159265f;
    bc_vec3_t d = bc_vec3_sub(local, ss->arc_centre), right = bc_vec3_cross(ss->forward, ss->up);
    f32 width = atan2f(bc_vec3_dot(d, right), bc_vec3_dot(d, ss->forward));
    for (int side = 0; side < 2; side++) {
        bc_vec3_t from = bc_vec3_add(bc_vec3_scale(ss->forward, cosf(width) * ss->length),
                                     bc_vec3_scale(right, sinf(width) * ss->width));
        bc_vec3_t off = bc_vec3_sub(d, from);
        f32 height = atan2f(bc_vec3_dot(off, ss->up), bc_vec3_dot(off, bc_vec3_normalize(from)));
        if (width >= ss->arc_width[0] && width < ss->arc_width[1] &&
            height >= ss->arc_height[0] && height < ss->arc_height[1]) return true;
        width += width > 0.0f ? -pi : pi;
    }
    return false;
}

/* Of the game's own banks only three of the Cardassian stations are slanted enough to
 * tell, their forward and up 1 to 3.4 degrees off a right angle. */
TEST(no_other_bank_of_the_game_is_changed)
{
    static const char *const SLANTED[][2] = { { "CardStarbase", "Ventral Phaser 2" },
        { "CardStarbase", "Dorsal Phaser 2" }, { "CardOutpost", "Ventral Phaser 1" } };
    static bc_ship_state_t ship;
    int banks = 0, changed = 0;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = &g_reg.ships[i];
        for (int hp = 0; hp < cls->subsystem_count; hp++) {
            const bc_subsystem_def_t *ss = &cls->subsystems[hp];
            int other = 0;
            if (strcmp(ss->type, "phaser") != 0) continue;
            banks++;
            for (int way = 0; way < 4000; way++) {
                f32 up = 1.0f - (2.0f * (f32)way + 1.0f) / 4000.0f, turn = (f32)way * 2.3999632f;
                f32 flat = 60.0f * sqrtf(1.0f - up * up);
                bc_vec3_t at = { flat * cosf(turn), flat * sinf(turn), 60.0f * up };
                other += bc_combat_weapon_bears(&ship, cls, hp, at) != bears_at_right_angles(ss, at);
            }
            if (!other) continue;
            printf("[%s, %s: %d of 4000] ", cls->name, ss->name, other);
            bool known = false;
            for (int k = 0; k < 3; k++)
                known |= strcmp(cls->name, SLANTED[k][0]) == 0 && strcmp(ss->name, SLANTED[k][1]) == 0;
            ASSERT(known);
            changed++;
        }
    }
    ASSERT_EQ_INT(banks, 109);
    ASSERT_EQ_INT(changed, 3);
}

/* No arc of any weapon is empty. */
TEST(every_arc_holds_some_angles)
{
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = &g_reg.ships[i];
        for (int j = 0; j < cls->subsystem_count; j++) {
            const bc_subsystem_def_t *ss = &cls->subsystems[j];
            if (strcmp(ss->type, "phaser") != 0) continue;
            ASSERT(ss->arc_width[0] < ss->arc_width[1]);
            ASSERT(ss->arc_height[0] < ss->arc_height[1]);
        }
    }
}

/* The normal power setting halves a bank's max_damage. */
TEST(only_banks_that_point_at_the_target_fire)
{
    f32 second = 1.0f + BEAM_RISE;
    f32 bank = g_galaxy->subsystems[0].max_damage;
    for (int i = 0; i < g_galaxy->subsystem_count; i++)
        if (strcmp(g_galaxy->subsystems[i].type, "phaser") == 0)
            bank = g_galaxy->subsystems[i].max_damage;
    face_off(0, 30, 0);
    ASSERT(near(fire(second), bank * 0.5f, 5.0f));      /* one at a time */
    face_off(30, 0, 0);
    ASSERT(near(fire(second), bank * 0.5f, 5.0f));
    face_off(0, -30, 0);
    ASSERT(fire(second) == 0.0f);                       /* none to the rear */
}

/* A few ships fire everything they have. */
TEST(ships_without_single_fire_use_every_bank)
{
    static const u16 every_bank[] = { 12, 13, 14 };     /* hybrid and Kessok */
    for (int id = 1; id <= 15; id++) {
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, (u16)id);
        ASSERT(cls != NULL);
        bool every = false;
        for (int i = 0; i < 3; i++) every = every || every_bank[i] == id;
        ASSERT(cls->phasers_single == !every || id == 6);   /* 6 has no beams */
    }
    static bc_ship_class_t all;
    const bc_ship_class_t *galaxy = g_galaxy;
    face_off(0, 30, 0);
    f32 one = fire(1.0f + BEAM_RISE);
    all = *g_galaxy;
    all.phasers_single = false;
    g_galaxy = &all;
    face_off(0, 30, 0);
    f32 four = fire(1.0f + BEAM_RISE);
    g_galaxy = galaxy;
    ASSERT(near(four, 4 * one, 5.0f));
}

/* Measured on a stock server: a Sovereign 28 from a Galaxy does 75.1 nine times,
 * half a second apart, and 25.4 at the end. */
TEST(one_bank_does_what_it_did_on_a_stock_server)
{
    const bc_ship_class_t *galaxy = g_galaxy;
    face_off(0, 28, 0);
    g_galaxy = bc_registry_find_ship(&g_reg, 5);
    ASSERT(g_galaxy != NULL);
    bc_ship_init(&g_shooter, g_galaxy, 4, bc_make_ship_id(0), 0, 0);
    g_shooter.fwd = (bc_vec3_t){0, 1, 0};
    g_shooter.up = (bc_vec3_t){0, 0, 1};
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) g_shooter.phaser_charge[i] = 0.0f;
    g_shooter.phaser_charge[1] = 5.0f;
    set_clocks();
    g_shooter.phaser_drain[1] += 0.04f;         /* as it was that time */
    f32 total = 0.0f;
    int lumps = 0;
    for (int i = 0; i < 700; i++) {
        f32 damage = bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target,
                                                0.01f, NULL);
        if (damage <= 0.0f) continue;
        total += damage;
        if (++lumps <= 9) ASSERT(near(damage, 75.1f, 0.2f));
    }
    g_galaxy = galaxy;
    ASSERT_EQ_INT(lumps, 10);
    ASSERT(near(total, 9 * 75.1f + 25.4f, 8.0f));
}

/* When a bank is spent the next one takes over, with a beam of its own. */
TEST(the_next_bank_takes_over)
{
    face_off(0, 30, 0);
    f32 one = fire(1.0f + BEAM_RISE);
    face_off(0, 30, 0);
    f32 all = fire(4 * (5.0f + BC_BEAM_CHARGE_SEC) + 2.0f);
    ASSERT(all > 4 * 4.69f * one && all < 4 * 5.04f * one);
    ASSERT(!bc_combat_phasers_ready(&g_shooter, g_galaxy, &g_target));
}

/* A beam does nothing before it gets there, then its damage comes in lumps. */
TEST(damage_comes_every_half_second)
{
    face_off(0, 30, 0);
    f32 at[4];
    int lumps = 0;
    for (int i = 1; i <= 60 && lumps < 4; i++) {
        f32 hits[BC_MAX_PHASER_BANKS];
        f32 sum = 0.0f;
        f32 total = bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target,
                                               STEP, hits);
        for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) sum += hits[b];
        ASSERT(near(sum, total, 0.01f));
        if (total > 0.0f) at[lumps++] = (f32)i * STEP;
    }
    ASSERT_EQ_INT(lumps, 2);
    ASSERT(near(at[0], BEAM_RISE + 0.5f, 0.07f));
    ASSERT(near(at[1] - at[0], 0.5f, 0.07f));

    face_off(0, 30, 0);
    ASSERT(fire(BEAM_RISE - 0.05f) == 0.0f);
    ASSERT(fire(BEAM_RISE + 0.2f) > 0.0f);      /* the rest, on letting go */
}

/* A beam does whole lumps of half a second, however long the server's steps are, and
 * the rest is not lost. */
TEST(lumps_are_the_same_at_any_tick_rate)
{
    static const f32 steps[] = { 0.001f, 0.01f, STEP, 0.1f };
    f32 lump = 0.0f, bank = 0.0f;
    for (int i = 0; i < g_galaxy->subsystem_count; i++)
        if (strcmp(g_galaxy->subsystems[i].type, "phaser") == 0)
            bank = g_galaxy->subsystems[i].max_damage;
    lump = bank * 0.5f * BC_BEAM_DAMAGE_SEC;
    for (int s = 0; s < 4; s++) {
        face_off(0, 30, 0);
        int lumps = 0;
        for (f32 t = 0.0f; t < BEAM_RISE + 2.2f; t += steps[s]) {
            f32 damage = bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target,
                                                    steps[s], NULL);
            if (damage > 0.0f) {
                lumps++;
                ASSERT(near(damage, lump, 0.01f));
            }
        }
        ASSERT_EQ_INT(lumps, 4);
    }
}

/* Every bank has a clock that says when it may open fire, once in 0.33 s, and one by
 * which it is discharged, in steps of 0.33 s. They start anywhere. */
TEST(banks_keep_time_by_clocks_of_their_own)
{
    /* When it opens fire: no charge is lost before, and the lump comes later. */
    f32 first[2];
    for (int late = 0; late < 2; late++) {
        face_off(0, 30, 0);
        for (int i = 0; i < BC_MAX_PHASER_BANKS; i++)
            if (late) g_shooter.phaser_look[i] = 0.0f;
        f32 t = 0.0f;
        while (t < 3.0f && bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target,
                                                      0.01f, NULL) <= 0.0f)
            t += 0.01f;
        first[late] = t;
    }
    /* The bank that fired last is asked twice in a round, so it waits half as long. */
    ASSERT(near(first[1] - first[0], 0.5f * BC_BEAM_STEP_SEC, 0.015f));

    /* How long it lasts: 15 whole steps, and up to one more. */
    f32 spent[2];
    for (int late = 0; late < 2; late++) {
        face_off(0, 30, 0);
        for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
            if (i != 1) g_shooter.phaser_charge[i] = 0.0f;
            g_shooter.phaser_drain[i] = late ? 0.32f : 0.30f;
        }
        spent[late] = 0.0f;
        for (int i = 0; i < 700; i++)
            spent[late] += bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target,
                                                      0.01f, NULL);
        ASSERT(g_shooter.phaser_charge[1] == 0.0f);
    }
    f32 second = spent[0] / 4.71f;              /* first loss at 0.36 s */
    ASSERT(near(spent[1] / second, 5.02f, 0.03f));  /* at 0.67 s, not at 0.34 */

    /* One step takes 0.33 off the charge at once. */
    face_off(0, 30, 0);
    f32 charge = 5.0f;
    int steps = 0;
    for (int i = 0; i < 100; i++) {
        bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, 0.01f, NULL);
        f32 now = g_shooter.phaser_charge[g_shooter.phaser_last];
        if (now == charge) continue;
        ASSERT(near(charge - now, 0.33f, 0.001f));
        charge = now;
        steps++;
    }
    ASSERT_EQ_INT(steps, 2);

    /* The clocks a server starts with are spread over the step. */
    f32 low = 1.0f, high = 0.0f;
    for (int n = 0; n < 50; n++) {
        bc_ship_shuffle_clocks(&g_shooter);
        for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
            f32 look = g_shooter.phaser_look[i], drain = g_shooter.phaser_drain[i];
            ASSERT(look >= 0.0f && look <= BC_BEAM_STEP_SEC);
            ASSERT(drain >= 0.0f && drain <= BC_BEAM_STEP_SEC);
            low = fminf(low, fminf(look, drain));
            high = fmaxf(high, fmaxf(look, drain));
        }
    }
    ASSERT(low < 0.02f && high > BC_BEAM_STEP_SEC - 0.02f);
}

TEST(range_power_setting_and_wear_weaken_phasers)
{
    f32 second = 1.0f + BEAM_RISE;
    face_off(0, 30, 0);
    f32 near_by = fire(second);
    face_off(0, 121, 0); /* max_damage_distance 60, banks 1.3 forward */
    ASSERT(near(fire(second), near_by * 0.5f, near_by * 0.02f));

    face_off(0, 30, 0);
    g_shooter.phaser_level = 0;
    ASSERT(near(fire(second), near_by * 0.5f, near_by * 0.01f));
    ASSERT(g_shooter.phaser_charge[0] >= 0.0f);
    face_off(0, 30, 0);
    g_shooter.phaser_level = 2;
    ASSERT(near(fire(second), near_by, near_by * 0.01f));

    face_off(0, 30, 0);
    for (int i = 0; i < g_galaxy->subsystem_count; i++)
        if (strcmp(g_galaxy->subsystems[i].type, "phaser") == 0)
            g_shooter.subsystem_hp[i] *= 0.9f;
    ASSERT(near(fire(second), near_by * 0.9f, near_by * 0.01f));
}

/* 700 from the bank: a Galaxy's banks sit some 1.3 forward. */
TEST(a_beam_starts_only_within_the_maximum_range)
{
    face_off(0, 699, 0);
    ASSERT(fire(1.5f) > 0.0f);
    face_off(0, 703, 0);
    ASSERT(fire(1.5f) == 0.0f);

    /* One that fires already goes on beyond. */
    face_off(0, 699, 0);
    for (int i = 0; i < 90; i++)
        bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, STEP, NULL);
    g_target.pos.y = 900.0f;
    f32 beyond = 0.0f;
    for (int i = 0; i < 30; i++)
        beyond += bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, STEP, NULL);
    ASSERT(beyond > 0.0f);
}

TEST(a_beam_is_no_longer_than_the_maximum_range)
{
    bc_vec3_t from = {0, 1.3f, 0};
    ASSERT(bc_combat_beam_reaches(from, (bc_vec3_t){0, 701.2f, 0}));
    ASSERT(!bc_combat_beam_reaches(from, (bc_vec3_t){0, 701.4f, 0}));
}

TEST(a_power_plant_all_but_gone_feeds_no_beam)
{
    int entry = g_galaxy->ser_list.reactor_entry_idx;
    ASSERT(entry >= 0);
    const bc_ss_entry_t *reactor = &g_galaxy->ser_list.entries[entry];
    f32 short_of = 1.0f / g_galaxy->power_output; /* the condition that gives 1 */

    face_off(0, 30, 0);
    g_shooter.subsystem_hp[reactor->hp_index] = reactor->max_condition * short_of * 1.1f;
    ASSERT(fire(1.5f) > 0.0f);
    face_off(0, 30, 0);
    g_shooter.subsystem_hp[reactor->hp_index] = reactor->max_condition * short_of * 0.9f;
    ASSERT(fire(1.5f) == 0.0f);
    /* At low power a bank asks for less. */
    face_off(0, 30, 0);
    g_shooter.subsystem_hp[reactor->hp_index] = reactor->max_condition * short_of * 0.9f;
    g_shooter.phaser_level = 0;
    ASSERT(fire(1.5f) > 0.0f);
}

TEST(banks_fire_until_their_charge_is_gone)
{
    face_off(0, 30, 0);
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++)
        if (i != 1) g_shooter.phaser_charge[i] = 0.0f;
    f32 total = 0;
    for (int i = 0; i < 300; i++)
        total += bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, STEP,
                                            NULL);
    /* 5 charge at 1 a second, of which the beam's growing takes 0.25 */
    face_off(0, 30, 0);
    f32 second = fire(1.0f + BEAM_RISE);
    ASSERT(near(total, second * 4.75f, second * 0.05f));

    /* Below min_firing_charge (3) a bank does not start again... */
    set_clocks();
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) g_shooter.phaser_charge[i] = 2.9f;
    ASSERT(fire(1.0f) == 0.0f);
    /* ...and from there on it does. */
    set_clocks();
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) g_shooter.phaser_charge[i] = 3.0f;
    ASSERT(fire(1.0f) > 0.0f);
}

/* The original lets every bank discharge alike, whatever its property says. Stock's all say
 * 1; mods write 150 or 200, and their beams last as long as any. */
TEST(the_discharge_rate_of_a_ship_changes_no_beam)
{
    static bc_ship_class_t modded;
    const bc_ship_class_t *galaxy = g_galaxy;
    face_off(0, 30, 0);
    f32 stock = fire(3.0f);

    modded = *galaxy;
    for (int i = 0; i < modded.subsystem_count; i++)
        if (strcmp(modded.subsystems[i].type, "phaser") == 0)
            modded.subsystems[i].discharge_rate = 200.0f;
    face_off(0, 30, 0);
    g_galaxy = &modded;
    f32 with200 = fire(3.0f);
    g_galaxy = galaxy;
    ASSERT(stock > 0.0f);
    ASSERT(near(with200, stock, 0.001f));
}

/* A bank that recharges fast and bears alone, as a mod's ship may have one. Its fifth step of
 * charge fills it, and is due as it looks for the fifth time whether it can fire. It looks
 * first, so if both fall into one frame it waits a step more: about every other time. Charged
 * by another clock it hardly ever did, and got in a volley more in 18 s. Whatever the server's
 * own step: one of which ten are a step of the bank's clock must not lock the two together. */
static void refires_of_a_quick_bank(f32 dt, int *whole_out, int *waited_out, bool *in_range)
{
    static bc_ship_class_t quick;
    const bc_ship_class_t *galaxy = g_galaxy;
    quick = *galaxy;
    int phasers = 0;
    for (int i = 0; i < quick.subsystem_count; i++) {
        bc_subsystem_def_t *ss = &quick.subsystems[i];
        if (strcmp(ss->type, "phaser") != 0) continue;
        ss->max_charge = ss->min_firing_charge = 1.0f;
        ss->recharge_rate = phasers++ ? 0.0f : 0.5f;    /* the others fire once */
    }
    quick.phasers_single = false;
    face_off(0, 30, 0);
    int bank = 0;
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) g_shooter.phaser_charge[i] = i == bank;

    int ended = -1, whole = 0, waited = 0;
    bool was = false;
    *in_range = true;
    for (int frame = 0; (f32)frame * dt < 350.0f; frame++) {
        bc_combat_phaser_hold_tick(&g_shooter, &quick, &g_target, dt, NULL);
        bc_combat_charge_step(&g_shooter, &quick, 1.0f, 0.0f);
        bool fires = g_shooter.phaser_firing[bank];
        if (was && !fires) ended = frame;
        if (!was && fires && ended >= 0) {
            f32 rest = (f32)(frame - ended) * dt;
            if (rest < 5 * BC_BEAM_STEP_SEC - 2 * dt || rest > 6 * BC_BEAM_STEP_SEC + 2 * dt)
                *in_range = false;
            whole++;
            if (rest > 5.5f * BC_BEAM_STEP_SEC) waited++;
        }
        was = fires;
    }
    *whole_out = whole;
    *waited_out = waited;
}

TEST(a_bank_recharges_by_the_clock_that_drained_it)
{
    static const f32 step[] = { 1.0f / 64.0f, 0.033f };   /* a picture, a tick of ours */
    for (int i = 0; i < 2; i++) {
        int whole = 0, waited = 0;
        bool in_range = false;
        refires_of_a_quick_bank(step[i], &whole, &waited, &in_range);
        ASSERT(in_range);
        ASSERT(whole >= 96 && whole <= 106);
        ASSERT(waited > whole / 4 && waited < whole * 3 / 4);
    }
}

/* A captain's ship charges itself: holding its phasers on something out of reach must
 * not charge them a second time. */
TEST(a_ship_that_charges_itself_is_not_charged_by_holding)
{
    f32 charge[2];
    for (int held = 0; held < 2; held++) {
        face_off(0, 3000, 0);
        for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) g_shooter.phaser_charge[b] = 0.0f;
        for (int i = 0; i < 150; i++) {
            if (held)
                bc_combat_phaser_hold_own_tick(&g_shooter, g_galaxy, &g_target, 0.033f);
            bc_combat_charge_own_tick(&g_shooter, g_galaxy, 1.0f, 0.033f);
        }
        charge[held] = g_shooter.phaser_charge[0];
    }
    ASSERT(charge[0] > 0.0f);
    ASSERT(fabsf(charge[1] - charge[0]) < 0.001f);
}

/* Past the distance that does full damage, the original measures to the bubble the beam
 * meets, not to the point aimed at inside it, so it does more. */
TEST(falloff_is_measured_to_what_the_beam_meets)
{
    face_off(0, 150, 0);
    f32 to_aim = fire(3.0f);
    ASSERT(to_aim > 0.0f);
    face_off(0, 150, 0);
    bc_combat_phaser_reaches(&g_shooter, g_galaxy, &g_target, g_galaxy);
    int bank = 0;
    while (bank < BC_MAX_PHASER_BANKS && g_shooter.phaser_reach[bank] <= 0.0f) bank++;
    ASSERT(bank < BC_MAX_PHASER_BANKS);
    ASSERT(g_shooter.phaser_reach[bank] < 149.0f);
    f32 to_surface = fire(3.0f);
    ASSERT(to_surface > to_aim * 1.005f);
    ASSERT(to_surface < to_aim * 1.15f);
}

/* A ship in the way takes the beam, and the distance is the one to it. */
TEST(a_ship_in_the_way_is_measured_by_its_own_distance)
{
    face_off(0, 150, 0);
    bc_combat_phaser_reaches(&g_shooter, g_galaxy, &g_target, g_galaxy);
    int bank = 0;
    while (bank < BC_MAX_PHASER_BANKS && g_shooter.phaser_reach[bank] <= 0.0f) bank++;
    ASSERT(bank < BC_MAX_PHASER_BANKS);
    f32 far_reach = g_shooter.phaser_reach[bank];
    /* Within the rated distance it does all a bank can, so more than at the far ship */
    f32 near = bc_combat_phaser_carried(&g_shooter, g_galaxy, bank, 100.0f, 150.0f, 20.0f);
    ASSERT(near > 150.0f);
    /* The same distance changes nothing */
    f32 same = bc_combat_phaser_carried(&g_shooter, g_galaxy, bank, 100.0f, 150.0f, far_reach);
    ASSERT(fabsf(same - 100.0f) < 0.01f);
    /* Twice as far is half as much */
    f32 farther = bc_combat_phaser_carried(&g_shooter, g_galaxy, bank, 100.0f, 150.0f,
                                           far_reach * 2.0f);
    ASSERT(fabsf(farther - 50.0f) < 0.01f);
}

TEST(firing_banks_do_not_recharge)
{
    face_off(0, 30, 0);
    for (int i = 0; i < 30; i++)
        bc_combat_phaser_hold_tick(&g_shooter, g_galaxy, &g_target, STEP, NULL);
    f32 before[BC_MAX_PHASER_BANKS];
    memcpy(before, g_shooter.phaser_charge, sizeof(before));
    bc_combat_charge_tick(&g_shooter, g_galaxy, 1.0f, 1.0f);
    int drained = 0;
    for (int i = 0; i < 8; i++) {
        if (before[i] >= 5.0f) continue;
        drained++;
        ASSERT(g_shooter.phaser_charge[i] == before[i]);
    }
    ASSERT_EQ_INT(drained, 1);

    bc_combat_phaser_release(&g_shooter, NULL, NULL, NULL);
    ASSERT_EQ_INT(g_shooter.phaser_target_id, -1);
    bc_combat_charge_tick(&g_shooter, g_galaxy, 1.0f, 1.0f);
    for (int i = 0; i < 8; i++)
        if (before[i] < 5.0f) ASSERT(g_shooter.phaser_charge[i] > before[i]);
}

TEST(disabled_or_cloaked_phasers_do_not_fire)
{
    for (int worn = 0; worn < 2; worn++) {      /* to just above and just below */
        face_off(0, 30, 0);
        for (int i = 0; i < g_galaxy->subsystem_count; i++) {
            const bc_subsystem_def_t *ss = &g_galaxy->subsystems[i];
            if (strcmp(ss->type, "phaser") != 0) continue;
            ASSERT(ss->disabled_pct > 0.1f);
            g_shooter.subsystem_hp[i] =
                ss->max_condition * (ss->disabled_pct + (worn ? -0.01f : 0.01f));
        }
        ASSERT((fire(1.5f) > 0.0f) == (worn == 0));
    }

    face_off(0, 30, 0);
    g_shooter.cloak_state = BC_CLOAK_CLOAKED;
    ASSERT(fire(1.5f) == 0.0f);
}

/* === Torpedoes === */

static int g_hits;
static f32 g_radius;
static bc_vec3_t g_aim, g_ship_vel, g_ship_accel;
static bool g_cloaked;
static f32 g_clock;
static int g_away;              /* the target is in another place */
static f32 g_back_at;           /* until then, if above 0 */

static bc_vec3_t ship_at(const bc_vec3_t *start)
{
    bc_vec3_t gained = bc_vec3_scale(g_ship_accel, 0.5f * g_clock);
    return bc_vec3_add(*start, bc_vec3_scale(bc_vec3_add(g_ship_vel, gained), g_clock));
}

static bool find_target(i32 id, bc_vec3_t aim, bc_torpedo_target_t *out, void *user)
{
    (void)id; (void)aim;
    out->point = ship_at((bc_vec3_t *)user);
    out->vel = g_ship_vel;
    out->accel = g_ship_accel;
    out->cloaked = g_cloaked;
    out->place = g_away && (g_back_at <= 0.0f || g_clock < g_back_at) ? 1 : 0;
    return true;
}

/* A ship of radius 3 */
static bool meet(int slot, i32 own, u8 place, bc_vec3_t from, bc_vec3_t to, i32 *id, bc_vec3_t *point,
                 void *user)
{
    (void)slot; (void)own; (void)place; (void)from;
    *id = 2;
    *point = to;
    return bc_vec3_dist(to, ship_at((bc_vec3_t *)user)) < 3.0f;
}

static f32 g_left;      /* damage the next hit leaves the torpedo */

static f32 on_hit(const bc_torpedo_t *t, i32 id, bc_vec3_t point, void *user)
{
    (void)id; (void)point; (void)user;
    g_hits++;
    g_radius = t->damage_radius;
    g_aim = t->aim;
    f32 left = g_left;
    g_left = 0.0f;
    return left;
}

/* Fire along +Y at speed 15 and return the seconds until the torpedo is gone. */
static f32 fly(bc_vec3_t at, f32 lifetime, f32 guidance)
{
    static bc_torpedo_mgr_t mgr;
    bc_projectile_def_t kind;
    bc_torpedo_target_t target = { at, g_ship_vel, g_ship_accel, false };
    memset(&kind, 0, sizeof(kind));
    kind.damage = 600.0f;
    kind.damage_radius_factor = 0.15f;
    kind.lifetime = lifetime;
    kind.guidance_lifetime = guidance;
    kind.max_angular_accel = 0.3f;
    bc_torpedo_mgr_init(&mgr);
    g_hits = 0;
    g_clock = 0.0f;
    bc_torpedo_spawn(&mgr, &kind, 0, 2, (bc_vec3_t){1, 2, 3}, &target,
                     (bc_vec3_t){0, 0, 0}, (bc_vec3_t){0, 1, 0}, 15.0f);
    while (mgr.count > 0 && g_clock < 90.0f) {
        bc_torpedo_tick(&mgr, STEP, find_target, meet, on_hit, &at);
        g_clock += STEP;
    }
    return g_clock;
}

/* Where a fast torpedo that steers for a moment only comes in on a ship ahead and to the
 * side: how far aside of the ship's middle, for this length of a tick. */
static f32 g_aside, g_longest;

static bool meet_line(int slot, i32 own, u8 place, bc_vec3_t from, bc_vec3_t to, i32 *id, bc_vec3_t *point,
                      void *user)
{
    bc_vec3_t ship = *(bc_vec3_t *)user, way = bc_vec3_sub(to, from);
    f32 long_ = bc_vec3_len(way);
    (void)slot; (void)own; (void)place;
    if (long_ > g_longest) g_longest = long_;
    for (int i = 0; i <= 200; i++) {
        *point = bc_vec3_add(from, bc_vec3_scale(way, (f32)i / 200.0f));
        if (bc_vec3_dist(*point, ship) < 3.0f) {
            *id = 2;
            g_aside = point->x - ship.x;
            return true;
        }
    }
    return false;
}

static f32 brief_aside(f32 tick, f32 steers)
{
    static bc_torpedo_mgr_t mgr;
    bc_vec3_t at = { -12, 18, 0 };
    bc_projectile_def_t kind;
    bc_torpedo_target_t target = { at, { 0, 0, 0 }, { 0, 0, 0 }, false };
    memset(&kind, 0, sizeof(kind));
    kind.damage = 100.0f;
    kind.guidance_lifetime = steers;
    kind.max_angular_accel = 12.0f;
    g_ship_vel = g_ship_accel = (bc_vec3_t){ 0, 0, 0 };
    g_cloaked = false;
    g_clock = g_longest = g_left = 0.0f;
    g_hits = 0;
    g_aside = -99.0f;
    bc_torpedo_mgr_init(&mgr);
    bc_torpedo_spawn(&mgr, &kind, 0, 2, (bc_vec3_t){ 0, 0, 0 }, &target,
                     (bc_vec3_t){ 0, 0, 0 }, (bc_vec3_t){ 0, 1, 0 }, 120.0f);
    for (int i = 0; i < 4000 && mgr.count > 0; i++)
        bc_torpedo_tick(&mgr, tick, find_target, meet_line, on_hit, &at);
    return g_aside;
}

/* It flies along the nose for a bit before it has turned, and so comes in from further
 * aside than one that turns at once; and how long a tick is makes no difference. */
TEST(a_brief_torpedo_is_steered_in_fine_steps)
{
    static const f32 ticks[] = { 0.004f, 0.01f, 1.0f / 64.0f, 1.0f / 30.0f, 0.05f, 0.1f };
    f32 turned_at_once = 3.0f * 12.0f / bc_vec3_len((bc_vec3_t){ 12, 18, 0 });
    f32 fine = brief_aside(0.033f, 0.12f);
    ASSERT_EQ_INT(g_hits, 1);
    ASSERT(fine > turned_at_once + 0.06f);
    for (size_t i = 0; i < sizeof(ticks) / sizeof(ticks[0]); i++) {
        ASSERT(near(brief_aside(ticks[i], 0.12f), fine, 0.01f));
        ASSERT_EQ_INT(g_hits, 1);
    }
    /* One the size of the game's own is steered a tick at a time, as ever, and looked
     * along in pieces of the tick. */
    brief_aside(0.033f, 6.0f);
    ASSERT(near(g_longest, 120.0f * 0.033f / 3.0f, 0.001f));
}

/* Every step is looked along: a small ship in the way of the first moments is met. */
TEST(a_brief_torpedo_meets_what_is_on_its_way)
{
    static bc_torpedo_mgr_t mgr;
    bc_vec3_t near_by = { 0, 3.2f, 0 };
    bc_projectile_def_t kind;
    bc_torpedo_target_t target = { near_by, { 0, 0, 0 }, { 0, 0, 0 }, false };
    memset(&kind, 0, sizeof(kind));
    kind.damage = 100.0f;
    kind.guidance_lifetime = 0.12f;
    kind.max_angular_accel = 9.0f;
    bc_torpedo_mgr_init(&mgr);
    bc_torpedo_spawn(&mgr, &kind, 0, 2, (bc_vec3_t){ 0, 0, 0 }, &target,
                     (bc_vec3_t){ 0, -20, 0 }, (bc_vec3_t){ 0, 1, 0 }, 800.0f);
    g_hits = 0;
    bc_torpedo_tick(&mgr, 0.033f, find_target, meet_line, on_hit, &near_by);
    ASSERT_EQ_INT(g_hits, 1);       /* 26 on in the tick, and past it by the end */
    ASSERT(g_longest > 12.0f);
    ASSERT_EQ_INT(mgr.count, 0);
}

/* None of the game's own torpedoes takes the fine steps. */
TEST(no_torpedo_of_the_game_is_brief)
{
    static bc_game_registry_t reg;
    int guided = 0;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    ASSERT(reg.projectile_count > 0);
    for (int i = 0; i < reg.projectile_count; i++) {
        const bc_projectile_def_t *kind = &reg.projectiles[i];
        guided += kind->guidance_lifetime > 0.0f && kind->max_angular_accel > 0.0f;
        ASSERT(!bc_torpedo_is_brief(kind));
    }
    ASSERT(guided > 0);
}

/* A shot is looked along in small pieces: it cannot jump over a small ship between two
 * ticks, and ends where one step would have taken it. */
TEST(a_fast_shot_is_not_moved_a_whole_tick_at_once)
{
    static bc_torpedo_mgr_t mgr;
    bc_vec3_t far_off = { 0, 500.0f, 0 };
    bc_projectile_def_t kind;
    memset(&kind, 0, sizeof(kind));
    kind.damage = 100.0f;
    g_ship_vel = g_ship_accel = (bc_vec3_t){ 0, 0, 0 };
    g_longest = g_clock = 0.0f;
    bc_torpedo_mgr_init(&mgr);
    bc_torpedo_spawn(&mgr, &kind, 0, -1, (bc_vec3_t){ 0, 0, 0 }, NULL,
                     (bc_vec3_t){ 0, 0, 0 }, (bc_vec3_t){ 0, 1, 0 }, 100.0f);
    bc_torpedo_tick(&mgr, 0.033f, find_target, meet_line, on_hit, &far_off);
    ASSERT(g_longest <= 100.0f * BC_TORPEDO_FINE_STEP + 0.001f);
    ASSERT(near(mgr.torpedoes[0].pos.y, 3.3f, 0.001f));
}

/* What gets through a shield is carried on: the torpedo hits again, its blast
 * smaller by the same share as its damage. */
TEST(torpedo_with_damage_left_flies_on)
{
    g_ship_vel = (bc_vec3_t){ 0, 0, 0 };
    g_cloaked = false;
    g_left = 150.0f;
    fly((bc_vec3_t){0, 60, 0}, 0.0f, 7.0f);
    ASSERT_EQ_INT(g_hits, 2);
    ASSERT(near(g_radius, 0.0375f, 0.001f));
}

TEST(guided_torpedo_flies_on_after_its_guidance_ends)
{
    g_ship_vel = (bc_vec3_t){ 0, 0, 0 };
    g_cloaked = false;
    f32 t = fly((bc_vec3_t){0, 180, 0}, 0.0f, 7.0f); /* guided for 8.75 s */
    ASSERT_EQ_INT(g_hits, 1);
    ASSERT(near(t, 11.8f, 0.2f));
    ASSERT(near(g_radius, 0.15f, 0.001f));
    ASSERT(g_aim.x == 1.0f && g_aim.y == 2.0f && g_aim.z == 3.0f);
}

static bool still_target(i32 id, bc_vec3_t aim, bc_torpedo_target_t *out, void *user)
{
    (void)id; (void)aim;
    *out = (bc_torpedo_target_t){ .point = *(const bc_vec3_t *)user };
    return true;
}

/* One step of a torpedo flying along +Y at a target this far off its line, in radians. The
 * original's single-precision arc cosine reads nought below about 0.00025. */
static bool off_at_400(f32 off)
{
    static bc_torpedo_mgr_t mgr;
    bc_projectile_def_t kind = {0};
    kind.max_angular_accel = 0.5f;
    kind.guidance_lifetime = 6.0f;
    kind.lifetime = 30.0f;
    bc_torpedo_mgr_init(&mgr);
    g_ship_vel = g_ship_accel = (bc_vec3_t){ 0, 0, 0 };
    const bc_vec3_t aim = { sinf(off) * 400.0f, cosf(off) * 400.0f, 0.0f };
    bc_torpedo_target_t target = { .point = aim };
    const int i = bc_torpedo_spawn(&mgr, &kind, 0, 1, (bc_vec3_t){ 0, 0, 0 }, &target,
                                   (bc_vec3_t){ 0, 0, 0 }, (bc_vec3_t){ 0, 1, 0 }, 20.0f);
    bc_torpedo_tick(&mgr, 1.0f / 64.0f, still_target, NULL, NULL, (void *)&aim);
    return mgr.torpedoes[i].dir.x != 0.0f;
}

TEST(a_torpedo_stops_turning_where_the_original_does)
{
    ASSERT(!off_at_400(0.0002f));
    ASSERT(off_at_400(0.0004f));
}

TEST(guided_torpedo_turns_to_its_target)
{
    fly((bc_vec3_t){25, 60, 0}, 0.0f, 7.0f); /* 23 degrees off */
    ASSERT_EQ_INT(g_hits, 1);
    g_cloaked = true;                        /* flies to where it was */
    fly((bc_vec3_t){25, 60, 0}, 0.0f, 7.0f);
    ASSERT_EQ_INT(g_hits, 1);
    g_cloaked = false;
}

/* As the original looks its target up only where it flies itself: with the target
 * warped away it flies on straight, and steers again if the target comes back. */
TEST(a_torpedo_does_not_steer_into_another_place)
{
    g_ship_vel = (bc_vec3_t){ 0, 0, 0 };
    g_away = 1;
    fly((bc_vec3_t){25, 60, 0}, 8.0f, 7.0f);
    ASSERT_EQ_INT(g_hits, 0);
    g_back_at = 1.0f;
    fly((bc_vec3_t){25, 60, 0}, 8.0f, 7.0f);
    ASSERT_EQ_INT(g_hits, 1);
    g_away = 0;
    g_back_at = 0.0f;
}

TEST(torpedoes_lead_a_moving_target)
{
    g_ship_vel = (bc_vec3_t){ 5, 0, 0 };
    fly((bc_vec3_t){0, 60, 0}, 0.0f, 7.0f);
    ASSERT_EQ_INT(g_hits, 1);
    fly((bc_vec3_t){0, 60, 0}, 8.0f, 0.0f);  /* cannot steer: set off ahead of it */
    ASSERT_EQ_INT(g_hits, 1);
    g_ship_vel = (bc_vec3_t){ 0, 0, 0 };
}

/* The original allows for the target's acceleration too. */
TEST(torpedoes_lead_a_target_that_speeds_up)
{
    g_ship_accel = (bc_vec3_t){ 1.5f, 0, 0 };    /* 12 aside when it gets there */
    fly((bc_vec3_t){0, 60, 0}, 8.0f, 0.0f);
    ASSERT_EQ_INT(g_hits, 1);
    g_ship_accel = (bc_vec3_t){ 0, 0, 0 };
}

TEST(torpedoes_do_not_fly_for_ever)
{
    ASSERT(near(fly((bc_vec3_t){0, -5000, 0}, 0.0f, 7.0f),
                BC_TORPEDO_LIFETIME_SEC, 0.2f));
    ASSERT_EQ_INT(g_hits, 0);
    ASSERT(near(fly((bc_vec3_t){0, -5000, 0}, 8.0f, 0.0f), 8.0f, 0.2f));
}

/* The tube's own direction and the ship's speed add up. */
TEST(torpedoes_leave_from_their_tube)
{
    face_off(0, 30, 0);
    g_shooter.speed = 5.0f;
    g_shooter.fwd = (bc_vec3_t){ 1, 0, 0 };
    int ahead = 0, astern = 0;
    for (int i = 0; i < g_galaxy->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &g_galaxy->subsystems[i];
        if (strcmp(ss->type, "torpedo_tube") != 0) continue;
        bc_vec3_t pos;
        f32 speed;
        bc_combat_torpedo_launch(&g_shooter, g_galaxy, g_shooter.subsys_obj_id[i],
                                 19.0f, &pos, &speed);
        ASSERT(near(pos.x, ss->position.y, 0.001f));
        ASSERT(near(pos.y, -ss->position.x, 0.001f));
        if (near(speed, 24.0f, 0.01f)) ahead++;
        if (near(speed, 14.0f, 0.01f)) astern++;
    }
    ASSERT_EQ_INT(ahead, 4);
    ASSERT_EQ_INT(astern, 2);
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(phaser_group_is_told_from_the_others);
    RUN(banks_are_chosen_by_the_point_aimed_at);
    RUN(lower_banks_fire_downwards);
    RUN(every_bank_hits_what_it_does_on_the_original);
    RUN(slanted_banks_measure_as_on_the_original);
    RUN(a_long_forward_widens_the_arc);
    RUN(no_other_bank_of_the_game_is_changed);
    RUN(every_arc_holds_some_angles);
    RUN(only_banks_that_point_at_the_target_fire);
    RUN(ships_without_single_fire_use_every_bank);
    RUN(one_bank_does_what_it_did_on_a_stock_server);
    RUN(the_next_bank_takes_over);
    RUN(damage_comes_every_half_second);
    RUN(lumps_are_the_same_at_any_tick_rate);
    RUN(banks_keep_time_by_clocks_of_their_own);
    RUN(range_power_setting_and_wear_weaken_phasers);
    RUN(a_beam_starts_only_within_the_maximum_range);
    RUN(a_beam_is_no_longer_than_the_maximum_range);
    RUN(a_power_plant_all_but_gone_feeds_no_beam);
    RUN(banks_fire_until_their_charge_is_gone);
    RUN(the_discharge_rate_of_a_ship_changes_no_beam);
    RUN(a_bank_recharges_by_the_clock_that_drained_it);
    RUN(a_ship_that_charges_itself_is_not_charged_by_holding);
    RUN(firing_banks_do_not_recharge);
    RUN(disabled_or_cloaked_phasers_do_not_fire);
    RUN(a_fast_shot_is_not_moved_a_whole_tick_at_once);
    RUN(torpedo_with_damage_left_flies_on);
    RUN(guided_torpedo_flies_on_after_its_guidance_ends);
    RUN(guided_torpedo_turns_to_its_target);
    RUN(a_torpedo_stops_turning_where_the_original_does);
    RUN(a_brief_torpedo_is_steered_in_fine_steps);
    RUN(a_brief_torpedo_meets_what_is_on_its_way);
    RUN(no_torpedo_of_the_game_is_brief);
    RUN(a_torpedo_does_not_steer_into_another_place);
    RUN(torpedoes_lead_a_moving_target);
    RUN(torpedoes_lead_a_target_that_speeds_up);
    RUN(torpedoes_do_not_fly_for_ever);
    RUN(torpedoes_leave_from_their_tube);
    RUN(falloff_is_measured_to_what_the_beam_meets);
    RUN(a_ship_in_the_way_is_measured_by_its_own_distance);
TEST_MAIN_END()
