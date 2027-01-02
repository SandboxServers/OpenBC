/* ports: 27811-27815 */
/* A player whose port changes in mid-match (NET-09), with the server's own code. */
#include "test_util.h"

#include "../src/server/server_rebind.h"

#include "openbc/cipher.h"
#include "openbc/opcodes.h"
#include "openbc/player_ids.h"
#include "openbc/server_state.h"

#include <string.h>
#ifdef _WIN32
#  include <winsock2.h>
#  include <windows.h>
#else
#  include <arpa/inet.h>
#  include <unistd.h>
#  define Sleep(ms) usleep((ms) * 1000)
#endif

#define BASE 27811

static bc_socket_t g_here[4];       /* old, new, another, the second player */
static bc_addr_t g_at[4];

static void open_all(void)
{
    bc_net_init();
    ASSERT(bc_socket_open(&g_socket, BASE));
    for (int i = 0; i < 4; i++) {
        ASSERT(bc_socket_open(&g_here[i], (u16)(BASE + 1 + i)));
        g_at[i].ip = htonl(0x7F000001);
        g_at[i].port = htons((u16)(BASE + 1 + i));
    }
}

static void drain(void)
{
    u8 buf[2048];
    bc_addr_t from;
    Sleep(20);
    for (int i = 0; i < 4; i++)
        while (bc_socket_recv(&g_here[i], &from, buf, sizeof(buf)) > 0) {}
}

/* The numbers of the messages that reached one address. */
static int heard(int who, u16 *seq, int max)
{
    u8 buf[2048];
    bc_addr_t from;
    int len, n = 0;
    Sleep(20);
    while ((len = bc_socket_recv(&g_here[who], &from, buf, sizeof(buf))) > 0) {
        bc_packet_t pkt;
        alby_cipher_decrypt(buf, (size_t)len);
        if (!bc_transport_parse(buf, len, &pkt)) continue;
        for (int i = 0; i < pkt.msg_count && n < max; i++) seq[n++] = pkt.msgs[i].seq;
    }
    return n;
}

static int seat(const bc_addr_t *addr)
{
    const int slot = bc_peers_add(&g_peers, addr);
    g_peers.peers[slot].state = PEER_IN_GAME;
    g_peers.peers[slot].last_recv_time = 1000;
    g_peers.peers[slot].reliable_out.next_seq = 40;
    bc_player_id_take(&g_player_ids, slot, 1000);
    return slot;
}

static int g_one, g_two;

static void fresh(void)
{
    drain();
    bc_rebind_reset();
    bc_peers_init(&g_peers);
    g_peers.peers[0].state = PEER_IN_GAME;      /* the server's own seat */
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    g_one = seat(&g_at[0]);
    g_two = seat(&g_at[3]);
}

static bc_packet_t from_seat(int slot)
{
    bc_packet_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.direction = (u8)bc_player_id_of(&g_player_ids, slot);
    return pkt;
}

static bc_packet_t answers(int slot, const u16 *seq, int n)
{
    bc_packet_t pkt = from_seat(slot);
    pkt.msg_count = n;
    for (int i = 0; i < n; i++) {
        pkt.msgs[i].type = BC_TRANSPORT_ACK;
        pkt.msgs[i].seq = seq[i];
    }
    return pkt;
}

static int say(int who, bc_packet_t pkt, u32 now)
{
    return bc_rebind_packet(&g_at[who], &pkt, now);
}

static bool at(int slot, int who) { return bc_addr_equal(&g_peers.peers[slot].addr, &g_at[who]); }

/* Ask from address who at time now; the four numbers it was sent. */
static void asked(int who, u32 now, u16 seq[4])
{
    const int r = say(who, from_seat(g_one), now);
    ASSERT_EQ_INT(0, r);
    const int got = heard(who, seq, 4);
    ASSERT_EQ_INT(4, got);
}

