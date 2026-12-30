/* Lines that pass close by the hulls, where our answer hangs on very little, for the
 * original to answer (the pilot's survey 6 format), and our own answers to such lines.
 *
 *   hull_graze pick 400 > lines.txt      400 such lines for every ship, from 15 away
 *   hull_graze trace < answers.txt       species, from, to, the original's answer
 *                                        and ours: a part of the line, or - for none
 *
 * Built beside the server's objects:
 *   gcc -std=c11 -O2 -Iinclude -Isrc tools/hull_graze.c build/src/shared/*\/*.o -lm
 */
#include "openbc/hull.h"
#include "openbc/movement.h"
#include "openbc/ship_data.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AWAY    15.0f       /* where the lines start, as the pilot's do */
#define NUDGE   0.02f       /* a shift of a cell or two across the line */
#define APART   0.2f        /* hit points this far apart are another answer */

static bc_game_registry_t g_reg;
static unsigned g_seed = 1;

static f32 between(f32 low, f32 high)
{
    g_seed = g_seed * 1103515245u + 12345u;
    return low + (high - low) * (f32)((g_seed >> 16) & 0x7fff) / 32767.0f;
}

/* How far along the line the hull is met, or -1. */
static f32 met(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to)
{
    bc_vec3_t at;
    if (!bc_hull_trace(cls, from, to, &at)) return -1.0f;
    return bc_vec3_dist(from, at) / bc_vec3_dist(from, to);
}

static bool grazes(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to)
{
    bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(to, from));
    bc_vec3_t up = fabsf(way.z) < 0.9f ? (bc_vec3_t){ 0, 0, 1 } : (bc_vec3_t){ 1, 0, 0 };
    bc_vec3_t side = bc_vec3_normalize(bc_vec3_cross(way, up));
    bc_vec3_t over = bc_vec3_cross(side, way);
    f32 here = met(cls, from, to), len = bc_vec3_dist(from, to);
    for (int i = 0; i < 4; i++) {
        bc_vec3_t by = bc_vec3_scale(i < 2 ? side : over, i % 2 ? -NUDGE : NUDGE);
        f32 there = met(cls, bc_vec3_add(from, by), bc_vec3_add(to, by));
        if ((here < 0) != (there < 0)) return true;
        if (here >= 0 && fabsf(here - there) * len > APART) return true;
    }
    return false;
}

static void pick(int each)
{
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        if (cls->species_id < 1 || cls->species_id > 15 || !cls->hull.known) continue;
        bc_vec3_t low = cls->hull.low, high = cls->hull.high;
        int found = 0;
        for (long tries = 0; found < each && tries < 4000000; tries++) {
            bc_vec3_t to = { between(low.x, high.x), between(low.y, high.y),
                             between(low.z, high.z) };
            f32 up = between(-1.0f, 1.0f), turn = between(0.0f, 6.2831853f);
            f32 flat = sqrtf(1.0f - up * up);
            bc_vec3_t from = { to.x + AWAY * flat * cosf(turn),
                               to.y + AWAY * flat * sinf(turn), to.z + AWAY * up };
            if (!grazes(cls, from, to)) continue;
            printf("%d %.4f %.4f %.4f %.4f %.4f %.4f\n", cls->species_id,
                   from.x, from.y, from.z, to.x, to.y, to.z);
            found++;
        }
        fprintf(stderr, "%s: %d lines\n", cls->name, found);
    }
}

static void trace(void)
{
    int species;
    bc_vec3_t from, to;
    char theirs[16];
    while (scanf("%d %f %f %f %f %f %f %15s", &species, &from.x, &from.y, &from.z,
                 &to.x, &to.y, &to.z, theirs) == 8) {
        for (int i = 0; i < g_reg.ship_count; i++) {
            if (g_reg.ships[i].species_id != species) continue;
            f32 t = met(&g_reg.ships[i], from, to);
            printf("%d %.4f %.4f %.4f %.4f %.4f %.4f %s ", species, from.x, from.y,
                   from.z, to.x, to.y, to.z, theirs);
            if (t < 0) printf("-\n"); else printf("%.5f\n", t);
            break;
        }
    }
}

int main(int argc, char **argv)
{
    if (!bc_registry_load_dir(&g_reg, "data/vanilla-1.1")) return 1;
    if (argc == 3 && !strcmp(argv[1], "pick")) pick(atoi(argv[2]));
    else if (argc == 2 && !strcmp(argv[1], "trace")) trace();
    else return 2;
    return 0;
}
