/* ports: 29985-29987 29989 */
#define TEST_CAN_SPLIT
#include "test_util.h"
#include "test_harness.h"
#include "openbc/access.h"
#include "openbc/handshake.h"
#include "openbc/gamespy.h"
#include "openbc/reliable.h"
#include "openbc/server_dispatch.h"
#include "openbc/game_builders.h"
#include "openbc/server_handshake.h"
#include "openbc/server_door.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/event_bus.h"
#include "openbc/module_loader.h"
#include "openbc/telemetry.h"
#ifndef _WIN32
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#ifdef _WIN32
#define SD_SERVER "build\\openbc-server.exe"
#define popen  _popen
#define pclose _pclose
#else
#define SD_SERVER "build/openbc-server"
#endif

/*
 * Coming and going, with the server's own code in this process, so that 45 seconds
 * need not pass. The last two cases need the real program.
 */

#define SD_SERVER_PORT test_part_port(29985)
#define SD_PORT        ((u16)test_part_port(29986))
#define SD_LAN_PORT    test_part_port(29987)
#define SD_TEL         "test_door_tel.jsonl"
#define SD_MANIFEST    "tests/fixtures/manifest.json"
#define SD_GAME_DIR    "tests/fixtures/"

typedef struct {
    bc_socket_t sock;
    u8  dir;                   /* 0xFF until it has an ID */
} guest_t;

typedef struct {
    int count;
    struct { u8 type, flags; u16 seq; int len; u8 body[BC_MAX_PACKET_SIZE]; } m[32];
    int packets;
} got_t;

/* A guest that is not open yet: closing it does nothing. */
#define NO_GUEST { { -1 }, 0 }

/* Datagrams the tests have sent to the server, and it has read. A look after a fixed
 * few milliseconds finds nothing on a machine slow to deliver, so what was said is
 * waited for, and so is the first packet of an answer. */
static int g_said, g_read;
#define HEAR_WAIT_MS 250      /* how long it is listened for one before there is none */

static void take_packets(void)
{
    u8 buf[2048];
    bc_addr_t from;
    int len;
    const u32 began = bc_ms_now();
    do {
        Sleep(5);
        while ((len = bc_socket_recv(&g_socket, &from, buf, sizeof(buf))) > 0) {
            bc_handle_packet(&from, buf, len);
            g_read++;
        }
    } while (g_read < g_said && bc_ms_now() - began < 5000);
    g_said = g_read;            /* what is lost by now is not waited for again */
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY) bc_flush_peer(i);
}

static void say(guest_t *g, const u8 *msgs, int len, int count)
{
    const bc_addr_t server = { htonl(0x7F000001), htons(SD_PORT) };
    u8 pkt[BC_MAX_PACKET_SIZE];
    pkt[0] = g->dir;
    pkt[1] = (u8)count;
    memcpy(pkt + 2, msgs, (size_t)len);
    alby_cipher_encrypt(pkt, (size_t)len + 2);
    if (bc_socket_send(&g->sock, &server, pkt, len + 2) == len + 2) g_said++;
}

/* A datagram from this test's server, or nothing. A guest's socket gets whatever is
 * sent to its port, and ports come round again: the server of another part of this
 * test, still repeating itself to a guest that has gone, was taken for the answer. */
static int from_server(guest_t *g, u8 *buf, int size)
{
    bc_addr_t from;
    int len;
    while ((len = bc_socket_recv(&g->sock, &from, buf, size)) > 0)
        if (from.ip == htonl(0x7F000001) && from.port == htons(SD_PORT)) break;
    return len;
}

static int first_datagram(guest_t *g, u8 *buf, int size)
{
    const u32 began = bc_ms_now();
    int len;
    do {
        Sleep(5);
        len = from_server(g, buf, size);
    } while (len <= 0 && bc_ms_now() - began < HEAR_WAIT_MS);
    return len;
}

/* Everything that has arrived for a client, in order. */
static void hear(guest_t *g, got_t *got)
{
    u8 buf[2048];
    int len;
    memset(got, 0, sizeof(*got));
    for (len = first_datagram(g, buf, sizeof(buf)); len > 0;
         len = from_server(g, buf, sizeof(buf))) {
        bc_packet_t pkt;
        alby_cipher_decrypt(buf, (size_t)len);
        got->packets++;
        if (!bc_transport_parse(buf, len, &pkt)) continue;
        for (int i = 0; i < pkt.msg_count && got->count < 32; i++) {
            const bc_transport_msg_t *m = &pkt.msgs[i];
            got->m[got->count].type = m->type;
            got->m[got->count].flags = m->flags;
            got->m[got->count].seq = m->seq;
            got->m[got->count].len = m->payload_len;
            if (m->payload_len > 0)
                memcpy(got->m[got->count].body, m->payload, (size_t)m->payload_len);
            got->count++;
        }
    }
}

static int find_type(const got_t *got, u8 type)
{
    for (int i = 0; i < got->count; i++)
        if (got->m[i].type == type) return i;
    return -1;
}

static bool open_guest(guest_t *g)
{
    g->dir = BC_DIR_INIT;
    return bc_socket_open(&g->sock, 0);
}

/* As a stock client: [03][length|flags][number][ip:4][key:4], empty password. */
static void ask_in(guest_t *g, u8 key)
{
    const u8 msg[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, 1, key, 1, 1, 1, 0, 0 };
    say(g, msg, (int)sizeof(msg), 1);
    take_packets();
}

/* ask_in, saying another address: another computer behind the same sender. */
static void ask_saying(guest_t *g, u8 key, u8 last)
{
    const u8 msg[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, last, key, 1, 1, 1, 0, 0 };
    say(g, msg, (int)sizeof(msg), 1);
    take_packets();
}

static void ack_system(guest_t *g, u8 seq)
{
    const u8 msg[] = { 0x01, seq, 0, 0x02 };
    say(g, msg, (int)sizeof(msg), 1);
}

static void say_goodbye(guest_t *g, u8 id)
{
    const u8 msg[] = { 0x05, 10, 0xC0, 1, 0, id, 127, 0, 0, 1 };
    say(g, msg, (int)sizeof(msg), 1);
}

static bool open_server(int seats)
{
    Sleep(2100);    /* who has just left is not let in again for 2 seconds */
    bc_log_init(LOG_ERROR, NULL);
    if (!bc_net_init() || !bc_socket_open_at(&g_socket, htonl(0x7F000001), SD_PORT)) {
        printf("\n    HARNESS: no server: port %u is in use, by another run of this test?\n    ",
               (unsigned)SD_PORT);
        return false;
    }
    bc_door_forget_callers();
    bc_peers_init(&g_peers);
    g_peers.peers[0].state = PEER_LOBBY;
    g_peers.count = 1;
    g_info.maxplayers = seats;
    g_accept_new_players = true;
    g_no_checksum = true;
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    g_said = g_read = 0;
    return true;
}

static void close_server(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) bc_peers_remove(&g_peers, i);
    bc_door_tick(bc_ms_now() + 100000);    /* forgets everybody */
    bc_socket_close(&g_socket);
    bc_net_shutdown();
}

/* Checks inside the cases must close what they opened. */
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        test_fail++; \
        goto done; \
    } \
} while (0)

/* Comes in from an address of its own and returns the seat it got, -1 for none. */
static int sits_down(int host)
{
    const bc_addr_t from = { htonl(0x7F000000u + (u32)host), htons(SD_PORT + 1) };
    bc_handle_connect(&from, (u32)host);
    return bc_peers_find(&g_peers, &from);
}

static void leaves(int seat, bool had_flown)
{
    if (had_flown) g_peers.peers[seat].object_id = bc_make_ship_id(seat - 1);
    bc_handle_peer_disconnect(seat, false);
}

/* SPAWN-08: a newcomer in the seat of who just left is not seen by a screen that still
 * has the wreck, so that seat is passed over while another is free. */
TEST(a_seat_just_left_is_passed_over)
{
    ASSERT(open_server(3));
    CHECK(sits_down(11) == 1 && sits_down(12) == 2);
    leaves(1, true);
    CHECK(sits_down(13) == 3);          /* not the lowest: that one was just left */
    CHECK(sits_down(14) == 1);          /* the last one is given at once */
    CHECK(sits_down(15) == -1);
    leaves(2, true);
    Sleep(20);
    leaves(1, true);
    CHECK(sits_down(16) == 2);          /* both just left: the one left longer */
    CHECK(sits_down(17) == 1);
    leaves(1, true);
    leaves(2, false);                   /* never had a ship: nothing to rest from */
    CHECK(sits_down(18) == 2);
    leaves(2, false);
    g_peers.vacated_ms[1] -= BC_SEAT_REST_MS + 1;
    CHECK(sits_down(19) == 1);          /* rested: the lowest again */
done:
    close_server();
}

/* Whether the file has a row of this event that holds this. */
static bool told(const char *path, const char *event, const char *held)
{
    static char line[4096];
    char name[64];
    bool found = false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    snprintf(name, sizeof(name), "\"event\":\"%s\"", event);
    while (!found && fgets(line, sizeof(line), f))
        found = strstr(line, name) != NULL && strstr(line, held) != NULL;
    fclose(f);
    return found;
}