TEST(a_new_port_that_answers_takes_the_seat)
{
    fresh();
    u16 seq[4], other[4];
    asked(1, 5000, seq);
    for (int i = 0; i < 4; i++) ASSERT(seq[i] >= 40 + 0x4000);
    ASSERT_EQ_INT(40, g_peers.peers[g_one].reliable_out.next_seq);
    ASSERT(at(g_one, 0));
    /* nothing went to anybody else */
    ASSERT_EQ_INT(0, heard(0, other, 4) + heard(3, other, 4));
    /* three of four, twice over, is not enough */
    ASSERT_EQ_INT(0, say(1, answers(g_one, seq, 3), 5050));
    ASSERT_EQ_INT(0, say(1, answers(g_one, seq, 3), 5060));
    ASSERT(at(g_one, 0));
    ASSERT_EQ_INT(g_one, say(1, answers(g_one, seq + 3, 1), 5100));
    ASSERT(at(g_one, 1));
    ASSERT(at(g_two, 3));
}

TEST(the_old_port_speaking_ends_the_asking)
{
    fresh();
    u16 seq[4];
    asked(1, 5000, seq);
    g_peers.peers[g_one].last_recv_time = 5100;
    bc_rebind_heard(g_one);
    ASSERT_EQ_INT(-1, say(1, answers(g_one, seq, 4), 5200));
    ASSERT(at(g_one, 0));
}

TEST(only_the_quiet_seat_of_the_same_address_is_asked_for)
{
    fresh();
    u16 seq[4];
    /* the number of a player who has just spoken */
    g_peers.peers[g_two].last_recv_time = 5000;
    ASSERT_EQ_INT(-1, say(1, from_seat(g_two), 5500));
    /* the right number from another machine */
    bc_addr_t elsewhere = g_at[1];
    elsewhere.ip = htonl(0x7F000002);
    bc_packet_t pkt = from_seat(g_one);
    ASSERT_EQ_INT(-1, bc_rebind_packet(&elsewhere, &pkt, 5500));
    /* a number nobody has */
    pkt.direction = 0x77;
    ASSERT_EQ_INT(-1, say(1, pkt, 5500));
    /* a connect, which asks for a seat of its own */
    pkt = from_seat(g_one);
    pkt.direction = BC_DIR_INIT;
    ASSERT_EQ_INT(-1, say(1, pkt, 5500));
    pkt = from_seat(g_one);
    pkt.msg_count = 1;
    pkt.msgs[0].type = BC_TRANSPORT_CONNECT;
    ASSERT_EQ_INT(-1, say(1, pkt, 5500));
    /* the server's own captain, and a player being refused */
    g_peers.peers[g_one].captain = true;
    ASSERT_EQ_INT(-1, say(1, from_seat(g_one), 5500));
    g_peers.peers[g_one].captain = false;
    g_peers.peers[g_one].state = PEER_REFUSED;
    ASSERT_EQ_INT(-1, say(1, from_seat(g_one), 5500));
    ASSERT_EQ_INT(0, heard(1, seq, 4));
}

TEST(wrong_answers_end_the_asking_and_it_can_be_asked_again_later)
{
    fresh();
    u16 seq[4], wrong[8], more[4];
    asked(1, 5000, seq);
    /* old messages acknowledged again are no guesses */
    const u16 old[4] = { 1, 2, 38, 39 };
    ASSERT_EQ_INT(0, say(1, answers(g_one, old, 4), 5010));
    ASSERT_EQ_INT(0, say(1, answers(g_one, old, 4), 5020));
    for (u16 i = 0, n = 0; n < 8; i++) {
        const u16 guess = (u16)(40 + 0x4000 + i);
        if (guess != seq[0] && guess != seq[1] && guess != seq[2] && guess != seq[3])
            wrong[n++] = guess;
    }
    ASSERT_EQ_INT(0, say(1, answers(g_one, wrong, 8), 5030));
    /* the right ones now are too late, and a flood gets nothing sent */
    for (int i = 0; i < 20; i++) ASSERT_EQ_INT(-1, say(1, answers(g_one, seq, 4), 5100 + (u32)i));
    ASSERT_EQ_INT(0, heard(1, more, 4));
    ASSERT(at(g_one, 0));
    /* after the wait, with new numbers */
    asked(1, 9000, more);
    ASSERT(memcmp(more, seq, sizeof(seq)) != 0);
    ASSERT_EQ_INT(g_one, say(1, answers(g_one, more, 4), 9050));
}

