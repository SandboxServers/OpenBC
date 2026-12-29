#include "server_probes.h"

#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"

#include <math.h>
#include <string.h>

#define PROBE_SPECIES   23
#define SHIP_CLASS      0x8008
#define PROBES_A_SHIP   10      /* what the sensors of the game's ships carry, at most */
#define PROBES_KEPT     64      /* in space at once; the original sets no limit */
#define NAME_MAX_LEN    31

/* Where the create's fields lie:
 * [02][player][class:4][id:4][species][pos:3f][turn:4f][heading:3][speed:f]
 * [name][star system][systems], each text with its length first */
#define AT_CLASS    2
#define AT_ID       6
#define AT_SPECIES  10
#define AT_POS      11
#define AT_TURN     23
#define AT_HEADING  39
#define AT_NAME     46

/* A probe's systems as it is launched, all of them whole: the same in every create of
 * the original's recorded games. */
static const u8 LAUNCHED[] = {
    0xff, 0xff, 0xff, 0x64, 0xff, 0xff, 0x64, 0xff, 0xff, 0xff,
    0xff, 0x64, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x64,
};

typedef struct {
    i32 id;
    int len;
    u8  msg[AT_NAME + 2 * (1 + NAME_MAX_LEN) + sizeof(LAUNCHED)];
} probe_t;

static probe_t g_probes[PROBES_KEPT];
static int g_next;                          /* the oldest, when all are in use */
static int g_launched[BC_MAX_PLAYERS];      /* by the seat's present ship */

static u32 read_u32(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static f32 read_f32(const u8 *p)
{
    u32 bits = read_u32(p);
    f32 value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/* A text of 1 to NAME_MAX_LEN bytes with no control characters. Returns where the next
 * field starts, or -1. */
static int text_end(const u8 *payload, int len, int at)
{
    if (at >= len || payload[at] < 1 || payload[at] > NAME_MAX_LEN) return -1;
    int end = at + 1 + payload[at];
    if (end > len) return -1;
    for (int i = at + 1; i < end; i++)
        if (payload[i] < 0x20) return -1;
    return end;
}

/* Everything a game reads of it is as a launched probe's: an unreadable create crashes
 * or confuses the other players' games. */
static bool reads_as_a_probe(const u8 *payload, int len)
{
    if (len <= AT_NAME || payload[0] != BC_OP_OBJ_CREATE) return false;
    if (read_u32(payload + AT_CLASS) != SHIP_CLASS || payload[AT_SPECIES] != PROBE_SPECIES)
        return false;
    for (int i = 0; i < 3; i++)
        if (!(fabsf(read_f32(payload + AT_POS + 4 * i)) < 1e6f)) return false;
    f32 size = 0.0f;
    for (int i = 0; i < 4; i++) {
        f32 part = read_f32(payload + AT_TURN + 4 * i);
        size += part * part;
    }
    if (!(size > 0.9f && size < 1.1f)) return false;
    for (int i = AT_HEADING; i < AT_NAME; i++)
        if (payload[i]) return false;               /* it is launched at rest */

    int set = text_end(payload, len, AT_NAME);
    if (set < 0) return false;
    int systems = text_end(payload, len, set);
    if (systems < 0 || g_system_index < 1 || g_system_index >= SYSTEM_TABLE_SIZE)
        return false;
    const char *here = g_system_table[g_system_index].key;
    if ((size_t)payload[set] != strlen(here) ||
        memcmp(payload + set + 1, here, payload[set]) != 0)
        return false;
    return len - systems == (int)sizeof(LAUNCHED) &&
           memcmp(payload + systems, LAUNCHED, sizeof(LAUNCHED)) == 0;
}

static probe_t *find(i32 id)
{
    for (int i = 0; i < PROBES_KEPT; i++)
        if (g_probes[i].len && g_probes[i].id == id) return &g_probes[i];
    return NULL;
}

static bool a_ship_has(i32 id)
{
    for (int i = 0; i < BC_SHIP_SLOTS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if ((p->has_ship || p->ship.dying_time > 0.0f) && p->ship.object_id == id)
            return true;
    }
    return false;
}

bool bc_probe_takes(int peer_slot, const u8 *payload, int len)
{
    if (peer_slot < 1 || peer_slot >= BC_MAX_PLAYERS || !reads_as_a_probe(payload, len))
        return false;
    const bc_peer_t *peer = &g_peers.peers[peer_slot];
    i32 id = (i32)read_u32(payload + AT_ID);
    /* Its own player's number and range, and from a ship that is there to launch it */
    if (payload[1] != (u8)(peer_slot - 1) || bc_object_id_to_slot(id) != peer_slot - 1 ||
        peer->state < PEER_IN_GAME || !peer->has_ship || !peer->ship.alive || a_ship_has(id))
        return false;
    if (find(id)) return true;          /* the original builds no object a second time */
    if (g_launched[peer_slot] >= PROBES_A_SHIP) return false;
    g_launched[peer_slot]++;

    probe_t *probe = &g_probes[g_next];
    g_next = (g_next + 1) % PROBES_KEPT;
    if (probe->len) {                   /* the oldest makes way, on everybody's screen */
        u8 gone[8];
        int n = bc_build_destroy_obj(gone, sizeof(gone), probe->id);
        if (n > 0) bc_send_to_all(gone, n, true);
    }
    probe->id = id;
    probe->len = len;
    memcpy(probe->msg, payload, (size_t)len);

    /* As the original's host: the create goes on as it came, to a player who has not
     * said "ready" too, and its number is named to everyone. */
    bc_relay_to_others(peer_slot, payload, len, true);
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != peer_slot && g_peers.peers[i].state == PEER_LOBBY)
            bc_queue_reliable(i, payload, len);
    u8 verify[8];
    int n = bc_build_verify_object(verify, sizeof(verify), id);
    if (n > 0) bc_send_to_all(verify, n, true);
    LOG_INFO("game", "slot=%d launched a probe (0x%08X)", peer_slot, (unsigned)id);
    return true;
}

void bc_probes_new_ship(int peer_slot)
{
    if (peer_slot >= 1 && peer_slot < BC_MAX_PLAYERS) g_launched[peer_slot] = 0;
}

void bc_probes_tell(int peer_slot)
{
    for (int i = 0; i < PROBES_KEPT; i++)       /* oldest first */
    {
        const probe_t *probe = &g_probes[(g_next + i) % PROBES_KEPT];
        if (probe->len) bc_queue_reliable(peer_slot, probe->msg, probe->len);
    }
}

bool bc_probes_send(int peer_slot, i32 object_id)
{
    const probe_t *probe = find(object_id);
    if (!probe) return false;
    bc_queue_reliable(peer_slot, probe->msg, probe->len);
    return true;
}

void bc_probes_forget(void)
{
    memset(g_probes, 0, sizeof(g_probes));
    memset(g_launched, 0, sizeof(g_launched));
    g_next = 0;
}
