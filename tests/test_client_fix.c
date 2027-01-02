/* ports: 29731 */
/* Our own file for a stock client's game (client_fix.h): asked about, offered, never
 * twice, and nothing changes with the option off. */
#include "test_util.h"
#include "test_harness.h"
#include "openbc/client_fix.h"
#include "openbc/server_send.h"
#include "openbc/handshake.h"
#include "openbc/inbox.h"
#include "openbc/world.h"

#define PORT 29731
#define MANIFEST "manifests/vanilla-1.1.json"

typedef struct {
    bc_test_client_t line;      /* the socket and packet helpers of the harness */
    bc_inbox_t inbox;
    bool booted;
    u8 msg[BC_CLIENT_FIX_MAX + 256];
    int len;
} player_t;

static int g_nothings;      /* the "nothing" messages heard, by anyone */

static void take(player_t *p, const bc_transport_msg_t *m, const char *name)
{
    bc_test_client_t *c = &p->line;
    if (m->type == BC_TRANSPORT_ACK) return;
    if (m->type == BC_TRANSPORT_RELIABLE) {
        if (!(m->flags & 0x80) || !bc_inbox_put(&p->inbox, m)) return;
        bool part = (m->flags & BC_RELIABLE_FLAG_FRAGMENT) && m->payload_len >= 1;
        u8 ack[16];
        int n = bc_client_build_ack(ack, sizeof(ack), c->slot, m->seq, part ? 0x01 : 0x00);
        if (part) {
            ack[n++] = m->payload[0];
        }
        tc_send_raw(c, ack, n);
        return;
    }
    if (m->type == BC_TRANSPORT_CONNECT && m->payload_len >= 4) {
        c->slot = (u8)(m->payload[3] - BC_DIR_CLIENT);
        c->connected = true;
        u8 pkt[128];
        int n = bc_client_build_keepalive_name(pkt, sizeof(pkt), c->slot,
                                               htonl(0x7F000001), name);
        if (n > 0) tc_send_raw(c, pkt, n);
    }
    if (m->payload_len >= 3 && (m->payload[0] & 0x80))
        tc_send_low_ack(c, (u16)(m->payload[1] | (m->payload[2] << 8)));
    if (m->type == BC_TRANSPORT_BOOT) p->booted = true;
    if (m->type == BC_TRANSPORT_NOTHING) g_nothings++;
}

/* The next game message, in p->msg; false when none comes in that time */
static bool next(player_t *p, const char *name, int timeout_ms)
{
    u32 start = bc_ms_now();
    for (;;) {
        const u8 *whole = bc_inbox_next(&p->inbox, &p->len);
        if (whole) {
            if (p->len > (int)sizeof(p->msg)) return false;
            memcpy(p->msg, whole, (size_t)p->len);
            return true;
        }
        if (p->booted || (int)(bc_ms_now() - start) >= timeout_ms) return false;
        if (tc_recv_raw(&p->line, 100) <= 0) continue;
        static bc_packet_t packet;
        if (!bc_transport_parse(p->line.recv_buf, p->line.recv_len, &packet)) continue;
        for (int i = 0; i < packet.msg_count; i++) take(p, &packet.msgs[i], name);
    }
}

/* `said`: the address its connect says it has, which tells players apart here */
static bool join(player_t *p, const char *name, u32 said)
{
    static int key;
    memset(p, 0, sizeof(*p));
    p->line.sock.fd = -1;
    p->line.server_addr.ip = htonl(0x7F000001);
    p->line.server_addr.port = htons(PORT);
    if (!bc_socket_open(&p->line.sock, 0)) return false;
    u8 pkt[64];
    int n = tc_build_keyed_connect(pkt, 1000 + (u32)++key);
    memcpy(pkt + 7, &said, 4);          /* the connect's [ip:4] */
    tc_send_raw(&p->line, pkt, n);
    return next(p, name, TC_HANDSHAKE_MS);
}

