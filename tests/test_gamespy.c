/*
 * GameSpy query/response tests.
 *
 * Unit tests for response building, secure challenge, gsmsalg, and
 * integration tests including a mock master server that performs
 * the full heartbeat -> secure -> validate -> status handshake.
 */

#include "test_util.h"
#include "test_harness.h"
#include "openbc/gamespy.h"
#include "openbc/master.h"
#include <string.h>

/* --- Helper: initialize a test bc_server_info_t --- */

static void gs_test_info(bc_server_info_t *info, const char *hostname,
                          const char *mapname, int numplayers, int maxplayers)
{
    memset(info, 0, sizeof(*info));
    snprintf(info->hostname, sizeof(info->hostname), "%s", hostname);
    snprintf(info->missionscript, sizeof(info->missionscript), "Multi1");
    snprintf(info->mapname, sizeof(info->mapname), "%s", mapname);
    snprintf(info->gamemode, sizeof(info->gamemode), "openplaying");
    snprintf(info->system, sizeof(info->system), "DeepSpace9");
    info->numplayers = numplayers;
    info->maxplayers = maxplayers;
    info->timelimit = 0;
    info->fraglimit = 0;
}

/* --- Helper: extract a GameSpy value from a response string --- */

static const char *gs_find_value(const char *response, int resp_len,
                                  const char *key, int *value_len)
{
    int klen = (int)strlen(key);

    for (int i = 0; i < resp_len; i++) {
        if (response[i] != '\\') continue;

        int start = i + 1;
        if (start + klen >= resp_len) continue;
        if (memcmp(response + start, key, (size_t)klen) != 0) continue;
        if (response[start + klen] != '\\') continue;

        int vstart = start + klen + 1;
        int vend = vstart;
        while (vend < resp_len && response[vend] != '\\')
            vend++;
        *value_len = vend - vstart;
        return response + vstart;
    }
    return NULL;
}

static bool gs_has_value(const char *response, int resp_len,
                          const char *key, const char *expected)
{
    int vlen = 0;
    const char *val = gs_find_value(response, resp_len, key, &vlen);
    if (!val) return false;
    int elen = (int)strlen(expected);
    return vlen == elen && memcmp(val, expected, (size_t)elen) == 0;
}

static bool gs_has_key(const char *response, int resp_len, const char *key)
{
    int vlen = 0;
    return gs_find_value(response, resp_len, key, &vlen) != NULL;
}

/* ======================================================================
 * Unit tests: bc_gamespy_build_response (stock BC QR1 format)
 * ====================================================================== */

TEST(response_basic_fields)
{
    bc_server_info_t info;
    gs_test_info(&info, "Test Server", "TestMap", 2, 6);

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);

    ASSERT(len > 0);

    /* Info callback comes FIRST (verified from stock dedi trace) */
    ASSERT(memcmp(buf, "\\gamename\\bcommander\\gamever\\60\\location\\0", 41) == 0);

    /* Basic callback fields */
    ASSERT(gs_has_value((char *)buf, len, "hostname", "Test Server"));
    ASSERT(gs_has_value((char *)buf, len, "missionscript", "Multi1"));
    ASSERT(gs_has_value((char *)buf, len, "mapname", "TestMap"));
    ASSERT(gs_has_value((char *)buf, len, "numplayers", "2"));
    ASSERT(gs_has_value((char *)buf, len, "maxplayers", "6"));
    ASSERT(gs_has_value((char *)buf, len, "gamemode", "openplaying"));

    /* Info callback fields (come FIRST in stock BC response) */
    ASSERT(gs_has_value((char *)buf, len, "gamename", "bcommander"));
    ASSERT(gs_has_value((char *)buf, len, "gamever", "60"));
    ASSERT(gs_has_value((char *)buf, len, "location", "0"));

    /* Rules callback fields */
    ASSERT(gs_has_value((char *)buf, len, "timelimit", "0"));
    ASSERT(gs_has_value((char *)buf, len, "fraglimit", "0"));
    ASSERT(gs_has_value((char *)buf, len, "system", "DeepSpace9"));
    ASSERT(gs_has_value((char *)buf, len, "password", "0"));

    /* Stock QR SDK order: \final\ then \queryid\ (queryid is last field) */
    ASSERT(gs_has_key((char *)buf, len, "queryid"));
    ASSERT(gs_has_key((char *)buf, len, "final"));

    /* Verify \final\ comes BEFORE \queryid\ in the response */
    const char *final_pos = strstr((char *)buf, "\\final\\");
    const char *qid_pos = strstr((char *)buf, "\\queryid\\");
    ASSERT(final_pos != NULL);
    ASSERT(qid_pos != NULL);
    ASSERT(final_pos < qid_pos);
}

