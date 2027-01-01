/* ports: 29834-29835 29837 */
#include "test_util.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include "ship_systems.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID_PORT_BASE   29834
#define MANIFEST_PATH  "tests/fixtures/manifest.json"
#define GAME_DIR       "tests/fixtures/"

/* Minimal ship blob header accepted by bc_parse_ship_blob_header(). */
static u8 MIN_SHIP_BLOB[256] = {     /* made whole before use */
    0x08, 0x80, 0x00, 0x00, /* blob prefix */
    0xFF, 0xFF, 0xFF, 0x3F, /* object_id = 0x3FFFFFFF */
    0x01,                   /* species_id */
    0x00, 0x00, 0x00, 0x00, /* pos.x */
    0x00, 0x00, 0x00, 0x00, /* pos.y */
    0x00, 0x00, 0x00, 0x00, /* pos.z */
};

static bool wait_for_opcode(bc_test_client_t *c, u8 opcode, int timeout_ms)
{
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(c, &msg_len, 50);
        if (!msg || msg_len <= 0) continue;
        if (msg[0] == opcode) return true;
    }
    return false;
}

static bool file_contains_text(const char *path, const char *needle)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }

    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return false;
    }
    rewind(f);

    char *buf = (char *)malloc((size_t)size + 1);
    if (!buf) {
        fclose(f);
        return false;
    }

    size_t got = fread(buf, 1, (size_t)size, f);
    buf[got] = '\0';
    fclose(f);

    bool found = strstr(buf, needle) != NULL;
    free(buf);
    return found;
}

static const u8 TEST_SHIP_DATA[] = {
    0x08, 0x80, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x3F, 0x01, 0x00, 0x00, 0xB0,
    0x42, 0x00, 0x00, 0x84, 0xC2, 0x00, 0x00, 0x92, 0xC2, 0xF5, 0x4A, 0x6F,
    0x3F, 0xFE, 0x8C, 0x96, 0x3E, 0x84, 0xE3, 0x4B, 0x3E, 0x38, 0x78, 0x4E,
    0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x4E, 0x6F, 0x76,
    0x61, 0x32, 0x06, 0x4D, 0x75, 0x6C, 0x74, 0x69, 0x31, 0xFF, 0xFF, 0x64,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x64, 0x60, 0x01, 0xFF, 0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x64, 0x00, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0x64, 0x01, 0xFF,
};

TEST(chat_sender_spoof_is_corrected)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool c0_ok = false;
    bool c1_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t c0, c1;
    memset(&srv, 0, sizeof(srv));
    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, ID_PORT_BASE, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&c0, ID_PORT_BASE, "Spoofer", 0, GAME_DIR));
    c0_ok = true;
    CHECK(test_client_connect(&c1, ID_PORT_BASE, "Observer", 1, GAME_DIR));
    c1_ok = true;

    test_client_drain(&c0, 300);
    test_client_drain(&c1, 300);

    /* Team chat is only for players with a ship: without one it does not arrive. */
    {
        u8 buf[256];
        int len = bc_build_chat(buf, sizeof(buf), 2, true, "too early");
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, buf, len));
        int msg_len = 0;
        CHECK(test_client_expect_opcode(&c1, BC_MSG_TEAM_CHAT, &msg_len, 500) == NULL);

        /* A client numbers its ship from its own seat: here the second one's. */
        u8 ship[sizeof(TEST_SHIP_DATA)];
        memcpy(ship, TEST_SHIP_DATA, sizeof(ship));
        i32 id = bc_make_ship_id(1);
        for (int i = 0; i < 4; i++) ship[4 + i] = (u8)((u32)id >> (8 * i));
        len = bc_build_object_create_team(buf, sizeof(buf), 1, 2, ship,
                                          (int)sizeof(ship));
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c1, buf, len));
        Sleep(200);
    }

    {
        u8 buf[128];
        int len = bc_build_chat(buf, sizeof(buf), 7, false, "spoof-all");
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, buf, len));

        len = bc_build_chat(buf, sizeof(buf), 6, true, "spoof-team");
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, buf, len));
    }

    {
        int msg_len = 0;
        const u8 *msg = test_client_expect_opcode(&c1, BC_MSG_CHAT, &msg_len, 2000);
        CHECK(msg != NULL);

        bc_chat_event_t ev;
        CHECK(bc_parse_chat_message(msg, msg_len, &ev));
        CHECK(ev.sender_id == 2);
        CHECK(strcmp(ev.message, "spoof-all") == 0);

        msg = test_client_expect_opcode(&c1, BC_MSG_TEAM_CHAT, &msg_len, 2000);
        CHECK(msg != NULL);
        CHECK(bc_parse_chat_message(msg, msg_len, &ev));
        CHECK(ev.sender_id == 2);
        CHECK(strcmp(ev.message, "spoof-team") == 0);
    }