static void say(player_t *p, const u8 *payload, int len)
{
    u8 pkt[256];
    int n = bc_client_build_reliable(pkt, sizeof(pkt), p->line.slot, payload, len,
                                     p->line.seq_out++);
    if (n > 0) tc_send_raw(&p->line, pkt, n);
}

static void leave_server(player_t *p)
{
    test_client_disconnect(&p->line);
    Sleep(2200);        /* the server takes a connect within 2 s for noise */
}

/* Answer the question about the file: with it at that content, or without */
static void answer(player_t *p, bool have, u32 content)
{
    u8 resp[64];
    bc_client_file_hash_t file = { string_hash(BC_CLIENT_FIX_NAME), content };
    int n = bc_client_build_checksum_resp(resp, sizeof(resp), BC_CLIENT_FIX_ROUND, 0, 1,
                                          &file, have ? 1 : 0);
    say(p, resp, n);
}

static bool asks_round(const player_t *p, int round)
{
    return p->len >= 2 && p->msg[0] == BC_OP_CHECKSUM_REQ && p->msg[1] == (u8)round;
}

static u8 text[BC_CLIENT_FIX_MAX], both[BC_CLIENT_FIX_MAX];
static int text_len, both_len;
#define V2_HASH     0x3D1E6D2Cu
static bc_test_server_t srv;
static player_t p;

TEST(offered_once)
{
    u32 said = htonl(0x0A000001);
    ASSERT(join(&p, "Ann", said));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));
    bc_checksum_request_t req;
    ASSERT(bc_client_parse_checksum_request(p.msg, p.len, &req));
    ASSERT(strcmp(req.directory, BC_CLIENT_FIX_DIR) == 0);
    ASSERT(req.filter[0] == '\0' && !req.recursive);    /* see fix_ask() */
    answer(&p, false, 0);
    ASSERT(next(&p, "Ann", 3000));
    int path = (int)strlen(BC_CLIENT_FIX_PATH);
    ASSERT(p.len == 3 + path + text_len);
    ASSERT(p.msg[0] == BC_OP_FILE_TRANSFER && p.msg[1] == path && p.msg[2] == 0);
    ASSERT(memcmp(p.msg + 3, BC_CLIENT_FIX_PATH, (size_t)path) == 0);
    ASSERT(memcmp(p.msg + 3 + path, text, (size_t)text_len) == 0);
    ASSERT(!next(&p, "Ann", 500));      /* no check before the player has answered */
    const u8 got = BC_OP_FILE_TRANSFER_ACK;
    say(&p, &got, 1);
    ASSERT(next(&p, "Ann", 3000));
    ASSERT(p.len == 1 && p.msg[0] == BC_OP_NO_FILES_LEFT);
    ASSERT(next(&p, "Ann", 3000));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));    /* did the game keep it? */
    answer(&p, true, file_hash(text, (size_t)text_len));
    ASSERT(next(&p, "Ann", 3000));
    ASSERT(asks_round(&p, 0));
    leave_server(&p);

    /* Back without it, as after Cancel or a folder that cannot be written */
    ASSERT(join(&p, "Ann", said));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));
    answer(&p, false, 0);
    ASSERT(next(&p, "Ann", 3000));
    ASSERT(asks_round(&p, 0));
    leave_server(&p);

    /* Another game on that computer: the same addresses, its own name, still asked */
    Sleep(2200);
    ASSERT(join(&p, "Abe", said));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));
    answer(&p, false, 0);
    ASSERT(next(&p, "Abe", 3000));
    ASSERT(p.msg[0] == BC_OP_FILE_TRANSFER);
    leave_server(&p);
}

TEST(present_or_old)
{
    ASSERT(join(&p, "Ben", htonl(0x0A000002)));
    answer(&p, true, file_hash(text, (size_t)text_len));
    ASSERT(next(&p, "Ben", 3000));
    ASSERT(asks_round(&p, 0));
    leave_server(&p);

    ASSERT(join(&p, "Cat", htonl(0x0A000003)));
    answer(&p, true, file_hash(text, (size_t)text_len) ^ 1);
    ASSERT(next(&p, "Cat", 3000));
    ASSERT(p.msg[0] == BC_OP_FILE_TRANSFER);
    leave_server(&p);
}

