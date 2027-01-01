#include "openbc/peer.h"
#include "openbc/reliable.h"   /* BC_JOIN_LIMIT_MS */
#include "openbc/telemetry.h"
#include <string.h>

bool bc_peer_join_overdue(const bc_peer_t *p, u32 now_ms)
{
    if (p->captain) return false;
    if (p->state != PEER_CHECKSUMMING && p->state != PEER_CHECKSUMMING_FINAL)
        return false;
    /* Signed: a join may have begun just after now_ms was read (bc_waiting_tick). Uses
     * join_start, not state_time, so answering the file box does not postpone this. */
    return (i32)(now_ms - p->join_start) > BC_JOIN_LIMIT_MS;
}

u32 bc_first_answer_ms = BC_FIRST_ANSWER_MS;

/* A later state means a round has validated. */
static bool no_answer_yet(const bc_peer_t *p)
{
    return p->state == PEER_CHECKSUMMING && p->checksum_round == 0;
}

u32 bc_peer_silence_limit_ms(const bc_peer_t *p)
{
    return no_answer_yet(p) && bc_first_answer_ms > BC_SILENCE_LIMIT_MS
         ? bc_first_answer_ms : BC_SILENCE_LIMIT_MS;
}

bool bc_peer_first_answer_overdue(const bc_peer_t *p, u32 now_ms)
{
    if (p->captain) return false;
    if (!no_answer_yet(p)) return false;
    /* Signed: join_start may be a touch newer than now_ms (read in bc_waiting_tick). */
    return (i32)(now_ms - p->join_start) > (i32)bc_first_answer_ms;
}

int bc_unfinished_from_addr(const bc_peer_mgr_t *mgr, u32 ip)
{
    int n = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &mgr->peers[i];
        if (p->captain || p->addr.ip != ip) continue;
        if (p->state == PEER_CONNECTING || p->state == PEER_WAITING ||
            p->state == PEER_CHECKSUMMING || p->state == PEER_CHECKSUMMING_FINAL)
            n++;
    }
    return n;
}

void bc_peers_init(bc_peer_mgr_t *mgr)
{
    /* A slot takes 300 KB: those not in use are left alone, so that they stay free. */
    const int ships = mgr->more_ships;
    memset(mgr->peers, 0, (size_t)(BC_BASE_SLOT + 1 + ships) * sizeof(mgr->peers[0]));
    memset(mgr->vacated, 0, sizeof(mgr->vacated));
    memset(mgr->vacated_ms, 0, sizeof(mgr->vacated_ms));
    mgr->arrivals = 0;
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        mgr->peers[i].state = PEER_EMPTY;
        mgr->peers[i].object_id = -1;
        mgr->peers[i].class_index = -1;
    }
    mgr->count = 0;
}

int bc_peers_find(const bc_peer_mgr_t *mgr, const bc_addr_t *addr)
{
    /* From slot 1: slot 0 is the server's own seat, which has no address. */
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (mgr->peers[i].state != PEER_EMPTY &&
            bc_addr_equal(&mgr->peers[i].addr, addr)) {
            return i;
        }
    }
    return -1;
}

static int take_seat(bc_peer_mgr_t *mgr, int slot, const bc_addr_t *addr)
{
    /* Zero the struct, then set fields.
     *
     * IMPORTANT: With i686-w64-mingw32-gcc -O2, the compiler
     * aggressively eliminates stores it considers dead.  When
     * memset() is followed by a write to the same memory, the
     * compiler may treat the write as redundant if it can prove
     * the value is already zero.  For the addr field specifically,
     * we use a volatile-qualified pointer to force the store. */
    memset(&mgr->peers[slot], 0, sizeof(bc_peer_t));

    /* Volatile write barriers prevent i686-w64-mingw32-gcc -O2
     * from eliminating stores after memset.  The compiler drops
     * non-volatile writes to large structs; adding fields to
     * bc_ship_state_t (embedded in bc_peer_t) can retrigger this. */
    {
        volatile int *sp = (volatile int *)&mgr->peers[slot].state;
        *sp = PEER_CONNECTING;
    }

    volatile u8 *dst = (volatile u8 *)&mgr->peers[slot].addr;
    const u8 *src = (const u8 *)addr;
    for (size_t b = 0; b < sizeof(bc_addr_t); b++)
        dst[b] = src[b];

    {
        volatile i32 *oid = (volatile i32 *)&mgr->peers[slot].object_id;
        *oid = -1;
        volatile i32 *cid = (volatile i32 *)&mgr->peers[slot].class_index;
        *cid = -1;
    }
    bc_outbox_init(&mgr->peers[slot].outbox);
    {
        volatile u32 *came = (volatile u32 *)&mgr->peers[slot].arrived;
        *came = ++mgr->arrivals;
    }
    mgr->count++;
    TEL("seat.taken", slot, TEL_N("seats", mgr->count), TEL_N("arrived", mgr->arrivals),
        TEL_N("had_been_left", mgr->vacated[slot]));
    return slot;
}