cleanup:
    if (c1_ok) test_client_disconnect(&c1);
    if (c0_ok) test_client_disconnect(&c0);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST(objcreate_owner_spoof_is_rejected)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool c0_ok = false;
    bool c1_ok = false;
    int fail = 0;
    const int port = ID_PORT_BASE + 1;
    const char *log_path = "server_test_29835.log";

    bc_test_server_t srv;
    bc_test_client_t c0, c1;
    memset(&srv, 0, sizeof(srv));
    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    remove(log_path);

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, (u16)port, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&c0, (u16)port, "Spoofer", 0, GAME_DIR));
    c0_ok = true;
    CHECK(test_client_connect(&c1, (u16)port, "Observer", 1, GAME_DIR));
    c1_ok = true;

    test_client_drain(&c0, 300);
    test_client_drain(&c1, 300);

    const int min_len = test_ship_systems(MIN_SHIP_BLOB,
                                          (int)sizeof(MIN_SHIP_BLOB));
    CHECK(min_len > 0);

    /* Owner spoof: sender is slot 0, payload claims owner slot 1. */
    {
        u8 spawn[320];
        int len = bc_build_object_create_team(spawn, sizeof(spawn), 1, 0,
                                              MIN_SHIP_BLOB,
                                              min_len);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, spawn, len));
    }

    Sleep(200);
    CHECK(!wait_for_opcode(&c1, BC_OP_OBJ_CREATE_TEAM, 400));

    /* Valid spawn should still relay normally after the rejected spoof. */
    {
        u8 spawn[320];
        int len = bc_build_object_create_team(spawn, sizeof(spawn), 0, 0,
                                              MIN_SHIP_BLOB,
                                              min_len);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, spawn, len));
    }

    {
        int msg_len = 0;
        const u8 *msg = test_client_expect_opcode(&c1, BC_OP_OBJ_CREATE_TEAM,
                                                  &msg_len, 2000);
        CHECK(msg != NULL);
    }

    /* The third byte is the sender's number: the host's (1) is replaced. It is a new
     * ship, as a ship is only made once. */
    {
        u8 spawn[320];
        MIN_SHIP_BLOB[4] = 0x00;                /* object_id = 0x40000000 */
        MIN_SHIP_BLOB[5] = 0x00;
        MIN_SHIP_BLOB[6] = 0x00;
        MIN_SHIP_BLOB[7] = 0x40;
        int len = bc_build_object_create_team(spawn, sizeof(spawn), 0, 1,
                                              MIN_SHIP_BLOB,
                                              min_len);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, spawn, len));
    }

    Sleep(300);

cleanup:
    if (c1_ok) test_client_disconnect(&c1);
    if (c0_ok) test_client_disconnect(&c0);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();

    if (fail == 0) {
        if (!file_contains_text(log_path, "spoofed ObjCreate owner=1, rejecting")) {
            printf("FAIL\n    %s:%d: missing owner spoof warning in %s\n",
                   __FILE__, __LINE__, log_path);
            fail++;
        }
        if (!file_contains_text(log_path, "ship created for player 1, sent on as its own")) {
            printf("FAIL\n    %s:%d: missing warning for another player's number in %s\n",
                   __FILE__, __LINE__, log_path);
            fail++;
        }
    }
    ASSERT(fail == 0);

