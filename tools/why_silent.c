/* Why a player's phasers were silent while they held the fire button.
 *
 *   python tools/read_trace.py packet_trace.log --out messages.tsv
 *   make why-silent && build/openbc-why-silent messages.tsv [data/vanilla-1.1]
 *
 * The trace is one a player's own game wrote: there "S>C" is what that game sent
 * (read_trace.py names the ways as a server's trace has them). It holds the button's
 * starts and stops and every ship's place and facing, but no bank's charge and no beam,
 * so those are worked out again with our phaser code, at full phaser power and with
 * no bank damaged. For each press: how long it was held, and of that how long
 *   fire     a bank fired,
 *   charge   every bank that bore on the target had too little charge,
 *   aim      a bank bore on the ship's middle but none on the part aimed at,
 *   nothing  no bank bore at all.
 * No names are read or printed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_events.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "bot/world_view.h"

static bc_game_registry_t reg;
static rc_world_t world;

static bool pose(bc_ship_state_t *s, i32 id)
{
    for (int i = 0; i < RC_MAX_SHIPS; i++) {
        const rc_ship_t *r = &world.ships[i];
        if (!r->present || r->id != id) continue;
        s->pos = (bc_vec3_t){ r->pos[0], r->pos[1], r->pos[2] };
        s->fwd = (bc_vec3_t){ r->fwd[0], r->fwd[1], r->fwd[2] };
        s->up  = (bc_vec3_t){ r->up[0], r->up[1], r->up[2] };
        return !r->exploding;
    }
    return false;
}

static const rc_ship_t *seen(i32 id)
{
    for (int i = 0; i < RC_MAX_SHIPS; i++)
        if (world.ships[i].present && world.ships[i].id == id) return &world.ships[i];
    return NULL;
}

/* Would any bank open now, every one charged and rested? */
static bool full_would(const bc_ship_state_t *me, const bc_ship_class_t *cls,
                       const bc_ship_state_t *t, bool centre)
{
    bc_ship_state_t c = *me;
    if (centre) c.phaser_aim = (bc_vec3_t){ 0, 0, 0 };
    for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) {
        c.phaser_charge[b] = 5.0f; c.phaser_firing[b] = false;
        c.phaser_rested[b] = 100.0f; c.phaser_drain[b] = 0.0f;
    }
    f32 hits[BC_MAX_PHASER_BANKS];
    for (int i = 0; i < 40; i++) {
        bc_combat_phaser_hold_tick(&c, cls, t, 0.05f, hits);
        for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) if (c.phaser_firing[b]) return true;
    }
    return false;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: openbc-why-silent MESSAGES.tsv [DATA-DIR]\n");
        return 2;
    }
    const char *data = argc > 2 ? argv[2] : "data/vanilla-1.1";
    if (!bc_registry_load_dir(&reg, data)) {
        fprintf(stderr, "no ship data in %s\n", data);
        return 2;
    }
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    static char line[20000];
    static bc_ship_state_t me;
    const bc_ship_class_t *cls = NULL;
    i32 my_id = 0, target = 0;
    bool held = false;
    double now = -1, t0 = 0, began = 0;
    double firing = 0, charge = 0, aim = 0, nothing = 0;
    while (fgets(line, sizeof line, f)) {
        double t; char way[4], rel[4]; int peer; static char hex[18000];
        if (sscanf(line, "%lf %3s %d %3s %17999s", &t, way, &peer, rel, hex) != 5) continue;
        u8 msg[2048]; int n = 0;
        for (const char *h = hex; h[0] && h[1] && n < 2048; h += 2) {
            char two[3] = { h[0], h[1], 0 };
            msg[n++] = (u8)strtoul(two, NULL, 16);
        }
        if (now < 0) { now = t; t0 = t; }
        for (; now + 0.05 <= t; now += 0.05) {
            if (!cls) continue;
            if (!pose(&me, my_id)) continue;
            bc_combat_charge_own_tick(&me, cls, 1.0f, 0.05f);
            bc_ship_state_t them; memset(&them, 0, sizeof them);
            them.alive = true;
            if (held && pose(&them, target)) {
                f32 hits[BC_MAX_PHASER_BANKS];
                me.phaser_target_id = target;
                bc_combat_phaser_hold_tick(&me, cls, &them, 0.05f, hits);
                bool any = false;
                for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) any |= me.phaser_firing[b];
                if (any) firing += 0.05;
                else if (full_would(&me, cls, &them, false)) charge += 0.05;
                else if (full_would(&me, cls, &them, true)) aim += 0.05;
                else nothing += 0.05;
            } else {
                bc_combat_phaser_idle_tick(&me, 0.05f);
            }
        }
        rc_on_message(&world, msg, n);
        bool mine = way[0] == 'S';      /* in this trace: what the player's game sends */
        if (mine && msg[0] == 0x1C && n > 8) {
            i32 id; memcpy(&id, msg + 1, 4);
            const rc_ship_t *r = seen(id);
            if (r && id != my_id) {
                const bc_ship_class_t *c = bc_registry_find_ship(&reg, r->species);
                if (c) {
                    my_id = id; cls = c; held = false;
                    int idx = 0;
                    while (idx < reg.ship_count && bc_registry_get_ship(&reg, idx) != c) idx++;
                    bc_ship_init(&me, c, idx, id, 0, 0); bc_ship_assign_subsystem_ids(&me, c);
                    printf("ship %.1f %08x %s\n", t - t0, (unsigned)id, c->name);
                }
            }
        }
        if (mine && cls && (msg[0] == 0x07 || msg[0] == 0x08)) {
            bc_firing_event_t ev;
            bool on = msg[0] == 0x07;
            if (on ? !bc_parse_start_firing(msg, n, &ev) : !bc_parse_stop_firing(msg, n, &ev)) continue;
            if (!bc_combat_is_phaser_group(&me, cls, ev.weapon_id)) continue;
            if (on) {
                const rc_ship_t *aimed = seen(ev.target_id);
                const bc_ship_class_t *its =
                    aimed ? bc_registry_find_ship(&reg, aimed->species) : NULL;
                f32 s = (its ? its : cls)->radius * ((f32)ev.aim.distance / 255.0f);
                bc_vec3_t way;
                bc_expand_direction(ev.aim.dir_x, ev.aim.dir_y, ev.aim.dir_z, &way.x, &way.y, &way.z);
                me.phaser_aim = (bc_vec3_t){ way.x * s, way.y * s, way.z * s };
                target = ev.target_id;
                if (!held) { held = true; began = t; firing = charge = aim = nothing = 0; }
            } else if (held) {
                held = false;
                f32 hits[BC_MAX_PHASER_BANKS];
                bc_ship_state_t them; memset(&them, 0, sizeof them);
                if (pose(&them, target)) bc_combat_phaser_release(&me, cls, &them, hits);
                memset(me.phaser_firing, 0, sizeof me.phaser_firing);
                printf("press %.1f len %.2f fire %.2f charge %.2f aim %.2f nothing %.2f off %.3f\n",
                       began - t0, t - began, firing, charge, aim, nothing,
                       (double)sqrtf(bc_vec3_dot(me.phaser_aim, me.phaser_aim)));
            }
        }
    }
    fclose(f);
    return 0;
}