TEST(response_password_field)
{
    bc_server_info_t info;
    gs_test_info(&info, "PW Test", "Map", 0, 8);

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "password", "0"));
}

TEST(response_queryid_echoed)
{
    bc_server_info_t info;
    gs_test_info(&info, "QID Test", "Map", 0, 8);

    /* Query with queryid -- should echo it back */
    const char *query = "\\basic\\\\queryid\\42.1\\";
    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info,
                                         (const u8 *)query,
                                         (int)strlen(query));

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "queryid", "42.1"));

    /* Stock QR SDK: response ends with \queryid\N.M (no trailing \) */
    const char *last_qid = strstr((char *)buf, "\\queryid\\42.1");
    ASSERT(last_qid != NULL);
}

TEST(response_default_queryid)
{
    /* Query WITHOUT queryid -- response should still have queryid 1.1
     * (stock BC always appends queryid via qr_flush_send) */
    bc_server_info_t info;
    gs_test_info(&info, "DefQID", "Map", 0, 8);

    const char *query = "\\basic\\";
    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info,
                                         (const u8 *)query,
                                         (int)strlen(query));

    ASSERT(len > 0);

    /* Default queryid 1.1 should be present */
    ASSERT(gs_has_value((char *)buf, len, "queryid", "1.1"));

    /* \final\ must come before \queryid\ */
    const char *fp = strstr((char *)buf, "\\final\\");
    const char *qp = strstr((char *)buf, "\\queryid\\");
    ASSERT(fp != NULL && qp != NULL && fp < qp);
}

TEST(response_null_query)
{
    bc_server_info_t info;
    gs_test_info(&info, "Null", "Map", 1, 4);

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "hostname", "Null"));

    /* Default queryid should be present even with NULL query */
    ASSERT(gs_has_value((char *)buf, len, "queryid", "1.1"));

    /* \final\ before \queryid\ */
    const char *fp = strstr((char *)buf, "\\final\\");
    const char *qp = strstr((char *)buf, "\\queryid\\");
    ASSERT(fp != NULL && qp != NULL && fp < qp);
}

TEST(is_query_detection)
{
    const u8 query[] = "\\basic\\";
    ASSERT(bc_gamespy_is_query(query, sizeof(query) - 1));

    const u8 game_pkt[] = { 0xFF, 0x01, 0x04, 0x02 };
    ASSERT(!bc_gamespy_is_query(game_pkt, sizeof(game_pkt)));

    ASSERT(!bc_gamespy_is_query(NULL, 0));
}

TEST(response_status_query)
{
    bc_server_info_t info;
    gs_test_info(&info, "Status Test", "Map", 3, 8);

    const char *query = "\\status\\\\queryid\\7.1\\";
    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info,
                                         (const u8 *)query,
                                         (int)strlen(query));

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "hostname", "Status Test"));
    ASSERT(gs_has_value((char *)buf, len, "numplayers", "3"));
    ASSERT(gs_has_value((char *)buf, len, "queryid", "7.1"));
    ASSERT(gs_has_value((char *)buf, len, "password", "0"));
    ASSERT(gs_has_value((char *)buf, len, "timelimit", "0"));
    ASSERT(gs_has_value((char *)buf, len, "fraglimit", "0"));
    ASSERT(gs_has_value((char *)buf, len, "system", "DeepSpace9"));
}

TEST(response_with_limits)
{
    /* Verify timelimit/fraglimit are correctly rendered */
    bc_server_info_t info;
    gs_test_info(&info, "Limits", "Map", 0, 8);
    info.timelimit = 15;
    info.fraglimit = 25;

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "timelimit", "15"));
    ASSERT(gs_has_value((char *)buf, len, "fraglimit", "25"));
}

/* ======================================================================
 * Unit tests: \secure\ challenge detection and extraction
 * ====================================================================== */

TEST(is_secure_detection)
{
    const u8 secure[] = "\\secure\\abcdef";
    ASSERT(bc_gamespy_is_secure(secure, sizeof(secure) - 1));

    const u8 query[] = "\\basic\\";
    ASSERT(!bc_gamespy_is_secure(query, sizeof(query) - 1));

    const u8 short_pkt[] = "\\secure";
    ASSERT(!bc_gamespy_is_secure(short_pkt, sizeof(short_pkt) - 1));

    ASSERT(!bc_gamespy_is_secure(NULL, 0));
}

