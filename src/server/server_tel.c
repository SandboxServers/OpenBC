#include "server_tel.h"

#include "openbc/server_state.h"
#include "openbc/opcodes.h"
#include "openbc/reliable.h"
#include "openbc/log.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  define PSAPI_VERSION 2
#  include <windows.h>
#  include <psapi.h>
#else
#  include <sys/resource.h>
#  include <unistd.h>
#endif

#define PARTS 24

static u32 g_conn_of[BC_SHIP_SLOTS];
static u32 g_conns;
static u64 g_packet_began;
static int g_packet_slot = -1;

static struct { const char *name; u32 us; } g_parts[PARTS];
static int g_part_count;
static u64 g_mark;

static int part_index(const char *name)
{
    for (int i = 0; i < g_part_count; i++)
        if (g_parts[i].name == name) return i;
    if (g_part_count == PARTS) return -1;
    g_parts[g_part_count].name = name;
    g_parts[g_part_count].us = 0;
    return g_part_count++;
}

static void add_part(const char *name, u64 us)
{
    int i = part_index(name);
    if (i >= 0) g_parts[i].us += (u32)us;
}

/* What the program costs the machine, once a second. */
static void tell_process(void)
{
    static u32 told_at;
    u32 now = bc_ms_now();
    if (told_at && now - told_at < 1000) return;
    told_at = now;
    double resident = 0, user_s = 0, system_s = 0, peak = 0;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS mem;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &mem, sizeof(mem))) {
        resident = (double)mem.WorkingSetSize;
        peak = (double)mem.PeakWorkingSetSize;
    }
    FILETIME born, died, kernel, user;
    if (GetProcessTimes(GetCurrentProcess(), &born, &died, &kernel, &user)) {
        user_s = (((u64)user.dwHighDateTime << 32) + user.dwLowDateTime) / 1e7;
        system_s = (((u64)kernel.dwHighDateTime << 32) + kernel.dwLowDateTime) / 1e7;
    }
#else
    struct rusage use;
    if (getrusage(RUSAGE_SELF, &use) == 0) {
        user_s = (double)use.ru_utime.tv_sec + use.ru_utime.tv_usec / 1e6;
        system_s = (double)use.ru_stime.tv_sec + use.ru_stime.tv_usec / 1e6;
#  ifdef __APPLE__
        peak = (double)use.ru_maxrss;
#  else
        peak = (double)use.ru_maxrss * 1024.0;
#  endif
    }
    FILE *f = fopen("/proc/self/statm", "r");     /* Linux only; elsewhere 0 */
    if (f) {
        long size = 0, pages = 0;
        if (fscanf(f, "%ld %ld", &size, &pages) == 2)
            resident = (double)pages * (double)sysconf(_SC_PAGESIZE);
        fclose(f);
    }
#endif
    TEL("process", -1, TEL_N("resident", resident), TEL_N("peak", peak),
        TEL_N("user_s", user_s), TEL_N("system_s", system_s),
        TEL_N("gamespy_queries", g_stats.gamespy_queries),
        TEL_N("retransmits", g_stats.reliable_retransmits),
        TEL_N("connections", g_stats.total_connections));
}

void bc_stel_connect(int slot)
{
    if (slot < 0 || slot >= bc_ship_slots()) return;
    g_conn_of[slot] = ++g_conns;
    if (!bc_tel_on) return;
    u64 trace;
    bc_tel_cause_get(&trace, NULL);
    bc_tel_cause(trace, g_conns);
}

u32 bc_stel_conn(int slot)
{
    return slot >= 0 && slot < bc_ship_slots() ? g_conn_of[slot] : 0;
}

