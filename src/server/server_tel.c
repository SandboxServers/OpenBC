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
    if (slot < 0 || slot >= BC_SHIP_SLOTS) return;
    g_conn_of[slot] = ++g_conns;
    if (!bc_tel_on) return;
    u64 trace;
    bc_tel_cause_get(&trace, NULL);
    bc_tel_cause(trace, g_conns);
}

u32 bc_stel_conn(int slot)
{
    return slot >= 0 && slot < BC_SHIP_SLOTS ? g_conn_of[slot] : 0;
}

/* One transport message: what it is, and what game message it carries. */
static void tell_message(const char *event, int slot, const bc_transport_msg_t *m)
{
    int len = m->payload_len;
    bool game = m->type == BC_TRANSPORT_RELIABLE;
    bool fragment = game && (m->flags & BC_RELIABLE_FLAG_FRAGMENT) != 0;
    int opcode = game && !fragment && len > 0 ? m->payload[0] : -1;
    const char *kind = bc_transport_type_name(m->type);
    const char *name = opcode >= 0 ? bc_opcode_name((u8)opcode) : NULL;
    /* A request to connect ends with the password, which is never told. */
    int shown = len;
    if (m->type == BC_TRANSPORT_CONNECT && shown > BC_CONNECT_PASSWORD_AT)
        shown = BC_CONNECT_PASSWORD_AT;
    TEL(event, slot,
        TEL_N("type", m->type), TEL_N("flags", m->flags), TEL_N("seq", m->seq),
        TEL_N("len", len), TEL_N("opcode", opcode), TEL_N("fragment", fragment),
        TEL_N("reliable", m->type == BC_TRANSPORT_ACK ? 0 : (m->flags & 0x80) != 0),
        TEL_S("kind", kind ? kind : "?"), TEL_S("name", name ? name : ""),
        TEL_BYTES("bytes", m->payload, shown));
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
        tell_message("msg.in", slot, &pkt->msgs[i]);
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

void bc_stel_packet_out(int slot, const u8 *pkt, int len, int sent)
{
    static bc_packet_t parsed;
    if (!bc_tel_on) return;
    u64 trace;
    u32 conn;
    bc_tel_cause_get(&trace, &conn);
    bc_tel_cause(trace, bc_stel_conn(slot));
    bool ok = bc_transport_parse(pkt, len, &parsed);
    TEL("net.packet.out", slot, TEL_N("len", len), TEL_N("sent", sent),
        TEL_N("msgs", ok ? parsed.msg_count : -1));
    if (ok)
        for (int i = 0; i < parsed.msg_count; i++)
            tell_message("msg.out", slot, &parsed.msgs[i]);
    bc_tel_cause(trace, conn);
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
    while (e && !(e->seq == ack->seq && (part < 0 || e->part == part))) e = e->next;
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
    for (int i = 1; i < BC_SHIP_SLOTS; i++) {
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
    TEL("ship.state", slot,
        TEL_N("object", s->object_id), TEL_N("team", s->team_id),
        TEL_N("alive", s->alive), TEL_S("class", cls->name),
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

    static const char *const groups[] = {
        "group0", "group1", "group2", "group3", "group4", "group5", "group6", "group7",
        "group8", "group9", "group10", "group11", "group12", "group13", "group14",
        "group15",
    };
    bc_tel_field_t f[BC_MAX_SUBSYSTEMS];
    int n = 0, group = 0, slots = cls->ser_list.total_hp_slots;
    if (slots > BC_MAX_SUBSYSTEMS) slots = BC_MAX_SUBSYSTEMS;
    for (int i = 0; i < slots && n < 60; i++) {
        const bc_subsystem_def_t *def = bc_ship_own_part(cls, i);
        const char *key = def && def->name[0] ? def->name
                        : group < 16 ? groups[group++] : "group";
        const bc_tel_field_t one = TEL_N(key, s->subsystem_hp[i]);
        f[n++] = one;
    }
    if (n) bc_tel_emit("ship.systems", slot, f, n);
}

void bc_stel_ships(void)
{
    if (!bc_tel_on || !g_registry_loaded) return;
    for (int i = 1; i < BC_SHIP_SLOTS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (!p->has_ship && p->ship.dying_time <= 0.0f) continue;
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
        if (!cls) continue;
        bc_tel_cause(0, bc_stel_conn(i));
        tell_ship(i, &p->ship, cls);
    }
    bc_tel_cause(0, 0);
}