TEST(extract_secure_challenge)
{
    char out[64];

    const u8 pkt1[] = "\\secure\\abc123";
    int len = bc_gamespy_extract_secure(pkt1, sizeof(pkt1) - 1,
                                         out, sizeof(out));
    ASSERT(len == 6);
    ASSERT(strcmp(out, "abc123") == 0);

    const u8 pkt2[] = "\\secure\\HELLO\\final\\";
    len = bc_gamespy_extract_secure(pkt2, sizeof(pkt2) - 1,
                                     out, sizeof(out));
    ASSERT(len == 5);
    ASSERT(strcmp(out, "HELLO") == 0);

    const u8 pkt3[] = "\\secure\\";
    len = bc_gamespy_extract_secure(pkt3, sizeof(pkt3) - 1,
                                     out, sizeof(out));
    ASSERT(len == 0);

    const u8 pkt4[] = "\\basic\\";
    len = bc_gamespy_extract_secure(pkt4, sizeof(pkt4) - 1,
                                     out, sizeof(out));
    ASSERT(len == 0);
}

/* ======================================================================
 * Unit tests: gsmsalg and validate response
 * ====================================================================== */

TEST(gsmsalg_produces_output)
{
    char dst[89];
    bc_gsmsalg(dst, "abcdef", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(strlen(dst) > 0);

    for (int i = 0; dst[i]; i++) {
        char c = dst[i];
        ASSERT((c >= 'A' && c <= 'Z') ||
               (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9') ||
               c == '+' || c == '/');
    }
}

TEST(gsmsalg_deterministic)
{
    char dst1[89], dst2[89];
    bc_gsmsalg(dst1, "TEST42", BC_GAMESPY_SECRET_KEY, 0);
    bc_gsmsalg(dst2, "TEST42", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(strcmp(dst1, dst2) == 0);
}

TEST(gsmsalg_different_challenges)
{
    char dst1[89], dst2[89];
    bc_gsmsalg(dst1, "aaaaaa", BC_GAMESPY_SECRET_KEY, 0);
    bc_gsmsalg(dst2, "bbbbbb", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(strcmp(dst1, dst2) != 0);
}

TEST(gsmsalg_length_multiple_of_4)
{
    char dst[89];
    bc_gsmsalg(dst, "xyz", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(strlen(dst) % 4 == 0);

    bc_gsmsalg(dst, "abcdef", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(strlen(dst) % 4 == 0);
}

TEST(gsmsalg_empty_challenge)
{
    char dst[89];
    bc_gsmsalg(dst, "", BC_GAMESPY_SECRET_KEY, 0);
    ASSERT(dst[0] == '\0');
}

TEST(build_validate_response)
{
    u8 buf[512];
    int len = bc_gamespy_build_validate(buf, sizeof(buf), "testch");

    ASSERT(len > 0);
    ASSERT(gs_has_value((char *)buf, len, "gamename", "bcommander"));
    ASSERT(gs_has_value((char *)buf, len, "gamever", "1.6"));

    int vlen = 0;
    const char *val = gs_find_value((char *)buf, len, "validate", &vlen);
    ASSERT(val != NULL);
    ASSERT(vlen > 0);

    ASSERT(gs_has_value((char *)buf, len, "queryid", "1.1"));
}

TEST(build_validate_deterministic)
{
    u8 buf1[512], buf2[512];
    int len1 = bc_gamespy_build_validate(buf1, sizeof(buf1), "xyz123");
    int len2 = bc_gamespy_build_validate(buf2, sizeof(buf2), "xyz123");

    ASSERT(len1 == len2);
    ASSERT(memcmp(buf1, buf2, (size_t)len1) == 0);
}

/* Verify player_names[] array is large enough for all peer slots and that
 * the response builder emits every entry without overflow. */
TEST(player_names_covers_all_slots)
{
    bc_server_info_t info;
    gs_test_info(&info, "SlotTest", "DM", BC_MAX_PLAYERS - 1, BC_MAX_PLAYERS - 1);

    /* Fill every slot: index 0 = dedi, indices 1..(BC_MAX_PLAYERS-1) = humans */
    snprintf(info.player_names[0], sizeof(info.player_names[0]),
             "Dedicated Server");
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        snprintf(info.player_names[i], sizeof(info.player_names[i]),
                 "Player%d", i);
    }
    info.player_count = BC_MAX_PLAYERS;

    u8 buf[2048];
    const u8 query[] = "\\status\\";
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info,
                                        query, (int)sizeof(query) - 1);
    ASSERT(len > 0);

    /* Every player entry must appear in the response */
    ASSERT(gs_has_value((char *)buf, len, "player_0", "Dedicated Server"));
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        char key[16], val[16];
        snprintf(key, sizeof(key), "player_%d", i);
        snprintf(val, sizeof(val), "Player%d", i);
        ASSERT(gs_has_value((char *)buf, len, key, val));
    }
}

/* ======================================================================
 * Integration tests: server responds to GameSpy queries
 * ====================================================================== */

#define GS_PORT      29877
#define GS_TIMEOUT   2000  /* ms */
#define MANIFEST_PATH "tests/fixtures/manifest.json"

TEST(server_responds_to_lan_query)
{
    bc_test_server_t srv;
    ASSERT(bc_net_init());
    ASSERT(test_server_start(&srv, GS_PORT, MANIFEST_PATH));

    bc_socket_t sock;
    ASSERT(bc_socket_open(&sock, 0));

    bc_addr_t srv_addr;
    srv_addr.ip = htonl(0x7F000001);
    srv_addr.port = htons(GS_PORT);

    const char *query = "\\status\\";
    bc_socket_send(&sock, &srv_addr, (const u8 *)query,
                   (int)strlen(query));

    u8 resp[1024];
    bc_addr_t from;
    bool got_response = false;

    for (int i = 0; i < 20; i++) {
        int got = bc_socket_recv(&sock, &from, resp, sizeof(resp));
        if (got > 0) {
            got_response = true;

            /* Stock BC response fields (verified from trace) */
            ASSERT(gs_has_value((char *)resp, got, "gamename", "bcommander"));
            ASSERT(gs_has_value((char *)resp, got, "gamever", "60"));
            ASSERT(gs_has_key((char *)resp, got, "hostname"));
            ASSERT(gs_has_key((char *)resp, got, "missionscript"));
            ASSERT(gs_has_key((char *)resp, got, "mapname"));
            ASSERT(gs_has_key((char *)resp, got, "numplayers"));
            ASSERT(gs_has_key((char *)resp, got, "maxplayers"));
            ASSERT(gs_has_key((char *)resp, got, "gamemode"));
            ASSERT(gs_has_key((char *)resp, got, "timelimit"));
            ASSERT(gs_has_key((char *)resp, got, "fraglimit"));
            ASSERT(gs_has_key((char *)resp, got, "system"));
            ASSERT(gs_has_value((char *)resp, got, "password", "0"));
            ASSERT(gs_has_key((char *)resp, got, "queryid"));
            /* \final\ before \queryid\ */
            ASSERT(strstr((char *)resp, "\\final\\") != NULL);
            ASSERT(strstr((char *)resp, "\\final\\") <
                   strstr((char *)resp, "\\queryid\\"));
            break;
        }
        Sleep(100);
    }
    ASSERT(got_response);

    bc_socket_close(&sock);
    test_server_stop(&srv);
    bc_net_shutdown();
}

TEST(server_responds_with_queryid)
{
    bc_test_server_t srv;
    ASSERT(bc_net_init());
    ASSERT(test_server_start(&srv, GS_PORT, MANIFEST_PATH));

    bc_socket_t sock;
    ASSERT(bc_socket_open(&sock, 0));

    bc_addr_t srv_addr;
    srv_addr.ip = htonl(0x7F000001);
    srv_addr.port = htons(GS_PORT);

    const char *query = "\\status\\\\queryid\\99.1\\";
    bc_socket_send(&sock, &srv_addr, (const u8 *)query,
                   (int)strlen(query));

    u8 resp[1024];
    bc_addr_t from;
    bool got_response = false;

    for (int i = 0; i < 20; i++) {
        int got = bc_socket_recv(&sock, &from, resp, sizeof(resp));
        if (got > 0) {
            got_response = true;
            ASSERT(gs_has_value((char *)resp, got, "queryid", "99.1"));
            ASSERT(gs_has_key((char *)resp, got, "hostname"));
            break;
        }
        Sleep(100);
    }
    ASSERT(got_response);

    bc_socket_close(&sock);
    test_server_stop(&srv);
    bc_net_shutdown();
}

TEST(server_responds_to_secure_challenge)
{
    bc_test_server_t srv;
    ASSERT(bc_net_init());
    ASSERT(test_server_start(&srv, GS_PORT, MANIFEST_PATH));

    bc_socket_t sock;
    ASSERT(bc_socket_open(&sock, 0));

    bc_addr_t srv_addr;
    srv_addr.ip = htonl(0x7F000001);
    srv_addr.port = htons(GS_PORT);

    const char *challenge = "\\secure\\abc123";
    bc_socket_send(&sock, &srv_addr, (const u8 *)challenge,
                   (int)strlen(challenge));

    u8 resp[1024];
    bc_addr_t from;
    bool got_response = false;

    for (int i = 0; i < 20; i++) {
        int got = bc_socket_recv(&sock, &from, resp, sizeof(resp));
        if (got > 0) {
            got_response = true;

            ASSERT(gs_has_value((char *)resp, got, "gamename", "bcommander"));
            ASSERT(gs_has_value((char *)resp, got, "gamever", "1.6"));

            int vlen = 0;
            const char *val = gs_find_value((char *)resp, got, "validate", &vlen);
            ASSERT(val != NULL);
            ASSERT(vlen > 0);

            char expected[89];
            bc_gsmsalg(expected, "abc123", BC_GAMESPY_SECRET_KEY, 0);
            ASSERT(vlen == (int)strlen(expected));
            ASSERT(memcmp(val, expected, (size_t)vlen) == 0);
            break;
        }
        Sleep(100);
    }
    ASSERT(got_response);

    bc_socket_close(&sock);
    test_server_stop(&srv);
    bc_net_shutdown();
}

/* ======================================================================
 * Integration test: mock master server
 *
 * Simulates the full master server handshake:
 *   1. Server sends heartbeat to mock master
 *   2. Mock master sends \secure\<challenge>
 *   3. Server responds with \validate\<hash>
 *   4. Mock master verifies the hash
 *   5. Mock master sends \status\ query
 *   6. Server responds with full server info
 * ====================================================================== */

#define MOCK_MASTER_PORT  29741
#define MOCK_GAME_PORT    29742

/* Start a server that heartbeats to our mock master */
static bool start_server_with_master(bc_test_server_t *srv, u16 game_port,
                                      u16 master_port, const char *manifest)
{
    memset(srv, 0, sizeof(*srv));
    srv->port = game_port;

#ifdef _WIN32
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "build\\openbc-server.exe --manifest %s -v --log-file server_test.log "
             "--master 127.0.0.1:%u -p %u",
             manifest, master_port, game_port);

    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);

    if (!CreateProcess(NULL, cmd, NULL, NULL, FALSE,
                       CREATE_NO_WINDOW, NULL, NULL, &si, &srv->pi)) {
        fprintf(stderr, "  HARNESS: CreateProcess failed (err=%lu)\n",
                GetLastError());
        return false;
    }

    srv->running = true;
    test_server_registry_add(srv->pi.hProcess);
#else
    char arg_master[64];
    char arg_port[32];
    snprintf(arg_master, sizeof(arg_master), "127.0.0.1:%u", master_port);
    snprintf(arg_port,   sizeof(arg_port),   "%u", game_port);

    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "  HARNESS: fork() failed\n");
        return false;
    }
    if (pid == 0) {
        execl("build/openbc-server", "build/openbc-server",
              "--manifest", manifest,
              "-v",
              "--log-file", "server_test.log",
              "--master", arg_master,
              "-p", arg_port,
              (char *)NULL);
        _exit(1);
    }

    srv->pid = pid;
    srv->running = true;
    test_server_registry_add(srv->pid);
