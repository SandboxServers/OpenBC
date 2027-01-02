#include "server_lab.h"
#include "server_ships.h"

#include "openbc/game_builders.h"
#include "openbc/telemetry.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/server_door.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "openbc/ship_state.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ORDERS_MS 1000u          /* as often as the stock client's pilot looks */

static const char *g_file = NULL;
static long        g_done_no = 0;
static u32         g_read_ms = 0;

void bc_lab_orders_start(const char *path)
{
    g_file = path;
    g_done_no = 0;
    g_read_ms = 0;
    if (path)
        LOG_WARN("lab", "lab orders are read from %s: they change ships' health and end rounds", path);
}

/* A name in an order has no spaces: "_" there stands for one. */
static bool is_called(const char *name, const char *word)
{
    for (; *name && *word; name++, word++)
        if (*name != *word && !(*name == ' ' && *word == '_')) return false;
    return !*name && !*word;
}

/* The player or starbase of this name who has a ship that lives, or -1. */
/* The verb alone: what follows names ships, which may carry a player's name. */
static void tell_order(long number, const char *words, bool done)
{
    char verb[16] = "";
    sscanf(words, "%15s", verb);
    TEL("lab.order", -1, TEL_N("number", number), TEL_N("done", done), TEL_DATA("verb", verb));
}

static int slot_of(const char *name)
{
    int like = -1;                          /* "A_B" is that one first, then "A B" */
    for (int i = 0; i < bc_ship_slots(); i++) {         /* the starbase sits past the players */
        const bc_peer_t *p = &g_peers.peers[i];
        if (!p->has_ship || !p->ship.alive) continue;
        if (strcmp(p->name, name) == 0) return i;
        if (like < 0 && is_called(p->name, name)) like = i;
    }
    return like;
}

/* The system this part belongs to, or -1. */
static int system_of_part(const bc_ship_class_t *cls, int part)
{
    for (int e = 0; e < cls->ser_list.count; e++)
        for (int c = 0; c < cls->ser_list.entries[e].child_count; c++)
            if (cls->ser_list.entries[e].child_hp_index[c] == part)
                return cls->ser_list.entries[e].hp_index;
    return -1;
}

static bool named(const char *name, const char *word)
{
    while (*name && (*name == ' ' ? '_' : *name) == *word) { name++; word++; }
    return !*name && !*word;
}

static bool number(const char *word, f32 *out)
{
    char *end;
    *out = strtof(word, &end);
    return end != word && *end == '\0' && isfinite(*out) && *out >= 0.0f;
}

/* "hull Attacker* 0": the hull of every ship whose name begins so. */
static bool all_hulls(const char *begins, size_t len, f32 to)
{
    bool any = false;
    for (int i = 0; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (!p->has_ship || !p->ship.alive || strncmp(p->name, begins, len) != 0) continue;
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
        const int part = cls ? bc_ship_hull_index(cls) : -1;
        if (part < 0) continue;
        bc_set_condition(i, part, to, "lab order");
        any = true;
    }
    return any;
}

/* Computer ships an order sent into warp, by slot and number: stepped here until the arrival
 * is over, as no mission flies them. */
static i32 g_warped[BC_SHIP_SLOTS];

bool bc_script_story_on(void);          /* server_script_story.c */

static void step_warps(u32 now_ms)
{
    static u32 before;
    const f32 dt = before && now_ms > before ? (f32)(now_ms - before) / 1000.0f : 0.0f;
    before = now_ms;
    if (bc_script_story_on()) return;           /* a campaign mission steps its computer ships */
    for (int i = BC_BASE_SLOT; i < bc_ship_slots(); i++)
        if (g_warped[i]) {
            const bc_ship_state_t *ship = &g_peers.peers[i].ship;
            if (ship->object_id == g_warped[i]) bc_server_warp_step(i, dt);
            if (ship->object_id != g_warped[i] || !ship->alive ||
                (ship->place != BC_PLACE_WARPING && ship->arriving <= 0.0f))
                g_warped[i] = 0;
        }
}

static bool point(char words[3][24], bc_vec3_t *at)
{
    char *end[3];
    at->x = strtof(words[0], &end[0]);
    at->y = strtof(words[1], &end[1]);
    at->z = strtof(words[2], &end[2]);
    return !*end[0] && !*end[1] && !*end[2] && isfinite(bc_vec3_len(*at)) &&
           bc_vec3_len(*at) < BC_POS_LIMIT;
}

/* "ship NAME SPECIES X Y Z [REGION]": a computer ship, standing there.
 * "warp NAME Systems.Folder.Region X Y Z": it warps there, as a campaign mission's would. */