void bc_stel_packet_in(int slot, const bc_addr_t *from, const bc_packet_t *pkt, int len)
{
    if (!bc_tel_on) return;
    g_packet_began = bc_us_now();
    g_packet_slot = slot;
    bc_tel_cause(bc_tel_new_trace(), bc_stel_conn(slot));
    char addr[32];
    bc_addr_to_string(from, addr, sizeof(addr));
    TEL("net.packet.in", slot, TEL_N("len", len), TEL_N("msgs", pkt->msg_count),
        TEL_N("direction", pkt->direction), TEL_WHO("from", addr));
    for (int i = 0; i < pkt->msg_count; i++)
        bc_tel_message("msg.in", slot, &pkt->msgs[i]);
}

void bc_stel_done(void)
{
    if (!bc_tel_on || !g_packet_began) return;
    u64 took = bc_us_now() - g_packet_began;
    add_part("recv", took);
    TEL("net.packet.handled", g_packet_slot, TEL_N("took_us", took));
    g_packet_began = 0;
    bc_tel_cause(0, 0);
}

void bc_stel_packet_out(int slot, const u8 *pkt, int len, int sent, u32 send_us)
{
    static bc_packet_t parsed;
    if (!bc_tel_on) return;
    u64 trace;
    u32 conn;
    bc_tel_cause_get(&trace, &conn);
    bc_tel_cause(trace, bc_stel_conn(slot));
    bool ok = bc_transport_parse(pkt, len, &parsed);
    TEL("net.packet.out", slot, TEL_N("len", len), TEL_N("sent", sent),
        TEL_N("msgs", ok ? parsed.msg_count : -1), TEL_N("send_us", send_us));
    if (ok)
        for (int i = 0; i < parsed.msg_count; i++)
            bc_tel_message("msg.out", slot, &parsed.msgs[i]);
    bc_tel_cause(trace, conn);
}

static const char *g_why;       /* why what is queued now is being sent */

void bc_stel_why(const char *why)
{
    g_why = why;
}

/* What a seat is told exists: a ship brought to it, or taken away. */
static void tell_told(int slot, const u8 *payload, int len)
{
    int at = payload[0] == BC_OP_OBJ_CREATE_TEAM ? 7 : payload[0] == BC_OP_OBJ_CREATE ? 6
           : payload[0] == BC_OP_DESTROY_OBJ ? 1 : 0;
    if (!at || len < at + 4) return;
    u32 id = (u32)payload[at] | (u32)payload[at + 1] << 8 |
             (u32)payload[at + 2] << 16 | (u32)payload[at + 3] << 24;
    int owner = -1;
    for (int i = 0; i < bc_ship_slots() && owner < 0; i++)
        if ((u32)g_peers.peers[i].ship.object_id == id) owner = i;
    const char *why = g_why ? g_why : "relayed or made";
    bool gone = payload[0] == BC_OP_DESTROY_OBJ;
    TEL(gone ? "ship.removed" : "ship.told", slot, TEL_OTHER(owner),
        TEL_N("object", id), TEL_S("why", why));
}