#endif
    return true;
}

TEST(mock_master_full_handshake)
{
    bc_socket_t master;
    bc_test_server_t srv;
    bool net_ok = false, sock_ok = false, srv_ok = false;
    int fail = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; goto cleanup; \
    } \
} while(0)

    CHECK(bc_net_init());
    net_ok = true;

    /* Step 1: Open mock master socket */
    CHECK(bc_socket_open(&master, MOCK_MASTER_PORT));
    sock_ok = true;

    /* Step 2: Start server with our mock master */
    CHECK(start_server_with_master(&srv, MOCK_GAME_PORT, MOCK_MASTER_PORT,
                                     MANIFEST_PATH));
    srv_ok = true;

    /* Step 3: Wait for heartbeat from server */
    {
        u8 recv_buf[2048];
        bc_addr_t from;
        int got;
        bool got_heartbeat = false;

        for (int i = 0; i < 50; i++) {
            got = bc_socket_recv(&master, &from, recv_buf, sizeof(recv_buf));
            if (got > 0) {
                recv_buf[got] = '\0';
                /* Verify heartbeat format: \heartbeat\<port>\gamename\bcommander\ */
                CHECK(gs_has_key((char *)recv_buf, got, "heartbeat"));
                CHECK(gs_has_value((char *)recv_buf, got, "gamename", "bcommander"));
                got_heartbeat = true;
                break;
            }
            Sleep(100);
        }
        CHECK(got_heartbeat);

        /* Step 4: Send \secure\ challenge back to server */
        const char *challenge_str = "MOCKCH";
        char secure_pkt[64];
        int secure_len = snprintf(secure_pkt, sizeof(secure_pkt),
                                   "\\secure\\%s", challenge_str);
        bc_socket_send(&master, &from, (const u8 *)secure_pkt, secure_len);

        /* Step 5: Wait for \validate\ response */
        bool got_validate = false;
        for (int i = 0; i < 30; i++) {
            got = bc_socket_recv(&master, &from, recv_buf, sizeof(recv_buf));
            if (got > 0) {
                recv_buf[got] = '\0';
                if (gs_has_key((char *)recv_buf, got, "validate")) {
                    got_validate = true;

                    /* Verify gamename and gamever (validate path = "1.6") */
                    CHECK(gs_has_value((char *)recv_buf, got, "gamename", "bcommander"));
                    CHECK(gs_has_value((char *)recv_buf, got, "gamever", "1.6"));

                    /* Verify the validate hash matches our own computation */
                    char expected_hash[89];
                    bc_gsmsalg(expected_hash, challenge_str, BC_GAMESPY_SECRET_KEY, 0);

                    int vlen = 0;
                    const char *val = gs_find_value((char *)recv_buf, got,
                                                     "validate", &vlen);
                    CHECK(val != NULL);
                    CHECK(vlen == (int)strlen(expected_hash));
                    CHECK(memcmp(val, expected_hash, (size_t)vlen) == 0);
                    break;
                }
            }
            Sleep(100);
        }
        CHECK(got_validate);

        /* Step 6: Send a \status\ query (like master verifying server info) */
        const char *status_query = "\\status\\";
        bc_socket_send(&master, &from, (const u8 *)status_query,
                       (int)strlen(status_query));

        /* Step 7: Wait for server info response */
        bool got_info = false;
        for (int i = 0; i < 30; i++) {
            got = bc_socket_recv(&master, &from, recv_buf, sizeof(recv_buf));
            if (got > 0) {
                recv_buf[got] = '\0';
                if (gs_has_key((char *)recv_buf, got, "hostname")) {
                    got_info = true;

                    /* Verify all stock BC QR1 fields */
                    /* Basic callback */
                    CHECK(gs_has_key((char *)recv_buf, got, "missionscript"));
                    CHECK(gs_has_key((char *)recv_buf, got, "mapname"));
                    CHECK(gs_has_key((char *)recv_buf, got, "numplayers"));
                    CHECK(gs_has_key((char *)recv_buf, got, "maxplayers"));
                    CHECK(gs_has_key((char *)recv_buf, got, "gamemode"));
                    /* Info callback */
                    CHECK(gs_has_value((char *)recv_buf, got,
                                         "gamename", "bcommander"));
                    CHECK(gs_has_value((char *)recv_buf, got, "gamever", "60"));
                    /* Rules callback */
                    CHECK(gs_has_key((char *)recv_buf, got, "timelimit"));
                    CHECK(gs_has_key((char *)recv_buf, got, "fraglimit"));
                    CHECK(gs_has_key((char *)recv_buf, got, "system"));
                    CHECK(gs_has_value((char *)recv_buf, got, "password", "0"));
                    CHECK(gs_has_key((char *)recv_buf, got, "queryid"));
                    /* \final\ before \queryid\ */
                    CHECK(strstr((char *)recv_buf, "\\final\\") != NULL);
                    CHECK(strstr((char *)recv_buf, "\\final\\") <
                           strstr((char *)recv_buf, "\\queryid\\"));
                    break;
                }
            }
            Sleep(100);
        }
        CHECK(got_info);
    }