TEST(full_server_says_so)
{
    static got_t got;
    guest_t a, b;
    u32 now;
    int i;
    ASSERT(open_server(1));
    ASSERT(open_guest(&a) && open_guest(&b));
    const bc_tel_config_t tel = {
        .sink = "file:" SD_TEL, .run = "r", .machine = "m", .scene = "s",
        .build = "b", .source = "server", .key = "k",
    };
    remove(SD_TEL);
    ASSERT(bc_tel_start(&tel));
    ask_in(&a, 1);
    CHECK(g_peers.peers[1].state == PEER_CHECKSUMMING);

    ask_in(&b, 2);
    now = bc_ms_now();
    hear(&b, &got);
    CHECK(got.packets == 1 && got.count == 3);
    CHECK(got.m[0].type == BC_TRANSPORT_ACK && got.m[0].flags == 0x02);
    CHECK(got.m[1].type == BC_TRANSPORT_CONNECT);
    /* [flags][number:u16][reason][the ID it was given] */
    CHECK(got.m[2].type == BC_TRANSPORT_BOOT && got.m[2].len == 5);
    CHECK(got.m[2].body[0] == 0xC0 && got.m[2].body[1] == 1);
    CHECK(got.m[2].body[3] == BC_BOOT_SERVER_FULL);
    CHECK(got.m[2].body[4] == got.m[1].body[3]);
    CHECK(got.m[2].body[4] > BC_MAX_PLAYERS);    /* nobody else's */
    CHECK(g_peers.count == 2);
    b.dir = got.m[1].body[3];
    bc_tel_stop(60000);    /* returns when done; a full machine is slow */
    /* one player on one seat: the server's own entry takes none of them */
    CHECK(told(SD_TEL, "player.connect", "\"seats_taken\":1,"));
    CHECK(told(SD_TEL, "player.refused", "\"seats_taken\":1,"));

    /* Lost: told again after a second, until it is acknowledged */
    bc_door_tick(now + 500);
    hear(&b, &got);
    CHECK(got.count == 0);
    bc_door_tick(now + 1000);
    hear(&b, &got);
    CHECK(find_type(&got, BC_TRANSPORT_BOOT) >= 0);
    ack_system(&b, 0);
    ack_system(&b, 1);
    take_packets();
    bc_door_tick(now + 10000);
    hear(&b, &got);
    CHECK(got.count == 0);

    /* Its goodbye is acknowledged, also when it has to be repeated */
    for (i = 0; i < 2; i++) {
        say_goodbye(&b, b.dir);
        take_packets();
        hear(&b, &got);
        CHECK(got.count == 1 && got.m[0].type == BC_TRANSPORT_ACK);
        CHECK(got.m[0].seq == 1 && got.m[0].flags == 0x02);
    }
    /* Forgotten, it is still answered, as the original answers anybody's goodbye */
    bc_door_tick(bc_ms_now() + 15100);
    say_goodbye(&b, b.dir);
    take_packets();
    hear(&b, &got);
    CHECK(got.count == 1 && got.m[0].type == BC_TRANSPORT_ACK);

    /* With a seat free, the same player gets in */
    g_info.maxplayers = 2;
    b.dir = BC_DIR_INIT;
    ask_in(&b, 3);
    CHECK(g_peers.count == 3);
done:
    bc_tel_stop(60000);    /* returns when done; a full machine is slow */
    remove(SD_TEL);
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

TEST(refused_player_can_try_again)
{
    static got_t got;
    guest_t b;
    ASSERT(open_server(0));
    ASSERT(open_guest(&b));
    ask_in(&b, 1);
    hear(&b, &got);
    CHECK(find_type(&got, BC_TRANSPORT_BOOT) >= 0);
    ask_in(&b, 1);              /* the same attempt, repeated: only acknowledged */
    hear(&b, &got);
    CHECK(got.count == 1 && got.m[0].type == BC_TRANSPORT_ACK);
    g_info.maxplayers = 1;
    ask_in(&b, 2);
    hear(&b, &got);
    CHECK(find_type(&got, BC_TRANSPORT_CONNECT) >= 0);
    CHECK(find_type(&got, BC_TRANSPORT_BOOT) < 0);
    CHECK(g_peers.peers[1].state == PEER_CHECKSUMMING);
done:
    bc_socket_close(&b.sock);
    close_server();
}

TEST(between_rounds_a_player_waits)
{
    static got_t got;
    guest_t a;
    u32 since;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    g_accept_new_players = false;
    ask_in(&a, 1);
    since = g_peers.peers[1].state_time;
    hear(&a, &got);
    CHECK(find_type(&got, BC_TRANSPORT_CONNECT) >= 0);
    CHECK(find_type(&got, BC_TRANSPORT_RELIABLE) < 0);
    CHECK(find_type(&got, BC_TRANSPORT_BOOT) < 0);

    /* It must hear something, or it gives up by itself */
    bc_waiting_tick(since + 20000);
    bc_flush_peer(1);
    hear(&a, &got);
    CHECK(got.count == 1 && got.m[0].type == BC_TRANSPORT_NOTHING);

    /* The next round begins: the file check does too */
    g_accept_new_players = true;
    bc_waiting_tick(since + 21000);
    bc_flush_peer(1);
    hear(&a, &got);
    CHECK(find_type(&got, BC_TRANSPORT_RELIABLE) >= 0);
    CHECK(got.m[find_type(&got, BC_TRANSPORT_RELIABLE)].body[0] == BC_OP_CHECKSUM_REQ);
    CHECK(g_peers.peers[1].state == PEER_CHECKSUMMING);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* Asked by the server browser, the original names and counts only who is in. */
TEST(who_waits_is_not_told_to_the_browser)
{
    guest_t a;
    bc_addr_t nobody = { htonl(0x7F000001), htons(9) };
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    g_accept_new_players = false;
    ask_in(&a, 1);
    CHECK(g_peers.peers[1].state == PEER_WAITING);
    bc_handle_gamespy(&g_socket, &nobody, (const u8 *)"\\status\\", 8);
    CHECK(g_info.numplayers == 0);
    for (int i = 0; i < g_info.player_count; i++)
        CHECK(strcmp(g_info.player_names[i], g_peers.peers[1].name) != 0);
    g_peers.peers[1].state = PEER_IN_GAME;
    bc_handle_gamespy(&g_socket, &nobody, (const u8 *)"\\status\\", 8);
    CHECK(g_info.numplayers == 1);
done:
    bc_socket_close(&a.sock);
    close_server();
}

TEST(between_rounds_refused_after_45_seconds)
{
    static got_t got;
    guest_t a;
    u32 since;
    int i;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    g_accept_new_players = false;
    ask_in(&a, 1);
    since = g_peers.peers[1].state_time;
    bc_waiting_tick(since + 45900);
    CHECK(g_peers.peers[1].state == PEER_WAITING);
    hear(&a, &got);
    bc_waiting_tick(since + 46000);
    hear(&a, &got);
    i = find_type(&got, BC_TRANSPORT_BOOT);
    CHECK(i >= 0);
    CHECK(got.m[i].body[3] == BC_BOOT_TIMED_OUT && got.m[i].body[4] == 2);

    a.dir = 2;
    say_goodbye(&a, 2);
    take_packets();
    hear(&a, &got);
    CHECK(find_type(&got, BC_TRANSPORT_ACK) >= 0);
    CHECK(g_peers.peers[1].state == PEER_EMPTY);
    CHECK(g_peers.count == 1);
done:
    bc_socket_close(&a.sock);
    close_server();
}

TEST(player_who_comes_again_replaces_the_old_one)
{
    guest_t a;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    ask_in(&a, 1);
    ask_in(&a, 1);
    CHECK(g_peers.count == 2 && g_peers.peers[1].connect_key == 0x01010101);
    ask_in(&a, 2);
    CHECK(g_peers.count == 1);
    Sleep(2100);
    ask_in(&a, 2);
    CHECK(g_peers.count == 2 && g_peers.peers[1].connect_key == 0x01010102);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* Seats taken by people: the server's own is one more. */
static int people(void) { return g_peers.count - 1; }

static void silent_for(int seat, u32 ms)
{
    /* seat_of_key() returns -1 when no such seat is found, which only happens if the
     * join never completed (e.g. loopback was down under the test harness). Assert the
     * seat was found rather than index peers[-1]. */
    ASSERT(seat >= 0 && seat < BC_SHIP_SLOTS);
    g_peers.peers[seat].last_recv_time = bc_ms_now() - ms;
}

static int seat_of_key(u8 key)
{
    const u32 whole = (u32)key | 0x01010100u;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].connect_key == whole)
            return i;
    return -1;
}

/* The name message a client sends once it has its number. */
static void name_in(guest_t *g, const char *name)
{
    u8 msg[64] = { 0x00, 0, 0xC0, 0, 0, 0, 127, 0, 0, 1 };
    int len = 10;
    for (const char *c = name; *c && len < (int)sizeof(msg) - 4; c++) {
        msg[len++] = (u8)*c;
        msg[len++] = 0;
    }
    msg[len++] = 0;
    msg[len++] = 0;
    msg[1] = (u8)len;
    say(g, msg, len, 1);
    take_packets();
}

static bool sent_away(u8 key)
{
    const int seat = seat_of_key(key);
    return seat >= 0 && g_peers.peers[seat].state == PEER_REFUSED;
}

/* The number a guest was given with the answer to its connect, 0 if it was not. */
static int number_given(const got_t *got)
{
    const int i = find_type(got, BC_TRANSPORT_CONNECT);
    return i < 0 || got->m[i].len < 4 ? 0 : got->m[i].body[3];
}

/* Told "server full" under that number. */
static bool told_full(guest_t *g, int number)
{
    static got_t got;
    hear(g, &got);
    const int i = find_type(&got, BC_TRANSPORT_BOOT);
    return i >= 0 && got.m[i].len == 5 && got.m[i].body[3] == BC_BOOT_SERVER_FULL &&
           got.m[i].body[4] == number;
}

/* A game that crashed comes back from the same computer with a new port and key, under
 * its name, to a server full with its own old seat. */
TEST(a_silent_seat_is_given_to_its_owner_coming_back)
{
    guest_t a, b, c;
    ASSERT(open_server(1));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    silent_for(seat_of_key(1), BC_REPLACE_SILENT_MS - 2000);
    ask_in(&b, 2);                      /* not silent long enough: full */
    CHECK(seat_of_key(1) >= 0 && seat_of_key(2) < 0);
    silent_for(seat_of_key(1), BC_REPLACE_SILENT_MS + 1);
    ask_in(&c, 3);                      /* asked its name, without a seat */
    CHECK(seat_of_key(1) >= 0 && seat_of_key(3) < 0 && people() == 1);
    name_in(&c, "Beta");
    CHECK(seat_of_key(1) < 0 && people() == 1);
    CHECK(seat_of_key(3) >= 0 && !sent_away(3));
    CHECK(strcmp(g_peers.peers[seat_of_key(3)].name, "Beta") == 0);     /* no number */
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* Another name is another player, whatever the addresses say: nobody leaves for them,
 * and a full server sends them away. Likewise who gives no name. */
TEST(another_name_puts_nobody_out)
{
    static got_t got;
    guest_t a, b, c;
    ASSERT(open_server(1));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    silent_for(seat_of_key(1), 30000);
    ask_in(&b, 2);
    hear(&b, &got);
    int number = number_given(&got);
    CHECK(number >= BC_FIRST_CALLER_ID);
    name_in(&b, "Gamma");
    CHECK(told_full(&b, number));
    CHECK(seat_of_key(1) >= 0 && !sent_away(1) && seat_of_key(2) < 0);
    ask_in(&c, 3);
    hear(&c, &got);
    number = number_given(&got);
    name_in(&c, "beta");    /* other capitals: a kept score would not be theirs either */
    CHECK(told_full(&c, number));
    CHECK(seat_of_key(1) >= 0 && !sent_away(1) && people() == 1);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* Asked at the door: a number and nothing else. No seat, no file check, and the others
 * hear nothing; with the name, the join goes on as any other. */
TEST(a_caller_gets_a_number_and_nothing_else_until_it_is_named)
{
    static got_t got;
    guest_t a, b;
    ASSERT(open_server(1));
    ASSERT(open_guest(&a) && open_guest(&b));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    silent_for(seat_of_key(1), 30000);
    hear(&a, &got);
    ask_in(&b, 2);
    hear(&b, &got);
    const int number = number_given(&got);
    CHECK(number >= BC_FIRST_CALLER_ID);
    CHECK(find_type(&got, BC_TRANSPORT_RELIABLE) < 0);
    CHECK(find_type(&got, BC_TRANSPORT_BOOT) < 0);
    CHECK(seat_of_key(2) < 0 && people() == 1);
    CHECK(from_server(&a, (u8[64]){ 0 }, 64) <= 0);
    ask_in(&b, 2);                      /* asked again, as a game does */
    hear(&b, &got);
    CHECK(seat_of_key(2) < 0 && find_type(&got, BC_TRANSPORT_BOOT) < 0);
    name_in(&b, "Beta");
    hear(&b, &got);
    const int seat = seat_of_key(2);
    CHECK(seat >= 0 && seat_of_key(1) < 0 && people() == 1);
    CHECK(bc_player_id_of(&g_player_ids, seat) == number);
    CHECK(g_peers.peers[seat].state == PEER_CHECKSUMMING);
    CHECK(strcmp(g_peers.peers[seat].name, "Beta") == 0);
    const int asked = find_type(&got, BC_TRANSPORT_RELIABLE);
    CHECK(asked >= 0 && got.m[asked].body[0] == BC_OP_CHECKSUM_REQ);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

TEST(a_caller_that_says_no_name_is_told_full_within_seconds)
{
    static got_t got;
    guest_t a, b;
    ASSERT(open_server(1));
    ASSERT(open_guest(&a) && open_guest(&b));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    silent_for(seat_of_key(1), 30000);
    ask_in(&b, 2);
    hear(&b, &got);
    const int number = number_given(&got);
    bc_door_tick(bc_ms_now() + 1500);
    CHECK(!g_player_ids.resting[number] && g_player_ids.held[number]);
    bc_door_tick(bc_ms_now() + 2500);
    CHECK(told_full(&b, number));
    CHECK(!g_player_ids.held[number] && seat_of_key(1) >= 0);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

/* Two games lost behind one address: one is asked at a time, and both get back. */
TEST(two_lost_at_once_both_get_their_seats)
{
    static got_t got;
    guest_t a, b, c, d;
    ASSERT(open_server(2));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c) && open_guest(&d));
    ask_in(&a, 1);
    name_in(&a, "Alpha");
    ask_in(&b, 2);
    name_in(&b, "Beta");
    silent_for(seat_of_key(1), 30000);
    silent_for(seat_of_key(2), 30000);
    ask_in(&c, 3);
    ask_in(&d, 4);                      /* waits its turn: told nothing */
    CHECK(from_server(&d, (u8[64]){ 0 }, 64) <= 0);
    name_in(&c, "Beta");
    CHECK(seat_of_key(3) >= 0 && seat_of_key(2) < 0 && seat_of_key(1) >= 0);
    Sleep(2100);                        /* somebody has just left that address */
    ask_in(&d, 4);                      /* a game asks every second */
    hear(&d, &got);
    CHECK(number_given(&got) >= BC_FIRST_CALLER_ID);
    name_in(&d, "Alpha");
    CHECK(seat_of_key(4) >= 0 && seat_of_key(1) < 0 && people() == 2);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    bc_socket_close(&d.sock);
    close_server();
}

/* Two games on one computer, or two computers behind one router: nobody who is
 * talking, or says another address, is touched, under the same name or not. */
TEST(a_living_player_behind_the_same_address_stays)
{
    guest_t a, b, c;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    ask_in(&b, 2);                      /* a is talking */
    name_in(&b, "Beta");
    CHECK(seat_of_key(1) >= 0 && seat_of_key(2) >= 0 && people() == 2);
    silent_for(seat_of_key(1), 60000);
    silent_for(seat_of_key(2), 60000);
    ask_saying(&c, 3, 9);               /* another computer's own address */
    name_in(&c, "Beta");
    CHECK(people() == 3);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* Of two silent seats only the one called so goes, not the longer silent one. */
TEST(of_two_silent_seats_the_one_of_that_name_goes)
{
    guest_t a, b, c;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Alpha");
    ask_in(&b, 2);
    name_in(&b, "Beta");
    silent_for(seat_of_key(1), 30000);
    silent_for(seat_of_key(2), 20000);
    ask_in(&c, 3);
    name_in(&c, "Beta");
    CHECK(seat_of_key(1) >= 0 && seat_of_key(2) < 0 && seat_of_key(3) >= 0);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* Late but still there: nobody goes before 15 s of silence. Who has been put out and
 * speaks again from the old port gets no seat back and costs the one who took it
 * nothing. */
TEST(a_late_player_stays_until_15_seconds_and_harms_nobody_after)
{
    guest_t a, b, c;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    silent_for(seat_of_key(1), BC_REPLACE_SILENT_MS - 1000);
    ask_in(&b, 2);                      /* a is late, not gone */
    name_in(&b, "Beta");
    CHECK(seat_of_key(1) >= 0 && seat_of_key(2) >= 0 && people() == 2);
    silent_for(seat_of_key(1), BC_REPLACE_SILENT_MS + 500);
    ask_in(&c, 3);
    name_in(&c, "Beta");
    CHECK(seat_of_key(1) < 0 && seat_of_key(2) >= 0 && seat_of_key(3) >= 0);
    ack_system(&a, 1);                  /* the late one is heard from again */
    take_packets();
    CHECK(seat_of_key(1) < 0 && seat_of_key(2) >= 0 && seat_of_key(3) >= 0);
    CHECK(people() == 2);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* A silent "Beta", and somebody who asks from another port under that name, different
 * in one thing. seated: given a seat by the connect message; stays: the old Beta is
 * still there once the name is in. */
static bool asks_as_beta(int limit, int differs, bool *seated, bool *stays)
{
    guest_t a;
    if (!open_server(limit)) return false;
    if (!open_guest(&a)) {
        close_server();
        return false;
    }
    ask_in(&a, 1);
    name_in(&a, "Beta");
    const int seat = seat_of_key(1);
    if (seat < 0) {
        bc_socket_close(&a.sock);
        close_server();
        return false;
    }
    const bc_peer_t *p = &g_peers.peers[seat];
    silent_for(seat, 40000);
    bc_addr_t from = p->addr;
    u32 key = 0x01010109u, said = p->said_ip;
    from.port ^= 0x0100;
    if (differs == 1) from.ip ^= 0x01000000u;       /* another sender */
    if (differs == 2) said ^= 0x01000000u;          /* another stated address */
    if (differs == 3) key = p->connect_key;         /* the same game's key */
    bc_handle_connect_said(&from, key, false, said);
    /* On a full server it is asked its name first, without a seat. */
    if (bc_peers_find(&g_peers, &from) < 0) {
        static const u8 says[] = { 0xC0, 1, 0, BC_FIRST_CALLER_ID, 127, 0, 0, 1,
                                   'B', 0, 'e', 0, 't', 0, 'a', 0, 0, 0 };
        static bc_packet_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        pkt.msg_count = 1;
        pkt.msgs[0].type = BC_TRANSPORT_KEEPALIVE;
        pkt.msgs[0].payload = (u8 *)says;
        pkt.msgs[0].payload_len = (int)sizeof(says);
        bc_door_caller(&from, &pkt);
    }
    const int slot = bc_peers_find(&g_peers, &from);
    *seated = slot >= 0;
    if (slot >= 0) {
        snprintf(g_peers.peers[slot].name, sizeof(g_peers.peers[slot].name), "Beta");
        bc_take_own_seat(slot);
    }
    *stays = seat_of_key(1) == seat;
    bc_socket_close(&a.sock);
    close_server();
    return true;
}

/* Who is never put out: somebody sending from another address, saying another one, or
 * with the same game's key. A full server gives them no seat; one with room seats them
 * and keeps the old player through the name. With none of the three they are the
 * player coming back, which shows that the cases above can fail. */
TEST(another_sender_address_or_the_same_key_puts_nobody_out)
{
    bool seated = false, stays = false;
    for (int differs = 1; differs <= 3; differs++) {
        CHECK(asks_as_beta(1, differs, &seated, &stays));
        CHECK(!seated && stays);
        CHECK(asks_as_beta(4, differs, &seated, &stays));
        CHECK(seated && stays);
    }
    CHECK(asks_as_beta(1, 0, &seated, &stays));
    CHECK(seated && !stays);
done:
    close_server();
}

/* Beta in a seat with 700 points and 2 kills, gone silent 5 s ago; Beta again, from the
 * same computer, who is "Beta1" while the first seat stands. */
static bool back_too_soon(guest_t *a, guest_t *b, int *old, int *now)
{
    ask_in(a, 1);
    name_in(a, "Beta");
    *old = seat_of_key(1);
    if (*old < 0) return false;
    g_peers.peers[*old].score = 700;
    g_peers.peers[*old].kills = 2;
    silent_for(*old, 5000);
    ask_in(b, 2);
    name_in(b, "Beta");
    *now = seat_of_key(2);
    return *now >= 0 && strcmp(g_peers.peers[*now].name, "Beta1") == 0;
}

static void score_of(int seat, i32 score, i32 kills)
{
    g_peers.peers[seat].score = g_player_scores[seat] = score;
    g_peers.peers[seat].kills = g_player_kills[seat] = kills;
}

TEST(a_silent_seats_score_goes_to_who_came_back_too_soon)
{
    guest_t a, b, c;
    int old, now;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    g_frag_limit = -1;
    CHECK(back_too_soon(&a, &b, &old, &now));
    CHECK(g_player_scores[now] == 0);           /* not while both stand */
    score_of(now, 30, 1);                       /* made under the numbered name */
    bc_handle_peer_disconnect(old, true);
    CHECK(g_player_scores[now] == 730 && g_player_kills[now] == 3);
    CHECK(g_peers.peers[now].score == 730);
    CHECK(strcmp(g_peers.peers[now].name, "Beta1") == 0);
    Sleep(2100);                                /* somebody has just left that address */
    ask_in(&c, 3);                              /* and it is given once only */
    name_in(&c, "Beta");
    CHECK(seat_of_key(3) >= 0 && g_player_scores[seat_of_key(3)] == 0);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

/* Two of one name behind one router: the second was there before the first fell silent,
 * or the first only left; neither gets the other's score. */
TEST(another_of_that_name_gets_no_score_that_is_not_theirs)
{
    guest_t a, b;
    int old, now;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b));
    CHECK(back_too_soon(&a, &b, &old, &now));
    g_peers.peers[now].connect_time -= 60000;   /* there long before the silence */
    bc_handle_peer_disconnect(old, true);
    CHECK(g_player_scores[now] == 0);
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();     /* on Windows the last one takes every socket with it */
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b));
    CHECK(back_too_soon(&a, &b, &old, &now));
    bc_handle_peer_disconnect(old, false);      /* a goodbye, not a silence */
    CHECK(g_player_scores[now] == 0);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

TEST(a_new_round_in_between_hands_nothing_on_and_a_limit_reached_ends_it)
{
    guest_t a, b;
    int old, now;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b));
    g_frag_limit = -1;
    CHECK(back_too_soon(&a, &b, &old, &now));
    score_of(old, 0, 0);                        /* as a restart leaves every seat */
    bc_handle_peer_disconnect(old, true);
    CHECK(g_player_scores[now] == 0 && g_player_kills[now] == 0);
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();     /* on Windows the last one takes every socket with it */
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b));
    CHECK(back_too_soon(&a, &b, &old, &now));
    score_of(now, 0, 1);
    g_frag_limit = 3;
    g_use_score_limit = false;
    g_game_ended = false;
    CHECK(!g_game_ended);
    bc_handle_peer_disconnect(old, true);
    CHECK(g_player_kills[now] == 3 && g_game_ended);
done:
    g_frag_limit = -1;
    g_game_ended = false;
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

/* The score goes with the name to who comes back; nobody else's is touched. */
TEST(the_returner_keeps_the_score_and_others_keep_theirs)
{
    guest_t a, b, c;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c));
    ask_in(&a, 1);
    name_in(&a, "Beta");
    ask_saying(&b, 2, 9);
    name_in(&b, "Alpha");
    const int gone = seat_of_key(1), other = seat_of_key(2);
    CHECK(gone >= 0 && other >= 0);
    g_peers.peers[gone].score = 700;
    g_peers.peers[gone].kills = 2;
    g_player_scores[other] = 300;
    silent_for(gone, 20000);
    ask_in(&c, 3);
    name_in(&c, "Beta");
    const int back = seat_of_key(3);
    CHECK(seat_of_key(1) < 0 && seat_of_key(2) == other && back >= 0 && back != other);
    CHECK(g_player_scores[back] == 700 && g_player_kills[back] == 2);
    CHECK(g_player_scores[other] == 300);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    close_server();
}

