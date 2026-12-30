/*
 * test_security_join.c — a join that never finishes loses its seat; a real wait keeps it.
 *
 * bc_peer_join_overdue() decides whether a peer has held a seat too long without
 * finishing its checksum rounds. The silence timer already drops a peer that goes
 * quiet; this catches one that keeps sending keepalives but never completes the join.
 * The lobby and the between-rounds wait must never be judged overdue, and our own
 * captains are exempt.
 */

#include "test_util.h"
#include "openbc/peer.h"
#include "openbc/reliable.h"

/* The third argument is when the file-check rounds began; the deadline counts from there
 * (join_start), a field of its own so the file-box timer on state_time cannot move it. */
static bc_peer_t a_peer(peer_state_t state, bool captain, u32 join_start)
{
    bc_peer_t p;
    memset(&p, 0, sizeof(p));
    p.state = state;
    p.captain = captain;
    p.join_start = join_start;
    return p;
}

#define NOW 10000000u

TEST(a_stuck_checksumming_peer_is_overdue)
{
    bc_peer_t p = a_peer(PEER_CHECKSUMMING, false, NOW - BC_JOIN_LIMIT_MS - 1);
    ASSERT(bc_peer_join_overdue(&p, NOW));

    bc_peer_t f = a_peer(PEER_CHECKSUMMING_FINAL, false, NOW - BC_JOIN_LIMIT_MS - 1);
    ASSERT(bc_peer_join_overdue(&f, NOW));
}

TEST(a_checksumming_peer_within_the_budget_keeps_its_seat)
{
    bc_peer_t p = a_peer(PEER_CHECKSUMMING, false, NOW - (BC_JOIN_LIMIT_MS / 2));
    ASSERT(!bc_peer_join_overdue(&p, NOW));

    /* exactly at the limit is not yet over it */
    bc_peer_t edge = a_peer(PEER_CHECKSUMMING, false, NOW - BC_JOIN_LIMIT_MS);
    ASSERT(!bc_peer_join_overdue(&edge, NOW));
}

TEST(lobby_and_between_rounds_are_never_overdue)
{
    /* Both can last a long time legitimately and are not part of the join handshake. */
    bc_peer_t lobby = a_peer(PEER_LOBBY, false, NOW - 10 * BC_JOIN_LIMIT_MS);
    ASSERT(!bc_peer_join_overdue(&lobby, NOW));

    bc_peer_t waiting = a_peer(PEER_WAITING, false, NOW - 10 * BC_JOIN_LIMIT_MS);
    ASSERT(!bc_peer_join_overdue(&waiting, NOW));

    bc_peer_t playing = a_peer(PEER_IN_GAME, false, NOW - 10 * BC_JOIN_LIMIT_MS);
    ASSERT(!bc_peer_join_overdue(&playing, NOW));
}

TEST(our_own_captains_are_exempt)
{
    bc_peer_t cap = a_peer(PEER_CHECKSUMMING_FINAL, true, NOW - 10 * BC_JOIN_LIMIT_MS);
    ASSERT(!bc_peer_join_overdue(&cap, NOW));
}

TEST(a_join_begun_after_the_loop_read_its_clock_is_not_overdue)
{
    /* bc_waiting_tick() lets in who waited for the round in the same pass, a moment
     * after the main loop read the time it judges them by. */
    bc_peer_t p = a_peer(PEER_CHECKSUMMING, false, NOW + 1);
    ASSERT(!bc_peer_join_overdue(&p, NOW));

    /* and the clock itself may go round in between */
    bc_peer_t round = a_peer(PEER_CHECKSUMMING, false, 5u);
    ASSERT(!bc_peer_join_overdue(&round, 0xFFFFFFF0u));
}

TEST_MAIN_BEGIN()
    RUN(a_stuck_checksumming_peer_is_overdue);
    RUN(a_checksumming_peer_within_the_budget_keeps_its_seat);
    RUN(lobby_and_between_rounds_are_never_overdue);
    RUN(our_own_captains_are_exempt);
    RUN(a_join_begun_after_the_loop_read_its_clock_is_not_overdue);
TEST_MAIN_END()