#undef CHECK
}

/* A client may only bring a ship under a number in its own seat. A slot-0 client
 * that sends an ObjCreateTeam whose ship number belongs to seat 1 -- even with an
 * honest header -- is dropped before relay: the watcher never sees it, while the
 * same client's own-seat spawn relays normally. This locks in the seat check the
 * spawn path relies on, which the owner-slot test above does not reach (its blob
 * number stays in seat 0). */
TEST(objcreate_foreign_seat_number_is_dropped)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool c0_ok = false;
    bool c1_ok = false;
    int fail = 0;
    const int port = ID_PORT_BASE + 3;
    const char *log_path = "server_test_29837.log";

    bc_test_server_t srv;
    bc_test_client_t c0, c1;
    memset(&srv, 0, sizeof(srv));
    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    remove(log_path);

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, (u16)port, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&c0, (u16)port, "Intruder", 0, GAME_DIR));
    c0_ok = true;
    CHECK(test_client_connect(&c1, (u16)port, "Watcher", 1, GAME_DIR));
    c1_ok = true;

    test_client_drain(&c0, 300);
    test_client_drain(&c1, 300);

    const int min_len = test_ship_systems(MIN_SHIP_BLOB,
                                          (int)sizeof(MIN_SHIP_BLOB));
    CHECK(min_len > 0);

    /* Foreign-seat number: sender is slot 0 with an honest owner-slot header, but
     * the ship number is seat 1's (0x4003FFFF = bc_make_ship_id(1)). */
    {
        u8 spawn[320];
        MIN_SHIP_BLOB[4] = 0xFF;                /* object_id = 0x4003FFFF (seat 1) */
        MIN_SHIP_BLOB[5] = 0xFF;
        MIN_SHIP_BLOB[6] = 0x03;
        MIN_SHIP_BLOB[7] = 0x40;
        int len = bc_build_object_create_team(spawn, sizeof(spawn), 0, 0,
                                              MIN_SHIP_BLOB,
                                              min_len);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, spawn, len));
    }

    Sleep(200);
    CHECK(!wait_for_opcode(&c1, BC_OP_OBJ_CREATE_TEAM, 400));

    /* The same client's own-seat spawn still relays. */
    {
        u8 spawn[320];
        MIN_SHIP_BLOB[4] = 0xFF;                /* object_id = 0x3FFFFFFF (seat 0) */
        MIN_SHIP_BLOB[5] = 0xFF;
        MIN_SHIP_BLOB[6] = 0xFF;
        MIN_SHIP_BLOB[7] = 0x3F;
        int len = bc_build_object_create_team(spawn, sizeof(spawn), 0, 0,
                                              MIN_SHIP_BLOB,
                                              min_len);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&c0, spawn, len));
    }

    {
        int msg_len = 0;
        const u8 *msg = test_client_expect_opcode(&c1, BC_OP_OBJ_CREATE_TEAM,
                                                  &msg_len, 2000);
        CHECK(msg != NULL);
    }

cleanup:
    if (c1_ok) test_client_disconnect(&c1);
    if (c0_ok) test_client_disconnect(&c0);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();

    if (fail == 0) {
        if (!file_contains_text(log_path, "not a number of its own")) {
            printf("FAIL\n    %s:%d: missing 'not a number of its own' drop in %s\n",
                   __FILE__, __LINE__, log_path);
            fail++;
        }
    }
    ASSERT(fail == 0);

#undef CHECK
}

/* A later identity message does not change the name a player joined with.
 * Newcomers are introduced from the stored identity, so after B (joined as "Bbb")
 * sends a later identity carrying a different name, a third player that joins must
 * still be introduced to B as "Bbb". */