TEST(player_who_comes_straight_back_ten_times_leaves_one_entry)
{
    guest_t a;
    int slot = 1, entries;
    ASSERT(open_server(8));
    ASSERT(open_guest(&a));
    ask_in(&a, 1);
    for (int round = 2; round <= 11; round++) {
        a.dir = (u8)(slot + 1);
        say_goodbye(&a, a.dir);
        take_packets();
        CHECK(g_peers.count == 1);
        a.dir = BC_DIR_INIT;
        /* Ignored for the first 2 s, a limit of ours; the game goes on asking. */
        for (int tries = 0; tries < 12 && g_peers.count == 1; tries++) {
            ask_in(&a, (u8)round);
            if (g_peers.count == 1) Sleep(250);
        }
        entries = 0;
        for (int i = 1; i < BC_MAX_PLAYERS; i++)
            if (g_peers.peers[i].state != PEER_EMPTY) { entries++; slot = i; }
        CHECK(entries == 1 && g_peers.count == 2);
        CHECK(g_peers.peers[slot].connect_key == (0x01010100u | (u32)round));
    }
done:
    bc_socket_close(&a.sock);
    close_server();
}

TEST(long_message_reaches_a_player)
{
    static got_t got;
    static u8 msg[900];
    guest_t a;
    int count, seq, part = 0, at = 0;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    ask_in(&a, 1);
    hear(&a, &got);
    a.dir = 2;
    for (int i = 0; i < (int)sizeof(msg); i++) msg[i] = (u8)(i * 3);
    count = g_peers.peers[1].reliable_out.count;
    seq = g_peers.peers[1].reliable_out.next_seq;

    bc_queue_reliable(1, msg, (int)sizeof(msg));
    bc_queue_unreliable(1, msg, 500);
    bc_queue_reliable(1, msg, 300);
    CHECK(g_peers.peers[1].reliable_out.next_seq == seq + 3);
    bc_flush_peer(1);
    hear(&a, &got);
    CHECK(got.count == 3 + 2 + 1);
    for (int i = 0; i < 3; i++) {
        int head = i == 0 ? 2 : 1;
        CHECK(got.m[i].seq == seq && got.m[i].body[0] == i);
        CHECK(memcmp(got.m[i].body + head, msg + at, (size_t)(got.m[i].len - head)) == 0);
        at += got.m[i].len - head;
    }
    CHECK(at == (int)sizeof(msg));
    CHECK(got.m[5].seq == seq + 2 && got.m[5].len == 300);
    CHECK(memcmp(got.m[5].body, msg, 300) == 0);

    CHECK(g_peers.peers[1].reliable_out.count == count + 6);
    for (part = 0; part < 3; part++) {
        const u8 ack[] = { 0x01, (u8)seq, 0, 0x01, (u8)part };
        say(&a, ack, (int)sizeof(ack), 1);
    }
    take_packets();
    CHECK(g_peers.peers[1].reliable_out.count == count + 3);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* A dead player's queue fills up; the others get everything, numbered without a gap. */
TEST(silent_player_costs_the_others_nothing)
{
    static got_t got;
    guest_t a, b;
    u8 msg[2] = { 0x06, 0 };
    int seq;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b));
    ask_in(&a, 1);
    ask_in(&b, 2);
    hear(&b, &got);
    b.dir = 3;
    seq = g_peers.peers[2].reliable_out.next_seq;
    for (int i = 0; i < BC_RELIABLE_MAX_ENTRIES + 100; i++) {
        const u8 ack[] = { 0x01, (u8)(seq + i), (u8)((seq + i) >> 8), 0x00 };
        bc_queue_reliable(1, msg, 2);
        bc_queue_reliable(2, msg, 2);
        CHECK(g_peers.peers[2].reliable_out.last->seq == seq + i);
        say(&b, ack, (int)sizeof(ack), 1);
        if (i % 20 == 0) take_packets();
    }
    take_packets();
    CHECK(g_peers.peers[1].reliable_out.count == BC_RELIABLE_MAX_ENTRIES);
    CHECK(g_peers.peers[1].reliable_out.next_seq == BC_RELIABLE_MAX_ENTRIES);
    CHECK(g_peers.peers[2].reliable_out.count <= 1);    /* the file check's request */

    /* One packet at a time to the silent one */
    hear(&a, &got);
    bc_resend_overdue(1, bc_ms_now() + 1000);
    hear(&a, &got);
    CHECK(got.packets == 1);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

