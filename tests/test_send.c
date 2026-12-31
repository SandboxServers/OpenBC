/* ports: any free */
/* What counts as sent: only what left in a packet. A suite of its own because it
 * sends over a socket, and the suites that do are not run on Windows. */

#include "test_util.h"
#include "openbc/log.h"
#include "openbc/net.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"

#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
typedef int name_len_t;
#else
#  include <netinet/in.h>
#  include <sys/socket.h>
typedef socklen_t name_len_t;
#endif

/* Player 2 alone in the game, at an address of this computer. */
static bool a_line_to_a_player(void)
{
    static bool open;
    const u8 ip[4] = { 127, 0, 0, 1 }, port[2] = { 0, 9 };
    u32 here;
    memcpy(&here, ip, 4);
    if (!open) open = bc_net_init() && bc_socket_open_at(&g_socket, here, 0);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_reliable_clear(&g_peers.peers[2].system_out);
    bc_outbox_init(&g_peers.peers[2].outbox);
    g_peers.peers[2].state = PEER_IN_GAME;
    memcpy(&g_peers.peers[2].addr.ip, ip, 4);
    memcpy(&g_peers.peers[2].addr.port, port, 2);
    return open;
}

/* A server held up between queuing a message and sending it sends it once: the wait
 * before it goes again runs from the sending, as in the original. */
TEST(a_message_held_up_before_it_leaves_is_sent_once)
{
    ASSERT(a_line_to_a_player());
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    const u8 payload[2] = { 0x2C, 0 };
    ASSERT(bc_queue_reliable(2, payload, 2));
    q->first->first_ms = q->first->sent_ms = bc_ms_now() - 5000;     /* the hold-up */
    const u32 again = g_stats.reliable_retransmits;
    bc_resend_overdue(2, bc_ms_now());
    ASSERT_EQ_INT((int)(g_stats.reliable_retransmits - again), 0);
    /* Unanswered, it does go again. */
    bc_resend_overdue(2, bc_ms_now() + 5000);
    ASSERT_EQ_INT((int)(g_stats.reliable_retransmits - again), 1);
    bc_reliable_clear(q);
}

/* Unless --no-fresh-music, a new ship is followed by "mission started", for nobody in
 * particular, and nothing else is: not a torpedo, which 0x02 brings a newcomer too. */
TEST(a_new_ship_starts_the_music_afresh)
{
    ASSERT(a_line_to_a_player());
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    const u8 ship[8] = { BC_OP_OBJ_CREATE_TEAM }, other[2] = { 0x2C, 0 };
    const u8 afresh[17] = { 0x06, 0x01, 0x01, 0, 0, 0x15, 0, 0x80, 0 };
    ASSERT(g_fresh_music);
    g_fresh_music = false;
    ASSERT(bc_queue_reliable(2, ship, sizeof(ship)));
    ASSERT_EQ_INT(q->count, 1);
    g_fresh_music = true;
    ASSERT(bc_queue_reliable(2, other, sizeof(other)));
    ASSERT_EQ_INT(q->count, 2);
    ASSERT(bc_queue_reliable(2, ship, sizeof(ship)));
    ASSERT_EQ_INT(q->count, 4);
    ASSERT(q->last->len >= (int)sizeof(afresh));
    ASSERT(memcmp(q->last->data + q->last->len - sizeof(afresh), afresh, sizeof(afresh)) == 0);
    const u8 torpedo[8] = { BC_OP_OBJ_CREATE, 0, 0x09, 0x80 };
    const u8 nobodys[8] = { BC_OP_OBJ_CREATE, 0, 0x08, 0x80 };
    ASSERT(bc_queue_reliable(2, torpedo, sizeof(torpedo)));
    ASSERT_EQ_INT(q->count, 5);
    ASSERT(bc_queue_reliable(2, nobodys, sizeof(nobodys)));
    ASSERT_EQ_INT(q->count, 7);
    bc_reliable_clear(q);
}