/* Two minutes of waiting: run with OPENBC_SLOW_TESTS set */
TEST(unanswered_box)
{
    u32 said = htonl(0x0A000004);
    ASSERT(join(&p, "Dan", said));
    answer(&p, false, 0);
    ASSERT(next(&p, "Dan", 3000));
    u32 start = bc_ms_now();
    g_nothings = 0;
    while (!p.booted && bc_ms_now() - start < 135000) next(&p, "Dan", 1000);
    ASSERT(p.booted);
    ASSERT(g_nothings >= 115000 / BC_QUIET_LINE_MS - 3);    /* never long silent */
    ASSERT(bc_ms_now() - start > 115000);
    leave_server(&p);       /* a game says goodbye, which frees its seat and name */
    ASSERT(join(&p, "Dan", said));
    answer(&p, false, 0);
    ASSERT(next(&p, "Dan", 3000));
    ASSERT(asks_round(&p, 0));
    leave_server(&p);
}

/* A game busy with a file check, or a player reading our box, hears nothing else; it
 * leaves a server that is silent for 45 s. */
TEST(a_game_still_joining_is_not_left_in_silence)
{
    ASSERT(join(&p, "Hal", htonl(0x0A000009)));
    g_nothings = 0;
    u32 start = bc_ms_now();
    while (bc_ms_now() - start < 3u * BC_QUIET_LINE_MS) next(&p, "Hal", 1000);
    ASSERT(g_nothings >= 2);
    leave_server(&p);
}

/* The system, time limit and end of the MissionInit that follows a join; -1 none. */
static int limit_told(player_t *pl, const char *name)
{
    const u8 ready[2] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    say(pl, ready, 2);
    while (next(pl, name, 3000))
        if (pl->len >= 4 && pl->msg[0] == BC_MSG_MISSION_INIT) return pl->msg[3];
    return -1;
}

/* Answer the file checks until the game is let in. */
static bool pass_checks(player_t *pl, const char *name)
{
    for (int i = 0; i < 40 && next(pl, name, 3000); i++) {
        if (pl->len >= 1 && pl->msg[0] == BC_OP_GAME_INIT) return true;
        if (pl->len >= 2 && pl->msg[0] == BC_OP_CHECKSUM_REQ) {
            u8 resp[64];
            int n = pl->msg[1] == 0xFF
                ? bc_client_build_checksum_final(resp, sizeof(resp), 0)
                : bc_client_build_checksum_resp(resp, sizeof(resp), pl->msg[1], 0, 0,
                                                NULL, 0);
            say(pl, resp, n);
        }
    }
    return false;
}

/* Where maps change, a game with the file is sent the limit and one without is not,
 * whether or not the server offers the file. */
TEST(the_clock_is_for_a_game_with_the_file)
{
    ASSERT(join(&p, "Fay", htonl(0x0A000006)));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));
    answer(&p, true, file_hash(both, (size_t)both_len));
    ASSERT(pass_checks(&p, "Fay"));
    ASSERT(limit_told(&p, "Fay") == 20);
    leave_server(&p);

    ASSERT(join(&p, "Gil", htonl(0x0A000007)));
    answer(&p, true, file_hash(text, (size_t)text_len));    /* the torpedo fix only */
    ASSERT(pass_checks(&p, "Gil"));     /* no file is offered on the way */
    ASSERT(limit_told(&p, "Gil") == 255);
    leave_server(&p);
}

/* The part for the clock: who has only the torpedo fix is offered both, once; who has
 * them is not asked, here or where only the torpedo fix is offered. */