/* The notices of leaving in what has come: how many, and whose the last one is. */
/* A notice not yet acknowledged comes again after a second, under the same number:
 * `seen` keeps the numbers one guest has had, so that a slow machine counts it once. */
static int leavers_told(const got_t *got, u32 *seen, u8 *who)
{
    int n = 0;
    for (int i = 0; i < got->count; i++)
        if (got->m[i].type == BC_TRANSPORT_CONNECT_ACK && got->m[i].len == 8 &&
            got->m[i].body[3] != 1 && !(*seen & 1u << (got->m[i].body[1] & 31))) {
            *seen |= 1u << (got->m[i].body[1] & 31);
            *who = got->m[i].body[3];
            n++;
        }
    return n;
}

/* Reads until the guest's goodbye is in, without anything falling due. */
static bool taken_in(guest_t *g, got_t *got)
{
    for (const u32 began = bc_ms_now(); bc_ms_now() - began < 5000;) {
        if (bc_goodbye_step(bc_ms_now())) return false;
        hear(g, got);
        if (got->packets) return true;
    }
    return false;
}

TEST(those_still_here_hear_who_has_gone)
{
    static got_t got;
    guest_t a, b, c, d;
    u8 who = 0;
    u32 now, had_a = 0, had_b = 0, had_c = 0, had_d = 0;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a) && open_guest(&b) && open_guest(&c) && open_guest(&d));
    ask_in(&a, 1);
    ask_in(&b, 2);
    ask_in(&c, 3);
    ask_in(&d, 4);
    a.dir = 2;
    b.dir = 3;
    c.dir = 4;
    for (int i = 1; i <= 3; i++) g_peers.peers[i].state = PEER_IN_GAME;
    hear(&a, &got);
    hear(&b, &got);
    hear(&c, &got);
    hear(&d, &got);

    now = bc_ms_now();
    bc_goodbye_start(now);
    hear(&a, &got);
    hear(&b, &got);
    hear(&c, &got);
    hear(&d, &got);

    ack_system(&a, 1);
    say_goodbye(&a, 2);
    CHECK(taken_in(&a, &got));
    hear(&b, &got);
    CHECK(leavers_told(&got, &had_b, &who) == 1 && who == bc_player_id_of(&g_player_ids, 1));
    hear(&c, &got);
    CHECK(leavers_told(&got, &had_c, &who) == 1 && who == bc_player_id_of(&g_player_ids, 1));
    hear(&d, &got);                                     /* still loading */
    CHECK(leavers_told(&got, &had_d, &who) == 0);

    say_goodbye(&a, 2);                                 /* again */
    CHECK(taken_in(&a, &got));
    hear(&b, &got);
    CHECK(leavers_told(&got, &had_b, &who) == 0);
    hear(&c, &got);
    CHECK(leavers_told(&got, &had_c, &who) == 0);

    ack_system(&b, 1);
    say_goodbye(&b, 3);
    CHECK(taken_in(&b, &got));
    hear(&c, &got);
    CHECK(leavers_told(&got, &had_c, &who) == 1 && who == bc_player_id_of(&g_player_ids, 2));
    hear(&a, &got);
    CHECK(leavers_told(&got, &had_a, &who) == 0);

    /* C acknowledges the goodbye but neither notice; D only the goodbye. */
    ack_system(&c, 0);
    ack_system(&c, 1);
    ack_system(&d, 0);
    ack_system(&d, 1);
    bool all = false;
    for (const u32 began = bc_ms_now(); !all && bc_ms_now() - began < 5000;) {
        Sleep(5);
        all = bc_goodbye_step(now + 1200);
    }
    CHECK(all);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    bc_socket_close(&c.sock);
    bc_socket_close(&d.sock);
    close_server();
}

