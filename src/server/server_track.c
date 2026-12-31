#include "server_track.h"

#include "openbc/server_state.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/track.h"

#include <stdio.h>
#include <stdlib.h>
#include "openbc/writer.h"
#include <string.h>

static FILE *g_record;

#define RECORD_QUEUE (1u << 22)
#define STOP_WAIT_MS 5000u
static bc_writer_t  *g_record_writer;
static unsigned long g_record_dropped;

unsigned long bc_record_dropped(void)
{
    return g_record_dropped +
           (g_record_writer ? bc_writer_dropped(g_record_writer) : 0);
}

bool bc_record_threaded(bool on)
{
    if (on) {
        if (!g_record_writer && g_record)
            g_record_writer = bc_writer_file(g_record, RECORD_QUEUE);
        return g_record_writer || !g_record;
    }
    if (!g_record_writer) return true;
    g_record_dropped = bc_record_dropped();
    if (!bc_writer_stop(g_record_writer, STOP_WAIT_MS))
        g_record = NULL;                /* still in its writer's hands */
    g_record_writer = NULL;
    return true;
}

bool bc_record_open(const char *path)
{
    g_record = fopen(path, "w");
    return g_record != NULL;
}

void bc_record_close(void)
{
    bc_record_threaded(false);
    if (g_record) fclose(g_record);
    g_record = NULL;
}

void bc_record_message(int slot, bool reliable, const u8 *payload, int len)
{
    if (!g_record) return;
    /* One message, at most a payload put together from its fragments, as hex. */
    static char fixed[8192];
    size_t need = 64 + 2 * (size_t)(len > 0 ? len : 0);
    char *line = need <= sizeof(fixed) ? fixed : malloc(need);
    if (!line) return;
    int at = snprintf(line, 64, "%.3f\tC>S\t%d\t%c\t", (double)bc_ms_now() / 1000.0,
                      slot - 1, reliable ? 'r' : 'u');
    for (int i = 0; i < len; i++) {
        line[at++] = "0123456789abcdef"[payload[i] >> 4];
        line[at++] = "0123456789abcdef"[payload[i] & 15];
    }
    line[at++] = '\n';
    if (g_record_writer) {
        bc_writer_put(g_record_writer, line, (size_t)at);
    } else {
        fwrite(line, 1, (size_t)at, g_record);
        fflush(g_record);
    }
    if (line != fixed) free(line);
}

static f32 percent(f32 value, f32 max)
{
    return max > 0.0f ? value * 100.0f / max : BC_TRACK_UNKNOWN;
}

void bc_track_peer(int slot, const char *kind, const char *detail)
{
    static f32 systems[BC_SS_MAX_ENTRIES][1 + BC_SS_MAX_CHILDREN];
    f32 shields[BC_MAX_SHIELD_FACINGS];
    if (!bc_track_active() || slot < 0 || slot >= bc_ship_slots()) return;

    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    if (!cls) return;

    for (int e = 0; e < cls->ser_list.count; e++) {
        const bc_ss_entry_t *entry = &cls->ser_list.entries[e];
        systems[e][0] = percent(p->ship.subsystem_hp[entry->hp_index],
                                entry->max_condition);
        for (int c = 0; c < entry->child_count; c++)
            systems[e][1 + c] = percent(p->ship.subsystem_hp[entry->child_hp_index[c]],
                                        entry->child_max_condition[c]);
    }
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
        shields[f] = percent(p->ship.shield_hp[f], cls->shield_hp[f]);

    bc_track_row_t row;
    memset(&row, 0, sizeof(row));
    row.source = "server";
    row.kind = kind;
    row.ship_id = p->ship.object_id;
    row.name = p->name;
    row.cls = cls;
    row.pos = p->ship.pos;
    row.speed = p->ship.speed;
    row.hull = percent(p->ship.hull_hp, cls->hull_hp);
    row.shields = shields;
    row.systems = (const f32 (*)[1 + BC_SS_MAX_CHILDREN])systems;
    row.detail = detail;
    bc_track_write(&row);
}

void bc_track_all_peers(void)
{
    static i32 flying[BC_SHIP_SLOTS];       /* object id, 0 = no ship */
    static bool burning[BC_SHIP_SLOTS];
    static u32 lost[BC_SHIP_SLOTS];         /* g_ship_losses at the last look */
    if (!bc_track_active()) return;

    /* The starbase of Mission5 too, in the slot past the players: the original's
     * record has it. */
    for (int i = 0; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        i32 id = p->state != PEER_EMPTY && p->has_ship && p->ship.alive
               ? p->ship.object_id : 0;
        bool burns = p->state != PEER_EMPTY && !p->has_ship && p->ship.dying_time > 0.0f;
        /* One death a wreck. A loss since the last look is a new wreck, also of a ship that
         * came and went in between, while the one before it flew or still burned. Else the
         * old ship's numbers are still there unless it was replaced or its player left. */
        bool wreck = burns && g_ship_losses[i] != lost[i];
        lost[i] = g_ship_losses[i];
        if (id == 0 && (wreck || (!burns && flying[i] != 0 && p->ship.object_id == flying[i])))
            bc_track_peer(i, "death", NULL);
        if (id != 0 && id != flying[i]) bc_track_peer(i, "spawn", NULL);
        if (id != 0) bc_track_peer(i, "ship", NULL);
        flying[i] = id;

        /* A wreck has its rows as long as it burns, as the original's record has them,
         * marked for those who count only the living. From "gone" on this player is told
         * nothing, until there is a new ship. */
        if (burns && id == 0) bc_track_peer(i, "ship", BC_TRACK_WRECK);
        if (burning[i] && !burns && id == 0) bc_track_peer(i, "gone", NULL);
        burning[i] = burns;
    }
}