#undef CHECK

cleanup:
    if (srv_ok) test_server_stop(&srv);
    if (sock_ok) bc_socket_close(&master);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

/* ======================================================================
 * Unit tests: bc_gamespy_sanitize_name (security: QR1 injection prevention)
 *
 * A player name that contains a backslash (\) can inject extra key-value
 * pairs into a GameSpy QR1 response, because backslash is the QR1 field
 * delimiter.  For example, the raw name:
 *
 *   "Eve\numplayers\99"
 *
 * would produce a \player_N\ entry of the form:
 *
 *   \player_1\Eve\numplayers\99
 *
 * which a compliant QR1 parser reads as TWO key-value pairs:
 *   player_1  = "Eve"
 *   numplayers = "99"
 *
 * bc_gamespy_sanitize_name() eliminates this by stripping all backslashes
 * and ASCII control characters before the name enters the response buffer.
 * ====================================================================== */

TEST(sanitize_normal_name_unchanged)
{
    /* A plain ASCII name with no special characters must pass through intact. */
    char dst[32];
    bc_gamespy_sanitize_name(dst, sizeof(dst), "Picard");
    ASSERT(strcmp(dst, "Picard") == 0);
}

TEST(sanitize_strips_backslash)
{
    /* Backslash is the QR1 key-value delimiter; it must be removed. */
    char dst[32];
    bc_gamespy_sanitize_name(dst, sizeof(dst), "Eve\\numplayers\\99");
    ASSERT(strcmp(dst, "Evenumplayers99") == 0);
}