TEST(the_clock_part_is_offered_with_the_torpedo_fix)
{
    ASSERT(join(&p, "Hal", htonl(0x0A000008)));
    answer(&p, true, file_hash(text, (size_t)text_len));
    ASSERT(next(&p, "Hal", 3000));
    int path = (int)strlen(BC_CLIENT_FIX_PATH);
    ASSERT(p.msg[0] == BC_OP_FILE_TRANSFER);
    ASSERT(p.len == 3 + path + both_len);
    ASSERT(memcmp(p.msg + 3 + path, both, (size_t)both_len) == 0);
    leave_server(&p);
}

/* Every text there is has its hash in the list: who holds an older one is then known
 * and told to restart. A changed text fails here: add its hash to
 * bc_client_fix_earlier() and keep the old ones. */
TEST(every_text_ever_sent_is_listed)
{
    static u8 all[BC_CLIENT_FIX_MAX + 1];
    for (u32 v = BC_FIX_TORPEDO; v <= BC_FIX_ALL; v += 2) {
        const int len = bc_client_fix_text(v, all, BC_CLIENT_FIX_MAX);
        ASSERT(len > 0);
        const u32 hash = file_hash(all, (size_t)len);
        if (bc_client_fix_earlier(hash) != v)
            fprintf(stderr, "parts %u: list { 0x%08Xu, %u }\n", (unsigned)v,
                    (unsigned)hash, (unsigned)v);
        ASSERT_EQ(bc_client_fix_earlier(hash), v);
        /* whatever a server asks for, leaving no longer stops the game */
        all[len] = '\0';
        ASSERT(strstr((const char *)all, "def Terminate(pMission"));
        ASSERT(strstr((const char *)all, "def UpdateTimeLeftDisplay("));
        /* nor does the distance check, told of a ship that is gone */
        ASSERT(strstr((const char *)all, "ConditionInRange.ExitedSet = OpenBC_ExitedSet"));
        /* and a mod's menu is touched by the part for it alone */
        ASSERT((strstr((const char *)all, "myObjectDestroyedHandler") != NULL) ==
               ((v & BC_FIX_MENUS) != 0));
    }
    ASSERT_EQ(bc_client_fix_earlier(V2_HASH), BC_FIX_TORPEDO);  /* what players have */
    ASSERT_EQ(bc_client_fix_earlier(0x12345678u), 0);
    ASSERT(both_len > text_len && both_len < BC_CLIENT_FIX_MAX);
}

/* The part for the server's own stations: its own systems and no others, and a game
 * that already holds it is not offered a file again. */
TEST(a_game_with_the_stations_part_is_known)
{
    static u8 with[BC_CLIENT_FIX_MAX + 1];
    const int len = bc_client_fix_text(BC_FIX_TORPEDO | BC_FIX_STATIONS, with,
                                       BC_CLIENT_FIX_MAX);
    ASSERT(len > text_len);
    with[len] = '\0';
    ASSERT(strstr((const char *)with, "(\"Starbase12\", \"Starbase\", \"Starbase12\")"));
    ASSERT(strstr((const char *)with, "(\"Vesuvi\", \"Vesuvi\", \"Vesuvi6\")"));
    ASSERT(!strstr((const char *)with, "Alioth"));
    char asked[32];
    snprintf(asked, sizeof(asked), "if iSpecies == %d:", BC_STATIONS_SYSTEM);
    ASSERT(strstr((const char *)with, asked));
    ASSERT(bc_client_fix_text(BC_FIX_ALL, with, BC_CLIENT_FIX_MAX) > len);
    const int again = bc_client_fix_text(BC_FIX_TORPEDO | BC_FIX_STATIONS, with,
                                         BC_CLIENT_FIX_MAX);
    ASSERT(join(&p, "Ivy", htonl(0x0A00000A)));
    ASSERT(asks_round(&p, BC_CLIENT_FIX_ROUND));
    answer(&p, true, file_hash(with, (size_t)again));
    ASSERT(next(&p, "Ivy", 3000));
    ASSERT(asks_round(&p, 0));          /* it holds the torpedo fix: nothing is offered */
    leave_server(&p);
}