/* Power and repairs of one ship: power once a second, the repair list when it changes. */
static void tell_power(int slot, const bc_ship_state_t *s, const bc_ship_class_t *cls)
{
    static u32 told_at[BC_SHIP_SLOTS];
    u32 now = bc_ms_now();
    if (now - told_at[slot] < 1000u) return;
    told_at[slot] = now;
    const bc_ss_list_t *sl = &cls->ser_list;
    f32 reactor = 1.0f;
    if (sl->reactor_entry_idx >= 0 && sl->entries[sl->reactor_entry_idx].max_condition > 0.0f)
        reactor = s->subsystem_hp[sl->entries[sl->reactor_entry_idx].hp_index] /
                  sl->entries[sl->reactor_entry_idx].max_condition;
    TEL("ship.power", slot, TEL_SHIP(s->instance), TEL_N("output", cls->power_output),
        TEL_N("reactor", reactor), TEL_N("made", bc_ship_power_made(s, cls)),
        TEL_N("main", s->main_battery), TEL_N("main_limit", cls->main_battery_limit),
        TEL_N("backup", s->backup_battery), TEL_N("backup_limit", cls->backup_battery_limit),
        TEL_N("main_conduit", s->main_conduit_remaining),
        TEL_N("main_conduit_capacity", cls->main_conduit_capacity),
        TEL_N("backup_conduit", s->backup_conduit_remaining),
        TEL_N("backup_conduit_capacity", cls->backup_conduit_capacity));
    for (int i = 0; i < sl->count && i < BC_SS_MAX_ENTRIES; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->format != BC_SS_FORMAT_POWERED && e->format != BC_SS_FORMAT_SHIELD) continue;
        const bc_subsystem_def_t *part = bc_ship_own_part(cls, e->hp_index);
        /* The host never leaves another player's ship short: what is asked is given. */
        TEL("power.system", slot, TEL_SHIP(s->instance),
            TEL_DATA("system", part ? part->name : "group"), TEL_N("on", s->subsys_enabled[i]),
            TEL_N("percent", s->power_pct[i]), TEL_N("at_full", e->normal_power),
            TEL_N("asked", s->subsys_enabled[i] ? e->normal_power * s->power_pct[i] / 100.0f : 0),
            TEL_N("efficiency", s->efficiency[i]), TEL_N("from", e->power_mode),
            TEL_N("health", s->subsystem_hp[e->hp_index]), TEL_N("max_health", e->max_condition));
    }
}

static void tell_repairs(int slot, const bc_ship_state_t *s, const bc_ship_class_t *cls)
{
    static struct { u32 ship; int count; bool working; u8 queue[BC_MAX_SUBSYSTEMS]; }
        was[BC_SHIP_SLOTS];
    const bool working = bc_repair_working(s, cls);
    int count = s->repair_count < BC_MAX_SUBSYSTEMS ? s->repair_count : BC_MAX_SUBSYSTEMS;
    if (was[slot].ship == s->instance && was[slot].count == count && was[slot].working == working &&
        memcmp(was[slot].queue, s->repair_queue, (size_t)count) == 0) return;
    int before = was[slot].ship == s->instance ? was[slot].count : 0;
    for (int i = 0; i < before; i++)        /* what has left the list */
        if (!memchr(s->repair_queue, was[slot].queue[i], (size_t)count))
            TEL("repair.queue", slot, TEL_SHIP(s->instance), TEL_S("why", "left the list"),
                TEL_N("index", was[slot].queue[i]),
                TEL_N("health", s->subsystem_hp[was[slot].queue[i]]));
    for (int i = 0; i < count; i++) {
        f32 most = 0.0f;
        const bc_subsystem_def_t *part = bc_ship_part(cls, s->repair_queue[i], &most);
        TEL("repair.queue", slot, TEL_SHIP(s->instance),
            TEL_S("why", memchr(was[slot].queue, s->repair_queue[i], (size_t)before)
                         ? "on the list" : "added"),
            TEL_DATA("system", part ? part->name : "group"), TEL_N("index", s->repair_queue[i]),
            TEL_N("place", i), TEL_N("teams", cls->num_repair_teams),
            TEL_N("worked_on", working && i < cls->num_repair_teams),
            TEL_N("points_per_s", cls->max_repair_points),
            TEL_N("complexity", part ? part->repair_complexity : 0),
            TEL_N("health", s->subsystem_hp[s->repair_queue[i]]), TEL_N("max_health", most));
    }
    was[slot].ship = s->instance;
    was[slot].count = count;
    was[slot].working = working;
    memcpy(was[slot].queue, s->repair_queue, (size_t)count);
}

void bc_stel_queued(const char *event, int slot, const u8 *payload, int len, int seq)
{
    if (!bc_tel_on || len <= 0) return;
    u64 trace;
    u32 conn;
    bc_tel_cause_get(&trace, &conn);
    bc_tel_cause(trace, bc_stel_conn(slot));
    const char *name = bc_opcode_name(payload[0]);
    TEL(event, slot, TEL_N("len", len), TEL_N("opcode", payload[0]), TEL_N("seq", seq),
        TEL_S("name", name ? name : ""), TEL_BYTES("bytes", payload, len));
    if (strcmp(event, "msg.queued") == 0) tell_told(slot, payload, len);
    bc_tel_cause(trace, conn);
}