TEST(an_address_that_never_answers_is_dropped)
{
    fresh();
    u16 seq[4], again[4];
    asked(1, 5000, seq);
    /* sent once more, no further */
    ASSERT_EQ_INT(0, say(1, from_seat(g_one), 6100));
    ASSERT_EQ_INT(4, heard(1, again, 4));
    ASSERT(memcmp(seq, again, sizeof(seq)) == 0);
    ASSERT_EQ_INT(0, say(1, from_seat(g_one), 7100));
    ASSERT_EQ_INT(0, heard(1, again, 4));
    /* a second address waits for the first to end */
    ASSERT_EQ_INT(-1, say(2, from_seat(g_one), 7200));
    ASSERT_EQ_INT(0, heard(2, again, 4));
    ASSERT_EQ_INT(-1, say(2, from_seat(g_one), 8100));
    ASSERT(at(g_one, 0));
    asked(2, 12000, seq);
}

TEST(a_player_held_up_takes_the_seat_back)
{
    fresh();
    u16 seq[4];
    asked(1, 5000, seq);
    ASSERT_EQ_INT(g_one, say(1, answers(g_one, seq, 4), 5100));
    ASSERT_EQ_INT(g_one, say(0, from_seat(g_one), 6000));
    ASSERT(at(g_one, 0));
    /* but not long after */
    fresh();
    asked(1, 5000, seq);
    ASSERT_EQ_INT(g_one, say(1, answers(g_one, seq, 4), 5100));
    g_peers.peers[g_one].last_recv_time = 10000;    /* speaking where it now is */
    ASSERT_EQ_INT(-1, say(0, from_seat(g_one), 5100 + BC_REBIND_GRACE_MS + 1));
    ASSERT(at(g_one, 1));
}

TEST(covering_the_numbers_behind_a_high_counter_moves_nobody)
{
    /* Near 65535 the probes are long past, where a moved game's own repeats are:
     * somebody who receives nothing acknowledges every number there is. */
    fresh();
    g_peers.peers[g_one].reliable_out.next_seq = 0xF000;
    u16 seq[4];
    asked(1, 5000, seq);
    for (u32 first = 0xB000; first < 0xD000; first += 8) {
        u16 guess[8];
        for (int i = 0; i < 8; i++) guess[i] = (u16)(first + (u32)i);
        const int said = say(1, answers(g_one, guess, 8), 5100);
        ASSERT(said <= 0);
    }
    ASSERT(at(g_one, 0));
    ASSERT_EQ_INT(0, heard(1, seq, 4));
}

TEST(a_moved_game_repeating_old_answers_is_not_refused)
{
    fresh();
    u16 seq[4], old[8];
    asked(1, 5000, seq);
    for (int i = 0; i < 8; i++) old[i] = (u16)(30 + i);
    for (int i = 0; i < 12; i++) ASSERT_EQ_INT(0, say(1, answers(g_one, old, 8), 5100));
    const int said = say(1, answers(g_one, seq, 4), 5200);
    ASSERT_EQ_INT(g_one, said);
}

TEST(no_probe_passes_65535)
{
    /* The original keeps, and does not throw away, a number that wrapped round. */
    const u16 high[3] = { 0xAFFF, 0xB000, 0xFFF0 };
    for (int c = 0; c < 3; c++) {
        for (int round = 0; round < 20; round++) {
            fresh();
            g_peers.peers[g_one].reliable_out.next_seq = high[c];
            u16 seq[4];
            asked(1, 5000, seq);
            for (int i = 0; i < 4; i++) {
                const int age = (int)seq[i] - (int)high[c];
                ASSERT(age >= 0x4000 || (age < -0x1000 && age >= -0x4000));
            }
        }
    }
}

TEST_MAIN_BEGIN()
    open_all();
    RUN(a_new_port_that_answers_takes_the_seat);
    RUN(the_old_port_speaking_ends_the_asking);
    RUN(only_the_quiet_seat_of_the_same_address_is_asked_for);
    RUN(wrong_answers_end_the_asking_and_it_can_be_asked_again_later);
    RUN(an_address_that_never_answers_is_dropped);
    RUN(a_player_held_up_takes_the_seat_back);
    RUN(covering_the_numbers_behind_a_high_counter_moves_nobody);
    RUN(a_moved_game_repeating_old_answers_is_not_refused);
    RUN(no_probe_passes_65535);
TEST_MAIN_END()