TEST(goodbye_is_repeated_until_answered)
{
    static got_t got;
    guest_t a, b;
    u32 now;
    int i;
    ASSERT(open_server(4));
    CHECK((bc_goodbye_start(bc_ms_now()), bc_goodbye_step(bc_ms_now())));  /* nobody */
    ASSERT(open_guest(&a) && open_guest(&b));
    ask_in(&a, 1);
    ask_in(&b, 2);
    hear(&a, &got);
    hear(&b, &got);
    a.dir = 2;
    b.dir = 3;

    now = bc_ms_now();
    bc_goodbye_start(now);
    CHECK(!bc_goodbye_step(now));
    hear(&a, &got);
    i = find_type(&got, BC_TRANSPORT_CONNECT_ACK);
    CHECK(i >= 0 && got.m[i].len == 8);
    /* The next number after the connect answer, 0, and the host's own ID */
    CHECK(got.m[i].body[0] == 0xC0 && got.m[i].body[1] == 1 && got.m[i].body[2] == 0);
    CHECK(got.m[i].body[3] == 1);
    hear(&b, &got);

    /* A answers as a stock client does: acknowledged, and its own goodbye */
    ack_system(&a, 1);
    say_goodbye(&a, 2);
    /* Nothing is due yet, so this only reads, until A's goodbye is in. */
    for (const u32 began = bc_ms_now(); bc_ms_now() - began < 5000;) {
        CHECK(!bc_goodbye_step(now));
        hear(&a, &got);
        if (got.packets) break;
    }
    CHECK(find_type(&got, BC_TRANSPORT_ACK) >= 0);
    CHECK(!bc_goodbye_step(now + 1100));
    hear(&a, &got);
    CHECK(find_type(&got, BC_TRANSPORT_CONNECT_ACK) < 0);
    hear(&b, &got);
    i = find_type(&got, BC_TRANSPORT_CONNECT_ACK);
    CHECK(i >= 0 && got.m[i].body[1] == 1);

    ack_system(&b, 0);
    ack_system(&b, 1);
    bool all = false;
    for (const u32 began = bc_ms_now(); !all && bc_ms_now() - began < 5000;) {
        Sleep(5);
        all = bc_goodbye_step(now + 1200);
    }
    CHECK(all);
done:
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

/* The stock client whose game stood still for over 45 seconds says goodbye as soon
 * as it goes on, and stands still again until somebody answers: the original does. */
TEST(a_goodbye_from_somebody_dropped_is_answered)
{
    static got_t got;
    guest_t a;
    int i;
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    a.dir = 3;                       /* the number it had; nobody knows it now */
    say_goodbye(&a, 3);
    take_packets();
    hear(&a, &got);
    i = find_type(&got, BC_TRANSPORT_ACK);
    CHECK(i >= 0 && got.m[i].seq == 1 && got.m[i].flags == 0x02);
    CHECK(got.packets == 1 && got.count == 1 && g_peers.count == 1);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* The bytes that have arrived, one packet's: -1 for none. */
static int bytes_heard(guest_t *g)
{
    u8 buf[2048];
    int len = first_datagram(g, buf, sizeof(buf));
    return len > 0 ? len : -1;
}

/* The answer to an unknown sender is no help to anyone who forges an address: shorter
 * than the question, one a packet, and no faster than twice a second. */
TEST(goodbye_answers_to_strangers_are_small_and_limited)
{
    static got_t got;
    guest_t a;
    const u8 two[] = { 0x05, 5, 0xC0, 1, 0,   0x05, 5, 0xC0, 2, 0 };
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    a.dir = 3;
    say(&a, two, 5, 1);              /* the shortest there is: 7 bytes */
    take_packets();
    CHECK(bytes_heard(&a) == 6);
    Sleep(600);
    say(&a, two, (int)sizeof(two), 2);
    take_packets();
    hear(&a, &got);
    CHECK(got.packets == 1 && got.count == 1);
    say(&a, two, 5, 1);              /* at once again: nothing */
    take_packets();
    CHECK(bytes_heard(&a) == -1);
    Sleep(600);
    say(&a, two, 5, 1);
    take_packets();
    CHECK(bytes_heard(&a) == 6);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* A goodbye as the server's loop hands it over, from 127.0.1.n, where nobody listens. */
static void goodbye_from_elsewhere(int n)
{
    const u8 data[] = { 3, 1,  0x05, 5, 0xC0, 1, 0 };
    const u8 ip[4] = { 127, 0, 1, (u8)n };
    static bc_packet_t pkt;
    bc_addr_t from = { 0, 0x0900 };
    memcpy(&from.ip, ip, sizeof(ip));
    if (bc_transport_parse(data, (int)sizeof(data), &pkt)) bc_door_goodbye(&from, &pkt);
}

/* The twice a second holds however many other addresses ask in between: an address
 * that was answered keeps its place, and with every place taken nobody new is. */
TEST(other_addresses_do_not_shorten_the_wait)
{
    guest_t a;
    const u8 bye[] = { 0x05, 5, 0xC0, 1, 0 };
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    a.dir = 3;
    say(&a, bye, (int)sizeof(bye), 1);
    take_packets();
    CHECK(bytes_heard(&a) == 6);
    for (int n = 1; n <= 40; n++) goodbye_from_elsewhere(n);
    say(&a, bye, (int)sizeof(bye), 1);
    take_packets();
    CHECK(bytes_heard(&a) == -1);
    Sleep(600);                      /* every place is free again, and taken again */
    for (int n = 41; n <= 80; n++) goodbye_from_elsewhere(n);
    say(&a, bye, (int)sizeof(bye), 1);
    take_packets();
    CHECK(bytes_heard(&a) == -1);    /* no place for a new one */
    Sleep(600);
    say(&a, bye, (int)sizeof(bye), 1);
    take_packets();
    CHECK(bytes_heard(&a) == 6);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* Nothing but a goodbye gets a stranger an answer. */
TEST(a_stranger_is_answered_nothing_else)
{
    guest_t a;
    const u8 reliable[] = { 0x32, 6, 0x80, 0, 1, 0x1D };
    const u8 system[]   = { 0x04, 5, 0xC0, 1, 0 };
    const u8 ack[]      = { 0x01, 1, 0, 0x02 };
    const u8 nothing[]  = { 0x00, 3, 0 };
    ASSERT(open_server(4));
    ASSERT(open_guest(&a));
    a.dir = 3;
    say(&a, reliable, (int)sizeof(reliable), 1);
    say(&a, system, (int)sizeof(system), 1);
    say(&a, ack, (int)sizeof(ack), 1);
    say(&a, nothing, (int)sizeof(nothing), 1);
    take_packets();
    CHECK(bytes_heard(&a) == -1);
    CHECK(g_peers.count == 1);
done:
    bc_socket_close(&a.sock);
    close_server();
}

/* --- The real program --- */

TEST(silent_player_is_dropped_after_45_seconds)
{
    static bc_test_client_t quiet, other;
    bc_test_server_t srv;
    u32 start;
    ASSERT(bc_net_init());
    ASSERT(test_server_start(&srv, SD_SERVER_PORT, SD_MANIFEST));
    CHECK(test_client_connect(&quiet, SD_SERVER_PORT, "Quiet", 0, SD_GAME_DIR));
    start = bc_ms_now();
    CHECK(test_client_connect(&other, SD_SERVER_PORT, "Other", 1, SD_GAME_DIR));
    /* It acknowledges nothing either: the message about Other is never answered */
    while (bc_ms_now() - start < 43000) {
        test_client_drain(&other, 500);
        tc_send_low_ack(&other, 0);
        CHECK(other.thrown_out[2] == 0);
    }
    while (other.thrown_out[2] == 0 && bc_ms_now() - start < 50000) {
        test_client_drain(&other, 200);
        tc_send_low_ack(&other, 0);
    }
    /* As the original says it: thrown out, not gone */
    CHECK(other.thrown_out[2] == BC_BOOT_TIMED_OUT && other.goodbyes[2] == 0);
    CHECK(other.boot_reason == 0);
    CHECK(bc_ms_now() - start >= 45000);
done:
    test_client_disconnect(&other);
    bc_socket_close(&quiet.sock);
    test_server_stop(&srv);
    bc_net_shutdown();
}

#ifndef _WIN32
/* Until the program ends or the time is over: -1, else the milliseconds it took. */
static int wait_for_end(bc_test_server_t *srv, int limit_ms)
{
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < limit_ms) {
        if (waitpid(srv->pid, NULL, WNOHANG) == srv->pid) {
            test_server_registry_remove(srv->pid);
            srv->running = false;
            return (int)(bc_ms_now() - start);
        }
        usleep(1000);
    }
    return -1;
}

TEST(stopping_server_waits_only_for_its_players)
{
    static bc_test_client_t c;
    bc_test_server_t srv;
    bool open = false;
    int took;
    ASSERT(bc_net_init());

    /* Nobody there */
    ASSERT(test_server_start(&srv, SD_SERVER_PORT, SD_MANIFEST));
    kill(srv.pid, SIGTERM);
    took = wait_for_end(&srv, 3000);
    CHECK(took >= 0 && took < 900);

    /* One who does not answer yet, then does */
    CHECK(test_server_start(&srv, SD_SERVER_PORT, SD_MANIFEST));
    CHECK(test_client_connect(&c, SD_SERVER_PORT, "Nova", 0, SD_GAME_DIR));
    open = true;
    test_client_drain(&c, 300);
    kill(srv.pid, SIGTERM);
    CHECK(wait_for_end(&srv, 1500) < 0);
    test_client_drain(&c, 300);    /* acknowledges what has come */
    took = wait_for_end(&srv, 3000);
    CHECK(took >= 0);
    bc_socket_close(&c.sock);
    open = false;

    /* One who never does: a second signal ends it */
    CHECK(test_server_start(&srv, SD_SERVER_PORT, SD_MANIFEST));
    CHECK(test_client_connect(&c, SD_SERVER_PORT, "Nova", 0, SD_GAME_DIR));
    open = true;
    kill(srv.pid, SIGTERM);
    CHECK(wait_for_end(&srv, 2500) < 0);
    kill(srv.pid, SIGTERM);
    took = wait_for_end(&srv, 2000);
    CHECK(took >= 0 && took < 900);
done:
    if (open) bc_socket_close(&c.sock);
    test_server_stop(&srv);
    bc_net_shutdown();
}
#endif

/* Refused at once: the connect message is acknowledged and nothing but a boot follows,
 * for the ID that stands for everybody. */
static bool turned_away(const got_t *got, u8 reason)
{
    return got->count == 2 && got->m[0].type == BC_TRANSPORT_ACK &&
           got->m[1].type == BC_TRANSPORT_BOOT && got->m[1].len == 5 &&
           got->m[1].body[3] == reason && got->m[1].body[4] == 0xFF;
}

TEST(wrong_password_is_told_nothing_but_to_go)
{
    static got_t got;
    guest_t a = NO_GUEST;
    ASSERT(open_server(2));
    CHECK(open_guest(&a));
    g_password = "Secret";
    ask_in(&a, 1);
    hear(&a, &got);
    CHECK(turned_away(&got, BC_BOOT_WRONG_PASSWORD));
    CHECK(g_peers.count == 1);
done:
    g_password = "";
    bc_socket_close(&a.sock);
    close_server();
}

/* ask_in() comes from 127.0.0.1 and says that address; this one says another. */
static void ask_in_saying(guest_t *g, u8 key, u8 last)
{
    const u8 msg[] = { 0x03, 15, 0xC0, 0, 0, 10, 0, 0, last, key, 1, 1, 1, 0, 0 };
    say(g, msg, (int)sizeof(msg), 1);
    take_packets();
}

TEST(banned_by_either_address)
{
    static got_t got;
    guest_t a = NO_GUEST, b = NO_GUEST;
    ASSERT(open_server(3));
    FILE *f = fopen("test_door_banlist.tmp", "w");
    CHECK(f != NULL);
    fputs("10.0.0.7\n", f);
    fclose(f);
    CHECK(open_guest(&a) && open_guest(&b));
    g_banlist_path = "test_door_banlist.tmp";
    ask_in_saying(&a, 1, 7);        /* the address it says, as the original */
    hear(&a, &got);
    CHECK(turned_away(&got, BC_BOOT_BANNED));
    f = fopen("test_door_banlist.tmp", "w");
    CHECK(f != NULL);
    fputs("127.0.0.1\n", f);
    fclose(f);
    ask_in_saying(&b, 2, 8);        /* the address it comes from */
    hear(&b, &got);
    CHECK(turned_away(&got, BC_BOOT_BANNED));
done:
    g_banlist_path = "banlist.txt";
    bc_ban_set_lookup(NULL);            /* the list outlives its file: forget it */
    remove("test_door_banlist.tmp");
    bc_socket_close(&a.sock);
    bc_socket_close(&b.sock);
    close_server();
}

/* Whether a server answers a LAN query sent to this port. It is asked for as long
 * as the harness waits for a server, or for a second when no answer is expected. */
static bool answers_on(u16 port, int tries)
{
    const bc_addr_t at = { htonl(0x7F000001), htons(port) };
    const u8 query[] = "\\status\\";
    u8 buf[512];
    bc_addr_t from;
    bc_socket_t s;
    bool said = false;
    if (!bc_socket_open(&s, 0)) return false;
    for (int i = 0; i < tries && !said; i++) {
        bc_socket_send(&s, &at, query, sizeof(query) - 1);
        Sleep(100);
        while (!said && bc_socket_recv(&s, &from, buf, sizeof(buf)) > 0)
            said = from.ip == at.ip && from.port == at.port;   /* not a stray packet */
    }
    bc_socket_close(&s);
    return said;
}

/* --no-lan leaves the LAN query port to others. Tried on a port of this test's own
 * (--lan-port), as other servers on the machine may hold 6500. */
TEST(no_lan_leaves_the_query_port_alone)
{
    bc_test_server_t srv;
    bc_socket_t mine;
    char number[8];
    memset(&srv, 0, sizeof(srv));
    CHECK(bc_net_init());
    snprintf(number, sizeof(number), "%d", SD_LAN_PORT);
    g_test_server_args[0] = "--lan-port";
    g_test_server_args[1] = number;

    g_test_server_lan = true;       /* without the flag it is answered there */
    CHECK(test_server_start(&srv, SD_PORT, SD_MANIFEST));
    CHECK(answers_on((u16)SD_LAN_PORT, 50));
    test_server_stop(&srv);

    g_test_server_lan = false;      /* with it the port stays free for another */
    CHECK(test_server_start(&srv, SD_PORT, SD_MANIFEST));
    CHECK(bc_socket_open_at(&mine, htonl(0x7F000001), (u16)SD_LAN_PORT));
    bc_socket_close(&mine);
    CHECK(!answers_on((u16)SD_LAN_PORT, 10));
done:
    g_test_server_lan = false;
    g_test_server_args[0] = g_test_server_args[1] = NULL;
    test_server_stop(&srv);
    bc_net_shutdown();
}

/* Whether the server, given these, says this and ends by itself. Should it start
 * after all, this waits and the runner's limit ends it. */
static bool refuses(const char *args, const char *says)
{
    char command[256], line[512];
    bool said = false;
    snprintf(command, sizeof(command),
             SD_SERVER " --no-master --bind 127.0.0.1 --no-log-file %s 2>&1", args);
    FILE *p = popen(command, "r");
    if (!p) return false;
    while (fgets(line, sizeof(line), p))
        if (strstr(line, says)) said = true;
    return pclose(p) != 0 && said;
}

/* HOST-02, kept different on purpose (DIFF-33): with its port taken ours says so and
 * ends with exit code 1, where the original runs on and can be joined by nobody. */
TEST(a_taken_port_ends_the_server_with_exit_code_1)
{
    bc_socket_t holder;
    char command[256], line[512];
    bool said = false;
    ASSERT(bc_net_init());
    ASSERT(bc_socket_open_at(&holder, htonl(0x7F000001), SD_PORT));
    snprintf(command, sizeof(command),
             SD_SERVER " --no-master --bind 127.0.0.1 --no-lan --no-log-file --no-checksum"
             " -p %u 2>&1", (unsigned)SD_PORT);
    FILE *p = popen(command, "r");
    ASSERT(p != NULL);
    while (fgets(line, sizeof(line), p))
        if (strstr(line, "Failed to bind port")) said = true;
    int status = pclose(p);
#ifndef _WIN32
    status = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    bc_socket_close(&holder);
    bc_net_shutdown();
    ASSERT(said);
    ASSERT_EQ_INT(status, 1);
}

TEST(a_lan_port_that_is_none_is_refused)
{
    ASSERT(refuses("-p 29989 --lan-port bad", "1 to 65535"));
    ASSERT(refuses("-p 29989 --lan-port 0", "1 to 65535"));
    ASSERT(refuses("-p 29989 --lan-port 72036", "1 to 65535"));
    ASSERT(refuses("-p 29989 --lan-port 6500x", "1 to 65535"));
}

/* Every other number on the command line is refused the same way. */
TEST(a_setting_that_is_no_number_or_out_of_range_is_refused)
{
    static const struct { const char *args, *says; } wrong[] = {
        { "-p x", "-p wants" },               { "-p 0", "-p wants" },
        { "-p 65536", "-p wants" },           { "--max 0", "--max wants" },
        { "--max 18", "--max wants" },        { "--max 8x", "--max wants" },
        { "--captains 17", "--captains wants" },
        { "--max 9 --captains 9", "8 players and 9 captains are 17" },
        { "--system 0", "--system wants" },   { "--system 100", "--system wants" },
        { "--system 10", "There is no map 10" },        /* only a mod's data has */
        { "--time-limit 0", "--time-limit wants" },
        { "--time-limit 255", "--time-limit wants" },
        { "--frag-limit ten", "--frag-limit wants" },
        { "--frag-limit 256", "--frag-limit wants" },
        { "--restart-after -1", "--restart-after wants" },
    };
    for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
        char args[128];
        snprintf(args, sizeof(args), "%s%s",
                 strncmp(wrong[i].args, "-p ", 3) ? "-p 29989 " : "", wrong[i].args);
        ASSERT(refuses(args, wrong[i].says));
    }
}

/* A mistyped option must not be passed over: one of them keeps a server unlisted. (None
 * of these is a mistyped --no-master, and refuses() gives the real one in front.) */
TEST(an_unknown_option_or_one_without_its_value_is_refused)
{
    ASSERT(refuses("-p 29989 --colision", "unknown option --colision, did you mean --collision?"));
    ASSERT(refuses("-p 29989 --zebra", "unknown option --zebra (see --help)"));
    ASSERT(refuses("-p 29989 stray", "unknown option stray"));
    ASSERT(refuses("-p 29989 --password", "--password wants a value"));
    ASSERT(refuses("--log-file -p 29989", "--log-file wants a value"));
    ASSERT(refuses("-p 29989 --password --no-mastre", "--password wants a value"));
    /* One of two values would be lost unsaid; the same one twice loses nothing. */
    ASSERT(refuses("-p 29989 -p 29988", "-p is given twice, with two values"));
    ASSERT(refuses("-p 29989 --password one --password=two",
                   "--password is given twice, with two values"));
    ASSERT(refuses("-p 29989 -p 29989 --no-lan --no-lan --manifest none.json",
                   "Failed to load manifest"));
    /* Tags and master servers add up. */
    ASSERT(refuses("-p 29989 --telemetry-tag a=1 --telemetry-tag b=2 --manifest none.json",
                   "Failed to load manifest"));
    ASSERT(refuses("-p 29989 --password", "--password=TEXT"));
    /* Taken as the password, not as the option: the run ends at the bad port after it. */
    ASSERT(refuses("-p 29989 --password=--help --lan-port bad", "1 to 65535"));
    ASSERT(refuses("-p 29989 --pasword=sesame", "unknown option --pasword, did you mean --password?"));
    ASSERT(!refuses("-p 29989 --pasword=sesame", "sesame"));
}

/* Which of the [[modules]] is at fault, and not a line inside a text of several lines. */
TEST(a_warning_names_the_right_line_of_several_that_look_alike)
{
    static const char *const says[] = {
        "test_door_lines.toml line 1: gamespy wants a section, [gamespy], and is passed over",
        "line 8: [game].difficulty is not used yet",
        "line 14: [modules].dll is not of the kind it takes",
    };
    FILE *f = fopen("test_door_lines.toml", "w");
    ASSERT(f != NULL);
    fputs("gamespy = false\n[server]\nmotd = \"\"\"\n[game]\ndifficulty = 9\n\"\"\"\n"
          "[game]\ndifficulty = 2\n"
          "[[modules]]\nname = \"a\"\ndll = \"a.so\"\n[[modules]]\nname = \"b\"\ndll = 23\n", f);
    fclose(f);
    size_t i = 0;
    while (i < sizeof(says) / sizeof(says[0]) &&
           refuses("-p 29989 --config test_door_lines.toml --lan-port bad", says[i]))
        i++;
    f = fopen("test_door_lines.toml", "w");
    ASSERT(f != NULL);
    fputs("[modules]\nname = \"a\"\n", f);
    fclose(f);
    bool single = refuses("-p 29989 --config test_door_lines.toml --lan-port bad",
                          "line 1: [modules] wants [[modules]] sections");
    remove("test_door_lines.toml");
    ASSERT_EQ_INT((int)(sizeof(says) / sizeof(says[0])), (int)i);
    ASSERT(single);
}

/* Warned about with its line, and passed over. The bad --lan-port ends the run after
 * the file has been read. */
TEST(what_the_file_holds_that_is_no_setting_is_named_with_its_line)
{
    static const char *const says[] = {
        "test_door_odd.toml line 2: [game].colision_damage is no setting and is passed "
        "over, did you mean collision_damage?",
        "line 3: [game].friendly_fire = false changes nothing",
        "line 4: [game].difficulty is not used yet",
        "line 6: [gamespy].enabled is not of the kind it takes",
        "line 7: [gmespy] is no section and is passed over, did you mean gamespy?",
    };
    FILE *f = fopen("test_door_odd.toml", "w");
    ASSERT(f != NULL);
    fputs("[game]\ncolision_damage = true\nfriendly_fire = false\ndifficulty = 2\n"
          "[gamespy]\nenabled = \"no\"\n[gmespy]\n", f);
    fclose(f);
    size_t i = 0;
    while (i < sizeof(says) / sizeof(says[0]) &&
           refuses("-p 29989 --config test_door_odd.toml --lan-port bad", says[i]))
        i++;
    remove("test_door_odd.toml");
    ASSERT_EQ_INT((int)(sizeof(says) / sizeof(says[0])), (int)i);
}

/* The port is the LAN query port's, which only a server that leaves that one alone may
 * not take: so the refusal shows the file's setting was followed. */
TEST(gamespy_switched_off_in_the_file_is_off)
{
    static const char *const files[] = { "[gamespy]\nenabled = false\n",
                                         "[gamespy]\nlan_discovery = false\n" };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen("test_door_quiet.toml", "w");
        ASSERT(f != NULL);
        fputs(files[i], f);
        fclose(f);
        bool refused = refuses("-p 6500 --config test_door_quiet.toml", "takes it");
        remove("test_door_quiet.toml");
        ASSERT(refused);
    }
}

/* Off the public lists by the file, shown by a lab's order file being taken, which only
 * a server on no list does. Either way the run ends before a socket is opened: at the
 * order file's check if the setting is not followed, at the file list that is none. */
TEST(a_server_can_be_kept_off_the_public_lists_by_the_file)
{
    FILE *f = fopen("test_door_private.toml", "w");
    ASSERT(f != NULL);
    fputs("[gamespy]\npublic = false\n", f);
    fclose(f);
    char line[512];
    bool refused_as_listed = false, went_on = false;
    FILE *p = popen(SD_SERVER " --bind 127.0.0.1 --no-log-file --config test_door_private.toml"
                    " --lab-orders none.txt --manifest none.json 2>&1", "r");
    ASSERT(p != NULL);
    while (fgets(line, sizeof(line), p)) {
        if (strstr(line, "needs --no-master")) refused_as_listed = true;
        if (strstr(line, "Failed to load manifest")) went_on = true;
    }
    pclose(p);
    remove("test_door_private.toml");
    ASSERT(!refused_as_listed);
    ASSERT(went_on);
}

/* What a new host meets. */
TEST(help_and_version_need_no_readable_server_toml)
{
    FILE *f = fopen("test_door_broken.toml", "w");
    ASSERT(f != NULL);
    fputs("[server\n", f);
    fclose(f);
    static const char *const ask[][2] = { { "--help", "--no-master" },
                                          { "--version", "OpenBC Server 0.1.0 (" } };
    bool answered = true;
    for (int i = 0; i < 2; i++) {
        char command[256], line[512];
        bool said = false;
        snprintf(command, sizeof(command),
                 SD_SERVER " --no-master --config test_door_broken.toml %s 2>&1",
                 ask[i][0]);
        FILE *p = popen(command, "r");
        if (!p) { answered = false; break; }
        while (fgets(line, sizeof(line), p))
            if (strstr(line, ask[i][1])) said = true;
        if (pclose(p) != 0 || !said) answered = false;
    }
    remove("test_door_broken.toml");
    ASSERT(answered);
}

TEST(without_ship_data_or_file_list_the_server_does_not_start)
{
    ASSERT(refuses("-p 29989 --manifest none.json", "Failed to load manifest"));
    /* From an empty folder, as a server copied there alone would be. */
#ifdef _WIN32
    CreateDirectoryA("test_door_empty", NULL);
#define IN_EMPTY "cd test_door_empty && ..\\build\\openbc-server.exe"
#else
    mkdir("test_door_empty", 0755);
#define IN_EMPTY "cd test_door_empty && ../build/openbc-server"
#endif
    static const struct { const char *args, *says; } start[] = {
        { "", "No ship data: looked for data/<version>/manifest.json in " },
        { "", "No file list: looked for manifests/*.json in " },
        { "--no-checksum", "Start the server from the folder" },
    };
    int good = 0;
    for (int i = 0; i < 3; i++) {
        char command[256], line[700];
        bool said = false;
        snprintf(command, sizeof(command),
                 IN_EMPTY " --no-master --bind 127.0.0.1 --no-log-file -p 29989 %s 2>&1",
                 start[i].args);
        FILE *p = popen(command, "r");
        if (!p) break;
        while (fgets(line, sizeof(line), p))
            if (strstr(line, start[i].says)) said = true;
        if (pclose(p) != 0 && said) good++;
    }
#ifdef _WIN32
    RemoveDirectoryA("test_door_empty");
#else
    rmdir("test_door_empty");
#endif
    ASSERT_EQ_INT(3, good);
}

TEST(a_named_log_file_keeps_what_it_held)
{
    FILE *f = fopen("test_door_kept.log", "w");
    ASSERT(f != NULL);
    fputs("from the run before\n", f);
    fclose(f);
    /* This run ends after the log is open. */
    bool ended = refuses("--no-lan -p 6500 --log-file test_door_kept.log", "takes it");
    char line[512];
    bool old = false, marked = false;
    f = fopen("test_door_kept.log", "r");
    while (f && fgets(line, sizeof(line), f)) {
        if (strstr(line, "from the run before")) old = true;
        if (strncmp(line, "==== ", 5) == 0 && strstr(line, "OpenBC Server 0.1.0 ("))
            marked = true;
    }
    if (f) fclose(f);
    remove("test_door_kept.log");
    ASSERT(ended);
    ASSERT(old);
    ASSERT(marked);
}

TEST(no_log_file_holds_against_a_file_named_in_server_toml)
{
    FILE *f = fopen("test_door_log.toml", "w");
    ASSERT(f != NULL);
    fputs("[server]\nlog_file = \"test_door_log.log\"\n", f);
    fclose(f);
    remove("test_door_log.log");
    /* refuses() gives --no-log-file; this run ends after the log would be open. */
    bool refused = refuses("--no-lan -p 6500 --config test_door_log.toml", "takes it");
    f = fopen("test_door_log.log", "r");
    bool written = f != NULL;
    if (f) fclose(f);
    remove("test_door_log.log");
    remove("test_door_log.toml");
    ASSERT(refused);
    ASSERT(!written);
}

static const obc_engine_api_t *g_connected_api;

static void note_connected(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)ctx;
    g_connected_api = api;
}

