/* A datagram from 0.0.0.0:0 must never be matched to a seat -- least of all slot 0, the
 * server's own seat, whose address is all zero. Matching it would hand an all-zero source
 * the server's own place, past the password, the ban list and the checksums. bc_peers_find
 * searches from slot 1; the receive path drops a zero source outright (not unit-tested here
 * -- it needs a spoofed datagram -- but exercised by the network suite). */
#include "test_util.h"

#include "openbc/net.h"
#include "openbc/peer.h"

#include <string.h>

TEST(the_servers_own_seat_is_never_matched)
{
    static bc_peer_mgr_t mgr;   /* static: the manager is large; keep it off the stack */
    bc_peers_init(&mgr);
    /* Slot 0 as the server sets it: in the lobby, address all zero. */
    mgr.peers[0].state = PEER_LOBBY;
    memset(&mgr.peers[0].addr, 0, sizeof(mgr.peers[0].addr));

    const bc_addr_t zero = { 0, 0 };            /* a datagram from 0.0.0.0:0 */
    ASSERT_EQ_INT(-1, bc_peers_find(&mgr, &zero));
}

TEST(a_real_peer_is_still_found)
{
    static bc_peer_mgr_t mgr;   /* static: the manager is large; keep it off the stack */
    bc_peers_init(&mgr);
    mgr.peers[0].state = PEER_LOBBY;            /* the server's own seat */

    const bc_addr_t a = { 0x0100007fu, 0x1234u };   /* 127.0.0.1:x, network order */
    mgr.peers[3].state = PEER_IN_GAME;
    mgr.peers[3].addr = a;

    ASSERT_EQ_INT(3, bc_peers_find(&mgr, &a));

    const bc_addr_t other = { 0x0100007fu, 0x9999u };
    ASSERT_EQ_INT(-1, bc_peers_find(&mgr, &other));
}

TEST_MAIN_BEGIN()
    RUN(the_servers_own_seat_is_never_matched);
    RUN(a_real_peer_is_still_found);
TEST_MAIN_END()