TEST(sanitize_strips_leading_backslash)
{
    /* A name that starts with a backslash is especially dangerous because it
     * would terminate the previous key's value immediately.  Must be stripped. */
    char dst[32];
    bc_gamespy_sanitize_name(dst, sizeof(dst), "\\injected");
    ASSERT(strcmp(dst, "injected") == 0);
}

TEST(sanitize_strips_control_chars)
{
    /* ASCII control characters (< 0x20) are not valid in display names and
     * can confuse parsers that treat NUL/CR/LF as record terminators. */
    char dst[32];
    /* 0x01 (SOH), 0x0A (LF), 0x0D (CR), 0x1F (US) -- all must be stripped. */
    bc_gamespy_sanitize_name(dst, sizeof(dst), "A\x01" "B\x0A" "C\x0D" "D\x1F" "E");
    ASSERT(strcmp(dst, "ABCDE") == 0);
}

TEST(sanitize_empty_src)
{
    /* An empty source string yields an empty destination. */
    char dst[32];
    dst[0] = 'X';  /* pre-poison to verify NUL-termination */
    bc_gamespy_sanitize_name(dst, sizeof(dst), "");
    ASSERT(dst[0] == '\0');
}

TEST(sanitize_only_backslashes)
{
    /* A name composed entirely of backslashes collapses to an empty string. */
    char dst[32];
    bc_gamespy_sanitize_name(dst, sizeof(dst), "\\\\\\");
    ASSERT(dst[0] == '\0');
}