/* A module's handler calls through the table it is handed: it has to be there. */
TEST(a_module_hears_of_a_connection_with_the_engines_table)
{
    static obc_module_loader_t loader;
    static obc_server_cfg_t cfg;
    guest_t a = NO_GUEST;
    obc_config_defaults(&cfg);
    g_connected_api = NULL;
    obc_event_bus_init();
    CHECK(obc_module_loader_init(&loader, &cfg) == 0);
    CHECK(obc_event_subscribe(OBC_EVENT_PLAYER_CONNECTED, note_connected, 0) == 0);
    CHECK(open_server(2));
    CHECK(open_guest(&a));
    ask_in(&a, 1);
    CHECK(g_connected_api == &loader.api);
done:
    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
    bc_socket_close(&a.sock);
    close_server();
}

/* The ends of the ranges, and no limit at all, are taken. */
TEST(settings_at_the_ends_of_their_ranges_are_taken)
{
    static const char *const args[] = { "--max", "9", "--system", "9", "--time-limit", "-1",
                                        "--frag-limit", "254" };
    bc_test_server_t srv;
    memset(&srv, 0, sizeof(srv));
    CHECK(bc_net_init());
    memcpy(g_test_server_args, args, sizeof(args));
    CHECK(test_server_start(&srv, SD_PORT, SD_MANIFEST));
done:
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    test_server_stop(&srv);
    bc_net_shutdown();
}