void bc_stel_ack(int slot, const bc_transport_msg_t *ack)
{
    if (!bc_tel_on) return;
    const bc_peer_t *peer = &g_peers.peers[slot];
    const bc_reliable_queue_t *q = (ack->flags & 0x02) ? &peer->system_out
                                                       : &peer->reliable_out;
    int part = ack->payload_len > 0 ? ack->payload[0] : -1;
    const bc_reliable_entry_t *e = q->first;
    while (e && !(e->seq == ack->seq && e->part == part)) e = e->next;   /* as the ack does */
    u32 now = bc_ms_now();
    TEL("msg.ack", slot, TEL_N("seq", ack->seq), TEL_N("part", part),
        TEL_N("flags", ack->flags), TEL_N("known", e != NULL),
        TEL_N("rtt_ms", e ? now - e->first_ms : 0),
        TEL_N("resent", e ? e->sent_ms != e->first_ms : 0),
        TEL_N("waiting", q->count), TEL_N("waiting_bytes", q->bytes));
}

void bc_stel_tick_start(u32 tick, f32 game_time)
{
    if (!bc_tel_on) return;
    bc_tel_at(tick, game_time);
    bc_tel_cause(0, 0);
    g_mark = bc_us_now();
}

void bc_stel_part(const char *part)
{
    if (!bc_tel_on) return;
    u64 now = bc_us_now();
    add_part(part, now - g_mark);
    g_mark = now;
}

void bc_stel_tick_end(u32 took_us, u32 gap_us, u32 log_us, u32 cpu_us)
{
    if (!bc_tel_on) return;
    bc_tel_field_t f[PARTS + 12];
    int n = 0;
    int players = 0, ships = 0, waiting = 0, waiting_bytes = 0;
    for (int i = 1; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->has_ship) ships++;
        if (i >= BC_MAX_PLAYERS || p->state == PEER_EMPTY) continue;
        players++;
        waiting += p->reliable_out.count + p->system_out.count;
        waiting_bytes += p->reliable_out.bytes + p->system_out.bytes;
    }
    const bc_tel_field_t fixed[] = {
        TEL_N("took_us", took_us), TEL_N("gap_us", gap_us), TEL_N("log_us", log_us),
        TEL_N("cpu_us", cpu_us), TEL_N("players", players), TEL_N("ships", ships),
        TEL_N("torpedoes", g_torpedoes.count), TEL_N("unacked", waiting),
        TEL_N("unacked_bytes", waiting_bytes), TEL_N("told", bc_tel_told()),
        TEL_N("lost", bc_tel_dropped()),
    };
    for (; n < (int)(sizeof(fixed) / sizeof(fixed[0])); n++) f[n] = fixed[n];
    for (int i = 0; i < g_part_count; i++, n++) {
        const bc_tel_field_t part = TEL_N(g_parts[i].name, g_parts[i].us);
        f[n] = part;
        g_parts[i].us = 0;
    }
    bc_tel_emit("tick", -1, f, n);
    tell_process();
}