/* Whoever is still loading gets no ship, by any way: the client's script stops on it. */
TEST(no_ship_goes_to_a_player_who_is_loading)
{
    ASSERT(a_line_to_a_player());
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    const u8 ship[8] = { BC_OP_OBJ_CREATE_TEAM }, nobodys[8] = { BC_OP_OBJ_CREATE, 0, 0x08, 0x80 };
    const u8 other[2] = { 0x2C, 0 };
    g_peers.peers[2].state = PEER_LOBBY;
    ASSERT(!bc_queue_reliable(2, ship, sizeof(ship)));
    ASSERT(!bc_queue_reliable(2, nobodys, sizeof(nobodys)));
    ASSERT_EQ_INT(q->count, 0);
    ASSERT(bc_queue_reliable(2, other, sizeof(other)));
    ASSERT_EQ_INT(q->count, 1);
    bc_reliable_clear(q);
}

/* A message that finds the packet full flushes it and waits for the next one: it has
 * not been sent, and neither has a part of a long one that is still to go. */
TEST(what_a_full_packet_leaves_behind_is_not_taken_for_sent)
{
    ASSERT(a_line_to_a_player());
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    u8 payload[600] = { 0x2C };
    for (int i = 0; i < 3; i++) ASSERT(bc_queue_reliable(2, payload, 200));
    ASSERT_EQ_INT(q->count, 3);
    ASSERT(!q->first->unsent && !q->first->next->unsent);
    ASSERT(q->last->unsent);
    bc_flush_peer(2);
    ASSERT(!q->last->unsent);

    bc_reliable_clear(q);
    ASSERT(bc_queue_reliable(2, payload, 600));          /* two parts */
    ASSERT_EQ_INT(q->count, 2);
    ASSERT(!q->first->unsent);
    ASSERT(q->last->unsent);
    bc_flush_peer(2);
    ASSERT(!q->last->unsent);

    /* A packet the computer would not take has not left either. (No system sends on a
     * closed socket; to port 0 Windows does.) */
    bc_reliable_clear(q);
    bc_socket_close(&g_socket);
    ASSERT(bc_queue_reliable(2, payload, 2));
    bc_flush_peer(2);
    ASSERT(q->first->unsent);
    bc_reliable_clear(q);
}

/* A server must not start beside a program that holds its port on one address: that one
 * would be sent what players there send. */
TEST(the_servers_port_is_not_shared_with_one_who_holds_it_on_one_address)
{
    const u8 one[4] = { 127, 0, 0, 1 };
    u32 here;
    memcpy(&here, one, 4);
    ASSERT(bc_net_init());
    bc_socket_t other, ours;
    ASSERT(bc_socket_open_at(&other, here, 0));
    struct sockaddr_in at;
    name_len_t len = sizeof(at);
    ASSERT(getsockname(other.fd, (struct sockaddr *)&at, &len) == 0);
    const u16 port = ntohs(at.sin_port);

    ASSERT(!bc_socket_open_server(&ours, 0, port));             /* on every address */
    ASSERT(!bc_socket_open_server(&ours, here, port));
    bc_socket_close(&other);

    /* Free again, it is ours, and ours again at once after. On one address only: a
     * test that listens on every one has Windows ask its owner about it. */
    ASSERT(bc_socket_open_server(&ours, here, port));
    bc_socket_close(&ours);
    ASSERT(bc_socket_open_server(&ours, here, port));
    bc_socket_close(&ours);
}

TEST_MAIN_BEGIN()
    RUN(the_servers_port_is_not_shared_with_one_who_holds_it_on_one_address);
    RUN(a_message_held_up_before_it_leaves_is_sent_once);
    RUN(a_new_ship_starts_the_music_afresh);
    RUN(no_ship_goes_to_a_player_who_is_loading);
    RUN(what_a_full_packet_leaves_behind_is_not_taken_for_sent);
TEST_MAIN_END()