TEST(sanitize_truncates_to_dst_size)
{
    /* Names that exceed dst_size must be silently truncated, not overflowed. */
    char dst[8];   /* can hold 7 chars + NUL */
    bc_gamespy_sanitize_name(dst, sizeof(dst), "ABCDEFGHIJ");
    ASSERT(strlen(dst) == 7);
    ASSERT(strcmp(dst, "ABCDEFG") == 0);
}

TEST(sanitize_zero_dst_size_noop)
{
    /* dst_size == 0 must be a safe no-op (no write at all). */
    char dst[4] = "XYZ";
    bc_gamespy_sanitize_name(dst, 0, "hello");
    /* dst must be unchanged */
    ASSERT(dst[0] == 'X' && dst[1] == 'Y' && dst[2] == 'Z');
}

TEST(sanitize_injection_not_in_response)
{
    /* End-to-end injection test: confirm that a name crafted to spoof
     * numplayers does NOT produce a second numplayers key in the response.
     *
     * Attack vector: player name = "Eve\numplayers\99"
     * Without sanitization: response contains \numplayers\99 after the player
     * entry, overwriting the real numplayers value as seen by QR1 parsers.
     * With sanitization:    the response numplayers value equals the real count. */
    bc_server_info_t info;
    gs_test_info(&info, "Test", "DM", 1, 6);

    /* Manually populate player_names[] as server_dispatch.c would -- but using
     * the sanitizer, which is what the fix requires. */
    bc_gamespy_sanitize_name(info.player_names[1], sizeof(info.player_names[0]),
                              "Eve\\numplayers\\99");
    info.player_count = 2;

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);
    ASSERT(len > 0);

    /* The real numplayers must still be "1", not "99". */
    ASSERT(gs_has_value((char *)buf, len, "numplayers", "1"));

    /* The sanitized player name "Evenumplayers99" must appear once. */
    int vlen = 0;
    const char *player_val = gs_find_value((char *)buf, len, "player_1", &vlen);
    ASSERT(player_val != NULL);
    ASSERT(vlen == (int)strlen("Evenumplayers99"));
    ASSERT(memcmp(player_val, "Evenumplayers99", (size_t)vlen) == 0);
}