TEST(off_by_default)
{
    u8 usual[256];
    int n = bc_checksum_request_build(usual, sizeof(usual), 0);
    ASSERT(join(&p, "Eve", htonl(0x0A000005)));
    ASSERT(p.len == n && memcmp(p.msg, usual, (size_t)n) == 0);
    leave_server(&p);
}

/* The file and the server must load the same systems, and every map and system must
 * fit in the server's world together. */
TEST(the_systems_of_the_file_are_the_servers)
{
    static char script[BC_CLIENT_FIX_MAX + 1];
    static bc_world_t world;
    const int with = bc_client_fix_text(BC_FIX_TORPEDO | BC_FIX_SYSTEMS, (u8 *)script,
                                        BC_CLIENT_FIX_MAX);
    ASSERT(with > 0);
    script[with] = '\0';
    int systems = 0;
    for (; bc_single_systems[systems]; systems++) {
        char entry[64];
        snprintf(entry, sizeof(entry), "(\"%s\", \"", bc_single_systems[systems]);
        ASSERT(strstr(script, entry));
    }
    const char *list = strstr(script, "for sSystem, sMenu, sFirst in (");
    ASSERT(list);
    const char *end = strstr(list, "):\n");
    ASSERT(end);
    int entries = 0;
    for (const char *at = strstr(list, "(\""); at && at < end; at = strstr(at + 1, "(\""))
        entries++;
    ASSERT(entries == systems);

    bool damaged = false;
    ASSERT(bc_world_load(&world, "data/vanilla-1.1", 1, &damaged));
    for (int map = 2; map <= 9; map++)
        ASSERT(bc_world_add(&world, "data/vanilla-1.1", map, &damaged));
    const int maps = world.place_count;
    ASSERT(bc_world_add(&world, "data/vanilla-1.1", BC_SINGLE_SYSTEMS, &damaged));
    ASSERT(maps == 12 && world.place_count == 87);
    ASSERT(bc_world_place(&world, "Riha1", 5) >= maps);
    ASSERT(bc_world_place(&world, "Yiles4", 6) >= maps);
}

int main(void)
{
    printf("test_client_fix\n");
    if (!bc_net_init()) return 1;
    text_len = bc_client_fix_text(BC_FIX_TORPEDO, text, (int)sizeof(text));
    both_len = bc_client_fix_text(BC_FIX_TORPEDO | BC_FIX_CLOCK, both, (int)sizeof(both));
    if (both_len <= 0) return 1;
    if (text_len <= 0) return 1;
    run_test_the_systems_of_the_file_are_the_servers();

    g_test_server_args[0] = "--no-checksum";
    g_test_server_args[1] = "--torpedo-fix";
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    run_test_offered_once();
    run_test_every_text_ever_sent_is_listed();
    run_test_a_game_with_the_stations_part_is_known();
    run_test_present_or_old();
    if (getenv("OPENBC_SLOW_TESTS")) run_test_unanswered_box();
    test_server_stop(&srv);

    /* Maps that change between rounds, and no file offered */
    g_test_server_args[1] = "--maps";
    g_test_server_args[2] = "3,1";
    g_test_server_args[3] = "--time-limit";
    g_test_server_args[4] = "20";
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    run_test_the_clock_is_for_a_game_with_the_file();
    test_server_stop(&srv);

    g_test_server_args[1] = "--clock-fix";
    g_test_server_args[2] = NULL;
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    run_test_the_clock_part_is_offered_with_the_torpedo_fix();
    test_server_stop(&srv);
    g_test_server_args[2] = g_test_server_args[3] = g_test_server_args[4] = NULL;

    g_test_server_args[1] = NULL;
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    run_test_off_by_default();
    run_test_a_game_still_joining_is_not_left_in_silence();
    test_server_stop(&srv);

    bc_net_shutdown();
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