/* What the command line says beats the file, and what only the file says holds: asked
 * as a browser asks. The list counts one seat less than --max (the host's), and a
 * kill limit of a points game in points. */
TEST(the_command_line_beats_the_file)
{
    bc_test_server_t srv;
    char buf[1024] = { 0 };
    bc_socket_t s;
    bool opened = false;
    memset(&srv, 0, sizeof(srv));
    FILE *f = fopen("test_door_both.toml", "w");
    ASSERT(f != NULL);
    fputs("[server]\nport = 1\nname = \"FromFile\"\nmax_players = 4\n"
          "[game]\ntime_limit = 5\nfrag_limit = 3\n", f);
    fclose(f);
    CHECK(bc_net_init());
    g_test_server_args[0] = "--config";
    g_test_server_args[1] = "test_door_both.toml";
    g_test_server_args[2] = "-n";
    g_test_server_args[3] = "FromLine";
    g_test_server_args[4] = "--max";
    g_test_server_args[5] = "6";
    CHECK(test_server_start(&srv, SD_PORT, SD_MANIFEST));    /* -p beats port = 1 */
    CHECK(bc_socket_open(&s, 0));
    opened = true;
    {
        const bc_addr_t at = { htonl(0x7F000001), htons(SD_PORT) };
        const u8 query[] = "\\status\\";
        bc_addr_t from;
        int got = 0;
        for (int i = 0; i < 50 && got <= 0; i++) {
            bc_socket_send(&s, &at, query, sizeof(query) - 1);
            Sleep(100);
            got = bc_socket_recv(&s, &from, (u8 *)buf, sizeof(buf) - 1);
        }
        CHECK(got > 0);
    }
    CHECK(strstr(buf, "\\hostname\\FromLine\\") != NULL);
    CHECK(strstr(buf, "\\maxplayers\\5\\") != NULL);
    CHECK(strstr(buf, "\\timelimit\\5\\") != NULL);
    CHECK(strstr(buf, "\\fraglimit\\30000\\") != NULL);
done:
    if (opened) bc_socket_close(&s);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    test_server_stop(&srv);
    remove("test_door_both.toml");
    bc_net_shutdown();
}