static void tell_ship(int slot, const bc_ship_state_t *s, const bc_ship_class_t *cls)
{
    TEL("ship.state", slot, TEL_SHIP(s->instance),
        TEL_N("object", s->object_id), TEL_N("team", s->team_id),
        TEL_N("alive", s->alive),
        /* A ship's number names another ship in every mod: both are told, a mod's too. */
        TEL_S("class", cls->name), TEL_N("species", cls->species_id),
        TEL_N("x", s->pos.x), TEL_N("y", s->pos.y), TEL_N("z", s->pos.z),
        TEL_N("fx", s->fwd.x), TEL_N("fy", s->fwd.y), TEL_N("fz", s->fwd.z),
        TEL_N("ux", s->up.x), TEL_N("uy", s->up.y), TEL_N("uz", s->up.z),
        TEL_N("speed", s->speed), TEL_N("vx", s->vel.x), TEL_N("vy", s->vel.y),
        TEL_N("vz", s->vel.z), TEL_N("told_x", s->told.pos.x),
        TEL_N("told_y", s->told.pos.y), TEL_N("told_z", s->told.pos.z),
        TEL_N("told_speed", s->told.speed),
        TEL_N("hull", s->hull_hp), TEL_N("dying", s->dying_time),
        TEL_N("shield.front", s->shield_hp[BC_SHIELD_FRONT]),
        TEL_N("shield.rear", s->shield_hp[BC_SHIELD_REAR]),
        TEL_N("shield.top", s->shield_hp[BC_SHIELD_TOP]),
        TEL_N("shield.bottom", s->shield_hp[BC_SHIELD_BOTTOM]),
        TEL_N("shield.left", s->shield_hp[BC_SHIELD_LEFT]),
        TEL_N("shield.right", s->shield_hp[BC_SHIELD_RIGHT]),
        TEL_N("battery.main", s->main_battery), TEL_N("battery.backup", s->backup_battery),
        TEL_N("cloak", s->cloak_state), TEL_N("cloak_said", s->cloak_said),
        TEL_N("phaser_target", s->phaser_target_id),
        TEL_N("tractor_target", s->tractor_target_id),
        TEL_N("repairing", s->repair_count), TEL_N("torpedo_type", s->torpedo_type));

    static char groups[BC_MAX_SUBSYSTEMS][12];     /* the events keep the pointers */
    static char numbered[BC_MAX_SUBSYSTEMS][12];
    if (!groups[0][0])
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            snprintf(groups[i], sizeof(groups[i]), "group%d", i);
            snprintf(numbered[i], sizeof(numbered[i]), "system%d", i);
        }
    const bool modded = bc_tel_modded();    /* a mod's systems go by number */
    /* In as many rows as the systems need, each naming the ship. */
    enum { ROW = 40 };
    bc_tel_field_t f[ROW + 1];
    int n = 0, group = 0, slots = cls->ser_list.total_hp_slots;
    const bc_tel_field_t ship = TEL_SHIP(s->instance);
    f[n++] = ship;
    if (slots > BC_MAX_SUBSYSTEMS) slots = BC_MAX_SUBSYSTEMS;
    for (int i = 0; i < slots; i++) {
        const bc_subsystem_def_t *def = bc_ship_own_part(cls, i);
        const char *key = !def || !def->name[0] ? groups[group++]
                        : modded ? numbered[i] : def->name;
        const bc_tel_field_t one = TEL_N(key, s->subsystem_hp[i]);
        f[n++] = one;
        if (n == ROW + 1) {
            bc_tel_emit("ship.systems", slot, f, n);
            n = 1;
        }
    }
    if (n > 1) bc_tel_emit("ship.systems", slot, f, n);
}

/* What every seat's inbox has counted, once a second. */
static void tell_inboxes(void)
{
    static u32 told_at;
    const u32 now = bc_ms_now();
    if (now - told_at < 1000u) return;
    told_at = now;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_peers.peers[i].state == PEER_EMPTY) continue;
        bc_tel_cause(0, bc_stel_conn(i));
        bc_inbox_tell(&g_peers.peers[i].inbox, i);
    }
    bc_tel_cause(0, 0);
}

void bc_stel_ships(void)
{
    if (!bc_tel_on) return;
    tell_inboxes();
    if (!g_registry_loaded) return;
    for (int i = 1; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (!p->has_ship && p->ship.dying_time <= 0.0f) continue;
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
        if (!cls) continue;
        bc_tel_cause(0, bc_stel_conn(i));
        tell_ship(i, &p->ship, cls);
        tell_power(i, &p->ship, cls);
        tell_repairs(i, &p->ship, cls);
    }
    bc_tel_cause(0, 0);
}