TEST(sanitize_hostname_spoof_attempt)
{
    /* A name designed to inject a fake hostname field must be blocked. */
    bc_server_info_t info;
    gs_test_info(&info, "RealHost", "DM", 1, 6);

    bc_gamespy_sanitize_name(info.player_names[1], sizeof(info.player_names[0]),
                              "Bad\\hostname\\FakeHost");
    info.player_count = 2;

    u8 buf[1024];
    int len = bc_gamespy_build_response(buf, sizeof(buf), &info, NULL, 0);
    ASSERT(len > 0);

    /* The legitimate hostname must be "RealHost", not "FakeHost". */
    ASSERT(gs_has_value((char *)buf, len, "hostname", "RealHost"));
}

TEST(masterserver_txt_entries)
{
    const char *path = "build/test_gamespy_masterserver.txt";
    FILE *file = fopen(path, "wb+");
    ASSERT(file != NULL);

    bool fixture_ok =
        fputs(" \t# ignored\r\n\r\n \t\r\n"
              "127.0.0.1:0\n"
              "127.0.0.1:65536\n"
              "127.0.0.1:27900junk\n"
              "127.0.0.1\n"
              " \t127.0.0.1:27900 \t\r\n", file) >= 0 &&
        fprintf(file, "%260s127.0.0.1:27901\n", "") > 0 &&
        fputs("127.0.0.2:65535", file) >= 0 &&
        fseek(file, 0, SEEK_SET) == 0;

    bc_master_list_t masters = {0};
    bool net_ok = fixture_ok && bc_net_init();
    if (net_ok) {
        bc_master_load_txt(&masters, file, 22101);
        bc_net_shutdown();
    }
    fclose(file);
    remove(path);

    ASSERT(fixture_ok);
    ASSERT(net_ok);
    ASSERT_EQ_INT(masters.count, 2);
    ASSERT_EQ_INT(masters.game_port, 22101);
    ASSERT(strcmp(masters.entries[0].hostname, "127.0.0.1:27900") == 0);
    ASSERT(strcmp(masters.entries[1].hostname, "127.0.0.2:65535") == 0);
    ASSERT_EQ_INT(masters.entries[0].addr.port, htons(27900));
    ASSERT_EQ_INT(masters.entries[1].addr.port, htons(65535));
}

/* ======================================================================
 * Test runner
 * ====================================================================== */

TEST_MAIN_BEGIN()

    /* Unit tests: response building */
    RUN(response_basic_fields);
    RUN(response_password_field);
    RUN(response_queryid_echoed);
    RUN(response_default_queryid);
    RUN(response_null_query);
    RUN(is_query_detection);
    RUN(response_status_query);
    RUN(response_with_limits);

    /* Unit tests: secure challenge */
    RUN(is_secure_detection);
    RUN(extract_secure_challenge);

    /* Unit tests: name sanitizer (security -- issue #47) */
    RUN(sanitize_normal_name_unchanged);
    RUN(sanitize_strips_backslash);
    RUN(sanitize_strips_leading_backslash);
    RUN(sanitize_strips_control_chars);
    RUN(sanitize_empty_src);
    RUN(sanitize_only_backslashes);
    RUN(sanitize_truncates_to_dst_size);
    RUN(sanitize_zero_dst_size_noop);
    RUN(sanitize_injection_not_in_response);
    RUN(sanitize_hostname_spoof_attempt);

    /* Unit tests: gsmsalg + validate */
    RUN(gsmsalg_produces_output);
    RUN(gsmsalg_deterministic);
    RUN(gsmsalg_different_challenges);
    RUN(gsmsalg_length_multiple_of_4);
    RUN(gsmsalg_empty_challenge);
    RUN(build_validate_response);
    RUN(build_validate_deterministic);
    RUN(player_names_covers_all_slots);

    /* Integration tests */
    RUN(server_responds_to_lan_query);
    RUN(server_responds_with_queryid);
    RUN(server_responds_to_secure_challenge);

    RUN(masterserver_txt_entries);

    /* Mock master server test */
    RUN(mock_master_full_handshake);

TEST_MAIN_END()
