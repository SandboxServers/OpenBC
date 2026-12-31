/* The checksum phase has a short deadline to a peer's first validated round
 * (bc_peer_first_answer_overdue), counted from join_start, and one address may have only
 * so many joins in progress at once (bc_unfinished_from_addr). Both are pure and driven
 * here with a local peer table, so no network or 30 s wait is needed. */
#include "test_util.h"

#include "openbc/peer.h"
#include "openbc/reliable.h"        /* BC_FIRST_ANSWER_MS */

#include <string.h>

#define NOW 1000000u

/* A seat that has been checksumming past the deadline without its first round, and nothing
 * else, is overdue. */
TEST(no_first_answer_in_time_is_overdue)
{
    bc_peer_t p;
    memset(&p, 0, sizeof(p));
    p.state          = PEER_CHECKSUMMING;
    p.captain        = false;
    p.checksum_round = 0;
    p.join_start     = NOW - (BC_FIRST_ANSWER_MS + 1000u);

    ASSERT_EQ_INT(1, (int)bc_peer_first_answer_overdue(&p, NOW));
}

/* Still inside the deadline: not overdue. */
TEST(within_the_deadline_is_not_overdue)
{
    bc_peer_t p;
    memset(&p, 0, sizeof(p));
    p.state          = PEER_CHECKSUMMING;
    p.checksum_round = 0;
    p.join_start     = NOW - (BC_FIRST_ANSWER_MS - 5000u);

    ASSERT_EQ_INT(0, (int)bc_peer_first_answer_overdue(&p, NOW));
}

/* A first round has already validated (checksum_round advanced), or the final state was
 * reached, or it is one of our own captains: the longer limit applies, not this one. */
TEST(a_peer_that_has_answered_is_left_alone)
{
    bc_peer_t p;
    memset(&p, 0, sizeof(p));
    p.state          = PEER_CHECKSUMMING;
    p.join_start     = NOW - (BC_FIRST_ANSWER_MS + 1000u);

    p.checksum_round = 1;                                  /* round 0 validated */
    ASSERT_EQ_INT(0, (int)bc_peer_first_answer_overdue(&p, NOW));

    p.checksum_round = 0;
    p.state          = PEER_CHECKSUMMING_FINAL;            /* all rounds done */
    ASSERT_EQ_INT(0, (int)bc_peer_first_answer_overdue(&p, NOW));

    p.state          = PEER_CHECKSUMMING;
    p.captain        = true;                               /* our own */
    ASSERT_EQ_INT(0, (int)bc_peer_first_answer_overdue(&p, NOW));
}

/* The count is of connected-but-not-in-game seats for one address, captains and seats in
 * the game aside. */
TEST(unfinished_seats_are_counted_per_address)
{
    static bc_peer_mgr_t mgr;   /* static: the manager is large; keep it off the stack */
    bc_peers_init(&mgr);
    const u32 x = 0x02020202u;      /* one address */
    const u32 y = 0x03030303u;      /* another */

    mgr.peers[1].state = PEER_CHECKSUMMING;       mgr.peers[1].addr.ip = x;
    mgr.peers[2].state = PEER_WAITING;            mgr.peers[2].addr.ip = x;
    mgr.peers[3].state = PEER_CONNECTING;         mgr.peers[3].addr.ip = x;
    mgr.peers[4].state = PEER_CHECKSUMMING_FINAL; mgr.peers[4].addr.ip = x;
    mgr.peers[5].state = PEER_IN_GAME;            mgr.peers[5].addr.ip = x;   /* not counted */
    mgr.peers[6].state = PEER_CHECKSUMMING;       mgr.peers[6].addr.ip = x;
    mgr.peers[6].captain = true;                                             /* not counted */
    mgr.peers[7].state = PEER_CHECKSUMMING;       mgr.peers[7].addr.ip = y;

    ASSERT_EQ_INT(4, bc_unfinished_from_addr(&mgr, x));
    ASSERT_EQ_INT(1, bc_unfinished_from_addr(&mgr, y));
    ASSERT_EQ_INT(0, bc_unfinished_from_addr(&mgr, 0x04040404u));
}

/* With a mod the game reads the mod's scripts as it joins and may say nothing while it
 * does: it has 60 s, for the answer and for silence alike, and only until it has answered. */
TEST(with_a_mod_the_first_answer_has_longer)
{
    bc_peer_t p;
    memset(&p, 0, sizeof(p));
    p.state          = PEER_CHECKSUMMING;
    p.join_start     = NOW - 40000u;
    ASSERT_EQ_INT(1, (int)bc_peer_first_answer_overdue(&p, NOW));
    ASSERT_EQ_INT(BC_SILENCE_LIMIT_MS, (int)bc_peer_silence_limit_ms(&p));

    bc_first_answer_ms = BC_FIRST_ANSWER_MODDED_MS;
    ASSERT_EQ_INT(0, (int)bc_peer_first_answer_overdue(&p, NOW));
    ASSERT_EQ_INT(60000, (int)bc_peer_silence_limit_ms(&p));
    p.join_start = NOW - 61000u;
    ASSERT_EQ_INT(1, (int)bc_peer_first_answer_overdue(&p, NOW));

    p.checksum_round = 1;
    ASSERT_EQ_INT(BC_SILENCE_LIMIT_MS, (int)bc_peer_silence_limit_ms(&p));
    p.checksum_round = 0;
    p.state = PEER_IN_GAME;
    ASSERT_EQ_INT(BC_SILENCE_LIMIT_MS, (int)bc_peer_silence_limit_ms(&p));
    bc_first_answer_ms = BC_FIRST_ANSWER_MS;
}

TEST_MAIN_BEGIN()
    RUN(with_a_mod_the_first_answer_has_longer);
    RUN(no_first_answer_in_time_is_overdue);
    RUN(within_the_deadline_is_not_overdue);
    RUN(a_peer_that_has_answered_is_left_alone);
    RUN(unfinished_seats_are_counted_per_address);
TEST_MAIN_END()