int bc_peers_add(bc_peer_mgr_t *mgr, const bc_addr_t *addr)
{
    /* Find first empty slot */
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        if (mgr->peers[i].state == PEER_EMPTY) return take_seat(mgr, i, addr);
    return -1;  /* All slots full */
}

int bc_peers_add_player(bc_peer_mgr_t *mgr, const bc_addr_t *addr, int max_seats,
                        u32 now_ms, const float *burning)
{
    int longest = -1, soonest = -1;
    for (int i = 1; i <= max_seats && i < BC_MAX_PLAYERS; i++) {
        if (mgr->peers[i].state != PEER_EMPTY) continue;
        if (burning && burning[i] > 0.0f) {
            if (soonest < 0 || burning[i] < burning[soonest]) soonest = i;
            continue;
        }
        if (!mgr->vacated[i] || now_ms - mgr->vacated_ms[i] > BC_SEAT_REST_MS)
            return take_seat(mgr, i, addr);
        if (longest < 0 || now_ms - mgr->vacated_ms[i] > now_ms - mgr->vacated_ms[longest])
            longest = i;
    }
    if (longest < 0) longest = soonest;
    return longest < 0 ? -1 : take_seat(mgr, longest, addr);
}

void bc_peers_vacate(bc_peer_mgr_t *mgr, int slot, u32 now_ms)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS || mgr->peers[slot].object_id == -1) return;
    mgr->vacated[slot] = true;
    mgr->vacated_ms[slot] = now_ms;
    TEL("seat.rested", slot, TEL_N("ms", BC_SEAT_REST_MS));
}

void bc_peers_remove(bc_peer_mgr_t *mgr, int slot)
{
    if (slot < 0 || slot >= BC_MAX_PLAYERS) return;
    if (mgr->peers[slot].state == PEER_EMPTY) return;

    TEL("seat.freed", slot, TEL_N("state", mgr->peers[slot].state),
        TEL_N("seats", mgr->count - 1),
        TEL_N("unacked", mgr->peers[slot].reliable_out.count +
                         mgr->peers[slot].system_out.count));

    bc_inbox_tell(&mgr->peers[slot].inbox, slot);
    bc_reliable_clear(&mgr->peers[slot].reliable_out);
    bc_reliable_clear(&mgr->peers[slot].system_out);

    /* Zero the entire struct to prevent stale data (last_recv_time, reliable
     * queue, etc.) from triggering spurious timeouts if the slot is reused.
     * Use volatile to prevent the -O2 dead-store elimination bug. */
    volatile u8 *dst = (volatile u8 *)&mgr->peers[slot];
    for (size_t b = 0; b < sizeof(bc_peer_t); b++)
        dst[b] = 0;
    {
        volatile i32 *oid = (volatile i32 *)&mgr->peers[slot].object_id;
        *oid = -1;
        volatile i32 *cid = (volatile i32 *)&mgr->peers[slot].class_index;
        *cid = -1;
    }
    mgr->count--;
}

int bc_peers_timeout(bc_peer_mgr_t *mgr, u32 now_ms, u32 timeout_ms)
{
    int removed = 0;
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        if (mgr->peers[i].state == PEER_EMPTY) continue;
        if ((i32)(now_ms - mgr->peers[i].last_recv_time) > (i32)timeout_ms) {
            bc_peers_remove(mgr, i);
            removed++;
        }
    }
    return removed;
}