static bool ship_order(const char *words)
{
    char what[16], name[34], third[48], xyz[3][24], region[48] = "";
    const int n = sscanf(words, "%15s %33s %47s %23s %23s %23s %47s", what, name, third,
                         xyz[0], xyz[1], xyz[2], region);
    bc_vec3_t at;
    if (n < 6 || !point(xyz, &at)) return false;
    if (strcmp(what, "ship") == 0) {
        char *end;
        const long species = strtol(third, &end, 10);
        const int place = region[0] ? bc_world_place(&g_world, region, (int)strlen(region)) : 0;
        const int slot = !*end && species > 0 && species <= UINT16_MAX && place >= 0 && place < BC_MAX_PLACES
                       ? bc_server_ships_call((u16)species, name) : -1;
        if (slot <= BC_BASE_SLOT) return false;
        g_peers.peers[slot].ship.place = (u8)place;
        bc_server_ships_put(slot, at);
        bc_server_ships_tell_new();
        return true;
    }
    const int slot = slot_of(name);
    if (slot < BC_BASE_SLOT) return false;
    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    if (!bc_server_warp_ship(slot, third, -1, at, ship->fwd, ship->up, 5.0f)) return false;
    g_warped[slot] = ship->object_id;
    return true;
}

static bool do_order(const char *words)
{
    char what[16], ship[34], value[24], system[48], more[2];
    if (strcmp(words, "end") == 0) {             /* the round is over, as at a limit */
        bc_end_round(BC_END_REASON_TIME_UP, "lab");
        return true;
    }
    if (strncmp(words, "ship ", 5) == 0 || strncmp(words, "warp ", 5) == 0) return ship_order(words);
    int n = sscanf(words, "%15s %33s %23s %47s %1s", what, ship, value, system, more);
    if (n == 2 && strcmp(what, "boot") == 0)      /* a player is put out */
        return bc_boot_by_name(ship);
    f32 main_pc, backup_pc;
    if (n == 4 && strcmp(what, "charge") == 0) {  /* that ship's batteries, percent */
        int who = slot_of(ship);
        if (who < 0 || !number(value, &main_pc) || !number(system, &backup_pc))
            return false;
        const bc_ship_class_t *c =
            bc_registry_get_ship(&g_registry, g_peers.peers[who].class_index);
        if (!c) return false;
        g_peers.peers[who].ship.main_battery = c->main_battery_limit * main_pc / 100.0f;
        g_peers.peers[who].ship.backup_battery =
            c->backup_battery_limit * backup_pc / 100.0f;
        return true;
    }
    bool hull = n == 3 && strcmp(what, "hull") == 0;
    f32 to;
    if (!hull && (n != 4 || strcmp(what, "condition") != 0)) return false;
    const size_t len = strlen(ship);
    if (hull && len > 1 && ship[len - 1] == '*')
        return number(value, &to) && all_hulls(ship, len - 1, to);
    int slot = slot_of(ship);
    if (slot < 0 || !number(value, &to)) return false;
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[slot].class_index);
    if (!cls) return false;
    int part = hull ? bc_ship_hull_index(cls) : -1;
    /* "system_of_PART" is the system the part belongs to, which has no name here. */
    const bool group = !hull && strncmp(system, "system_of_", 10) == 0;
    const char *wanted = group ? system + 10 : system;
    for (int i = 0; !hull && i < BC_MAX_SUBSYSTEMS && part < 0; i++) {
        const bc_subsystem_def_t *ss = bc_ship_own_part(cls, i);
        if (ss && named(ss->name, wanted)) part = group ? system_of_part(cls, i) : i;
    }
    if (part < 0) return false;
    bc_set_condition(slot, part, to, "lab order");
    return true;
}

void bc_lab_orders_tick(u32 now_ms)
{
    if (!g_file) return;
    step_warps(now_ms);
    if (now_ms - g_read_ms < ORDERS_MS) return;
    g_read_ms = now_ms;
    FILE *f = fopen(g_file, "r");
    if (!f) return;
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        char *end = strchr(line, '\n'), *words;
        if (!end) {
            if (strlen(line) < sizeof(line) - 1) break;     /* not all written yet */
            /* Longer than any order: passed over, or it would hold up all after it. */
            int ch;
            while ((ch = fgetc(f)) != '\n' && ch != EOF) { }
            if (ch == EOF) break;
            long no = strtol(line, &words, 10);
            if (words == line || no <= g_done_no) continue;
            g_done_no = no;
            LOG_WARN("lab", "order %ld is too long", no);
            printf("order %ld failed\n", no);
            tell_order(no, words, false);
            fflush(stdout);
            continue;
        }
        *end = '\0';
        if (end > line && end[-1] == '\r') end[-1] = '\0';
        long n = strtol(line, &words, 10);
        if (words == line || n <= g_done_no) continue;
        g_done_no = n;
        while (*words == ' ') words++;
        bool done = do_order(words);
        LOG_WARN("lab", "order %ld \"%s\" %s", n, words, done ? "done" : "failed");
        tell_order(n, words, done);
        printf("order %ld %s\n", n, done ? "done" : "failed");
        fflush(stdout);
    }
    fclose(f);
}