TEST(a_wrong_number_in_the_file_is_refused)
{
    FILE *f = fopen("test_door_bad.toml", "w");
    ASSERT(f != NULL);
    fputs("[game]\nsystem = 112\n", f);
    fclose(f);
    bool refused = refuses("-p 29989 --config test_door_bad.toml",
                           "test_door_bad.toml: [game].system = 112");
    remove("test_door_bad.toml");
    ASSERT(refused);
}

/* On its defaults the server would have no password. */
TEST(a_file_that_is_not_there_or_cannot_be_read_is_refused)
{
    ASSERT(refuses("-p 29989 --config test_door_none.toml", "no file test_door_none.toml"));
    ASSERT(refuses("-p 29989 --config tests", "not starting with tests"));
}

TEST(no_lan_and_the_lan_port_as_game_port_are_refused)
{
    ASSERT(refuses("--no-lan -p 6500", "takes it"));
}

TEST_MAIN_BEGIN()
    RUN(wrong_password_is_told_nothing_but_to_go);
    RUN(banned_by_either_address);
    RUN(a_seat_just_left_is_passed_over);
    RUN(full_server_says_so);
    RUN(refused_player_can_try_again);
    RUN(between_rounds_a_player_waits);
    RUN(between_rounds_refused_after_45_seconds);
    RUN(who_waits_is_not_told_to_the_browser);
    RUN(player_who_comes_again_replaces_the_old_one);
    RUN(a_silent_seat_is_given_to_its_owner_coming_back);
    RUN(another_name_puts_nobody_out);
    RUN(a_living_player_behind_the_same_address_stays);
    RUN(of_two_silent_seats_the_one_of_that_name_goes);
    RUN(a_caller_gets_a_number_and_nothing_else_until_it_is_named);
    RUN(a_caller_that_says_no_name_is_told_full_within_seconds);
    RUN(two_lost_at_once_both_get_their_seats);
    RUN(a_late_player_stays_until_15_seconds_and_harms_nobody_after);
    RUN(another_sender_address_or_the_same_key_puts_nobody_out);
    RUN(the_returner_keeps_the_score_and_others_keep_theirs);
    RUN(a_silent_seats_score_goes_to_who_came_back_too_soon);
    RUN(another_of_that_name_gets_no_score_that_is_not_theirs);
    RUN(a_new_round_in_between_hands_nothing_on_and_a_limit_reached_ends_it);
    RUN(player_who_comes_straight_back_ten_times_leaves_one_entry);
    RUN(long_message_reaches_a_player);
    RUN(silent_player_costs_the_others_nothing);
    RUN(those_still_here_hear_who_has_gone);
    RUN(goodbye_is_repeated_until_answered);
    RUN(a_goodbye_from_somebody_dropped_is_answered);
    RUN(goodbye_answers_to_strangers_are_small_and_limited);
    RUN(other_addresses_do_not_shorten_the_wait);
    RUN(a_stranger_is_answered_nothing_else);
    RUN(silent_player_is_dropped_after_45_seconds);
    RUN(no_lan_leaves_the_query_port_alone);
    RUN(a_taken_port_ends_the_server_with_exit_code_1);
    RUN(a_lan_port_that_is_none_is_refused);
    RUN(no_lan_and_the_lan_port_as_game_port_are_refused);
    RUN(the_command_line_beats_the_file);
    RUN(a_wrong_number_in_the_file_is_refused);
    RUN(a_file_that_is_not_there_or_cannot_be_read_is_refused);
    RUN(a_setting_that_is_no_number_or_out_of_range_is_refused);
    RUN(settings_at_the_ends_of_their_ranges_are_taken);
    RUN(an_unknown_option_or_one_without_its_value_is_refused);
    RUN(what_the_file_holds_that_is_no_setting_is_named_with_its_line);
    RUN(a_warning_names_the_right_line_of_several_that_look_alike);
    RUN(gamespy_switched_off_in_the_file_is_off);
    RUN(no_log_file_holds_against_a_file_named_in_server_toml);
    RUN(a_server_can_be_kept_off_the_public_lists_by_the_file);
    RUN(help_and_version_need_no_readable_server_toml);
    RUN(without_ship_data_or_file_list_the_server_does_not_start);
    RUN(a_named_log_file_keeps_what_it_held);
    RUN(a_module_hears_of_a_connection_with_the_engines_table);
#ifndef _WIN32
    RUN(stopping_server_waits_only_for_its_players);
#endif
TEST_MAIN_END()