TEST(a_name_stays_as_joined)
{
    bool net_ok = false, srv_ok = false;
    bool a_ok = false, b_ok = false, c_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t a, b, c;
    memset(&srv, 0, sizeof(srv));
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, ID_PORT_BASE, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&a, ID_PORT_BASE, "Aaa", 0, GAME_DIR));
    a_ok = true;
    CHECK(test_client_connect(&b, ID_PORT_BASE, "Bbb", 1, GAME_DIR));
    b_ok = true;

    test_client_drain(&a, 300);
    test_client_drain(&b, 300);

    /* B sends a later identity carrying "Aaa".  The connect's own identity was
     * system seq 1, so this one carries seq 2 or the reliable layer drops it as a
     * repeat. */
    {
        u8 pkt[128];
        int len = bc_client_build_keepalive_name(pkt, sizeof(pkt), b.slot,
                                                  0x0100007Fu, "Aaa");
        CHECK(len > 0);
        pkt[5] = 0x02;               /* system seq = 2 (connect used 1) */
        pkt[6] = 0x00;
        tc_send_raw(&b, pkt, len);
    }
    Sleep(300);
    test_client_drain(&b, 200);

    /* C joins and is introduced to A and B. */
    CHECK(test_client_connect(&c, ID_PORT_BASE, "Ccc", 2, GAME_DIR));
    c_ok = true;
    test_client_drain(&c, 600);

    /* Each player is introduced under the name it joined with: "Aaa" appears once
     * (A), and B is still "Bbb" -- the later identity changed nothing. */
    {
        int aaa = 0, bbb = 0;
        for (int i = 0; i < 16; i++) {
            if (c.introductions[i] == 0) continue;
            if (strcmp(c.known[i], "Aaa") == 0) aaa++;
            if (strcmp(c.known[i], "Bbb") == 0) bbb++;
        }
        CHECK(aaa == 1);             /* A, and only A */
        CHECK(bbb == 1);             /* B kept the name it joined with */
    }

cleanup:
    if (c_ok) test_client_disconnect(&c);
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* A name that arrives only after the player says it is ready still takes: the
 * server holds a "P<seat>" placeholder until then, and the first real name replaces
 * it, so a later joiner is introduced under the real name, not the placeholder. */
TEST(a_late_name_still_takes)
{
    bool net_ok = false, srv_ok = false, b_ok = false, c_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t b, c;
    memset(&srv, 0, sizeof(srv));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, ID_PORT_BASE, MANIFEST_PATH));
    srv_ok = true;

    /* B connects and says it is ready without a name first: the server stores a
     * placeholder for it. */
    tc_skip_name = true;
    {
        bool ok = test_client_connect(&b, ID_PORT_BASE, "Bbb", 0, GAME_DIR);
        tc_skip_name = false;
        CHECK(ok);
    }
    b_ok = true;
    test_client_drain(&b, 200);

    /* B now sends its real name (its first identity, so system seq 1). */
    {
        u8 pkt[128];
        int len = bc_client_build_keepalive_name(pkt, sizeof(pkt), b.slot,
                                                  0x0100007Fu, "Bbb");
        CHECK(len > 0);
        tc_send_raw(&b, pkt, len);
    }
    Sleep(300);
    test_client_drain(&b, 200);

    /* C joins: it must be introduced to B under the real name, not the placeholder. */
    CHECK(test_client_connect(&c, ID_PORT_BASE, "Ccc", 1, GAME_DIR));
    c_ok = true;
    test_client_drain(&c, 600);
    {
        int bbb = 0;
        for (int i = 0; i < 16; i++)
            if (c.introductions[i] && strcmp(c.known[i], "Bbb") == 0) bbb++;
        CHECK(bbb == 1);             /* the real name reached the newcomer */
    }

cleanup:
    tc_skip_name = false;
    if (c_ok) test_client_disconnect(&c);
    if (b_ok) test_client_disconnect(&b);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST_MAIN_BEGIN()
    RUN(chat_sender_spoof_is_corrected);
    RUN(objcreate_owner_spoof_is_rejected);
    RUN(objcreate_foreign_seat_number_is_dropped);
    RUN(a_name_stays_as_joined);
    RUN(a_late_name_still_takes);
TEST_MAIN_END()
