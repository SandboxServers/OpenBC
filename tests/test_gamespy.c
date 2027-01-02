/* ports: 29741-29742 29830 */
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
#include "../src/server/server_rotation.h"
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

/* Every datagram of an answer, each NUL-terminated. */
typedef struct {
    int  n, len[8];
    char data[8][1600];
} gs_got_t;

static void gs_keep(void *ctx, const u8 *data, int len)
{
    gs_got_t *got = ctx;
    if (got->n >= 8 || len >= (int)sizeof(got->data[0])) return;
    memcpy(got->data[got->n], data, (size_t)len);
    got->data[got->n][len] = '\0';
    got->len[got->n++] = len;
}

static int gs_ask(const bc_server_info_t *info, const char *query, gs_got_t *got)
{
    memset(got, 0, sizeof(*got));
    return bc_gamespy_answer(info, (const u8 *)query, (int)strlen(query), gs_keep, got);
}

/* Is the first datagram this, the number of the query left out? */
static bool gs_is(const gs_got_t *got, int which, const char *expected)
{
    const char *qid = strstr(got->data[which], "\\queryid\\");
    return qid != NULL && (size_t)(qid - got->data[which]) == strlen(expected) &&
           memcmp(got->data[which], expected, strlen(expected)) == 0;
}

/* ======================================================================
 * Unit tests: bc_gamespy_answer (stock BC QR1 format)
 * ====================================================================== */

#define GS_BASIC "\\gamename\\bcommander\\gamever\\60\\location\\1"
#define GS_RULES "\\timelimit\\15\\fraglimit\\25\\system\\DeepSpace9\\password\\0"
#define GS_INFO "\\hostname\\Test\\missionscript\\Multi1\\mapname\\DM" \
                "\\numplayers\\1\\maxplayers\\8\\gamemode\\openplaying" \
                "\\gametype\\Deathmatch"

static void gs_full(bc_server_info_t *info)
{
    gs_test_info(info, "Test", "DM", 1, 8);
    info->timelimit = 15;
    info->fraglimit = 25;
    info->player_count = 1;
    snprintf(info->player_names[0], sizeof(info->player_names[0]), "Alpha");
}

TEST(list_sites_are_told_the_mode_in_words_and_the_map_by_name)
{
    static const char *const modes[][2] = {
        { "DM", "Deathmatch" }, { "TDM", "Team Deathmatch" },
        { "UVN", "UFP vs Non-UFP" }, { "DEF", "Defend the Starbase" },
        { "CTF", "CTF" },                          /* a mod's: as it calls itself */
    };
    static const char *const asked[] = { "\\info\\", "\\status\\" };
    bc_server_info_t info;
    gs_got_t got;
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++)
        for (size_t q = 0; q < 2; q++) {
            char want[96];
            gs_test_info(&info, "Test", modes[i][0], 1, 8);
            snprintf(info.maptitle, sizeof(info.maptitle), "Aster\\oids");
            ASSERT(gs_ask(&info, asked[q], &got) == 1);
            snprintf(want, sizeof(want), "\\gametype\\%s\\maptitle\\Asteroids\\",
                     modes[i][1]);
            ASSERT(strstr(got.data[0], want) != NULL);
            /* What the original's list shows as the type stays */
            snprintf(want, sizeof(want), "\\mapname\\%s\\", modes[i][0]);
            ASSERT(strstr(got.data[0], want) != NULL);
        }
    ASSERT(gs_ask(&info, "\\basic\\", &got) == 1);
    ASSERT(strstr(got.data[0], "gametype") == NULL && strstr(got.data[0], "maptitle") == NULL);
}

TEST(answer_holds_only_what_was_asked)
{
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);

    ASSERT(gs_ask(&info, "\\basic\\", &got) == 1);
    ASSERT(gs_is(&got, 0, GS_BASIC "\\final\\"));
    ASSERT(gs_ask(&info, "\\info\\", &got) == 1);
    ASSERT(gs_is(&got, 0, GS_INFO "\\final\\"));
    ASSERT(gs_ask(&info, "\\rules\\", &got) == 1);
    ASSERT(gs_is(&got, 0, GS_RULES "\\final\\"));
    ASSERT(gs_ask(&info, "\\players\\", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\player_0\\Alpha\\final\\"));
    ASSERT(gs_ask(&info, "\\status\\", &got) == 1);
    ASSERT(gs_is(&got, 0, GS_BASIC GS_INFO GS_RULES "\\player_0\\Alpha\\final\\"));
}

TEST(a_player_name_cannot_forge_reply_fields)
{
    /* The players reply is built from the names players choose. A backslash in a
     * name would split the QR1 framing and let a player forge a key; gs_players must
     * sanitize the name before it goes on the wire. */
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);
    snprintf(info.player_names[0], sizeof(info.player_names[0]),
             "Eve\\numplayers\\99");

    ASSERT(gs_ask(&info, "\\players\\", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\player_0\\Evenumplayers99\\final\\"));
    /* the forged key must not appear as a key of its own */
    ASSERT(!gs_has_key(got.data[0], got.len[0], "numplayers"));
}

TEST(an_ordinary_name_reaches_the_reply_byte_for_byte)
{
    /* Accents (UTF-8, bytes >= 0x80) and caret colour codes are left untouched: only
     * the delimiter and control bytes are stripped. */
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);
    snprintf(info.player_names[0], sizeof(info.player_names[0]),
             "^3J\xC3\xB6rg^7");          /* "Jörg" with colour codes */

    ASSERT(gs_ask(&info, "\\players\\", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\player_0\\^3J\xC3\xB6rg^7\\final\\"));
}

TEST(rate_limit_allows_a_normal_source_then_caps_a_flood)
{
    bc_gamespy_rate_t r;
    memset(&r, 0, sizeof(r));
    u32 ip = htonl(0x0A000001), now = 100000;

    int allowed = 0;
    for (int i = 0; i < BC_GAMESPY_RATE_PER_IP + 5; i++)
        if (bc_gamespy_rate_allow(&r, ip, now)) allowed++;
    ASSERT(allowed == BC_GAMESPY_RATE_PER_IP);          /* capped within the window */

    /* the next window answers again */
    ASSERT(bc_gamespy_rate_allow(&r, ip, now + BC_GAMESPY_RATE_WINDOW_MS));
}

TEST(rate_limit_keeps_sources_independent)
{
    bc_gamespy_rate_t r;
    memset(&r, 0, sizeof(r));
    u32 now = 100000;
    u32 a = htonl(0x0A000001), b = htonl(0x0A000002);

    /* exhaust a; b (a different slot) is untouched and still answered */
    for (int i = 0; i < BC_GAMESPY_RATE_PER_IP; i++) bc_gamespy_rate_allow(&r, a, now);
    ASSERT(!bc_gamespy_rate_allow(&r, a, now));
    ASSERT(bc_gamespy_rate_allow(&r, b, now));
}

TEST(rate_limit_has_a_global_ceiling)
{
    bc_gamespy_rate_t r;
    memset(&r, 0, sizeof(r));
    u32 now = 100000;

    /* many distinct sources, one query each: the global ceiling stops the flood even
     * though no single source is over its own limit */
    int allowed = 0;
    for (int i = 0; i < BC_GAMESPY_RATE_GLOBAL + 100; i++)
        if (bc_gamespy_rate_allow(&r, htonl(0x30000000u + (u32)i), now)) allowed++;
    ASSERT(allowed == BC_GAMESPY_RATE_GLOBAL);
}

/* The health check asks from the machine itself: a flood from outside must not starve
 * it, and it must not eat into what outsiders get. */
TEST(loopback_is_answered_and_not_counted)
{
    static bc_gamespy_rate_t r;
    memset(&r, 0, sizeof(r));
    const u32 now = 5000, self = htonl(0x7F000001), other_self = htonl(0x7F151617);
    for (int i = 0; i < BC_GAMESPY_RATE_GLOBAL * 2; i++)
        ASSERT(bc_gamespy_rate_allow(&r, self, now));
    ASSERT(bc_gamespy_rate_allow(&r, other_self, now));
    int allowed = 0;
    for (int i = 0; i < BC_GAMESPY_RATE_GLOBAL + 100; i++) {
        if (bc_gamespy_rate_allow(&r, htonl(0x30000000u + (u32)i), now)) allowed++;
        ASSERT(bc_gamespy_rate_allow(&r, self, now));
    }
    ASSERT(allowed == BC_GAMESPY_RATE_GLOBAL);      /* no more goes outside than before */
    ASSERT(!bc_gamespy_rate_allow(&r, htonl(0x40000001), now));
}

TEST(answer_order_is_the_servers_not_the_querys)
{
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);

    gs_ask(&info, "\\rules\\\\basic\\", &got);
    ASSERT(gs_is(&got, 0, GS_BASIC GS_RULES "\\final\\"));
    gs_ask(&info, "\\echo\\hello there\\basic\\", &got);
    ASSERT(gs_is(&got, 0, GS_BASIC "\\echo\\hello there\\final\\"));
}

TEST(unknown_and_unclosed_keys_get_only_final)
{
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);

    ASSERT(gs_ask(&info, "\\nonsense\\", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\final\\"));
    ASSERT(gs_ask(&info, "\\status", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\final\\"));
}

TEST(query_number_rises_and_parts_count_from_one)
{
    bc_server_info_t info;
    gs_got_t got;
    unsigned first = 0, second = 0, part = 0;
    gs_full(&info);

    gs_ask(&info, "\\basic\\\\queryid\\42.1", &got);
    ASSERT(sscanf(strstr(got.data[0], "\\queryid\\") + 9, "%u.%u", &first, &part) == 2);
    ASSERT(part == 1);
    ASSERT(gs_ask(&info, "\\packets\\", &got) == 4);
    ASSERT(gs_is(&got, 0, GS_BASIC));
    ASSERT(gs_is(&got, 1, GS_INFO));
    ASSERT(gs_is(&got, 2, GS_RULES));
    ASSERT(gs_is(&got, 3, "\\player_0\\Alpha\\final\\"));
    for (unsigned i = 0; i < 4; i++) {
        ASSERT(sscanf(strstr(got.data[i], "\\queryid\\") + 9, "%u.%u", &second, &part) == 2);
        ASSERT(second == first + 1 && part == i + 1);
    }
}

TEST(a_long_answer_is_split_before_1350)
{
    bc_server_info_t info;
    gs_got_t got;
    char query[1300];
    int n;
    gs_full(&info);

    n = snprintf(query, sizeof(query), "\\status\\\\echo\\");
    memset(query + n, 'x', 1200);
    query[n + 1200] = '\0';
    ASSERT(gs_ask(&info, query, &got) == 2);
    ASSERT(got.len[0] < 1400 && got.len[1] < 1400);
    ASSERT(strstr(got.data[0], "\\final\\") == NULL);
    ASSERT(strstr(got.data[1], "\\final\\") != NULL);
}

TEST(missions_are_named_as_by_their_scripts)
{
    ASSERT(strcmp(bc_gamespy_mission_name("Multiplayer.Episode.Mission1.Mission1", false), "DM") == 0);
    ASSERT(strcmp(bc_gamespy_mission_name("Multiplayer.Episode.Mission2.Mission2", true), "TDM") == 0);
    ASSERT(strcmp(bc_gamespy_mission_name("Multiplayer.Episode.Mission3.Mission3", true), "UVN") == 0);
    ASSERT(strcmp(bc_gamespy_mission_name("Multiplayer.Episode.Mission5.Mission5", true), "DEF") == 0);
    ASSERT(strcmp(bc_gamespy_mission_name("Mods.Race", true), "TDM") == 0);
    ASSERT(strcmp(bc_gamespy_mission_name("Race", false), "DM") == 0);
}

TEST(a_password_marks_the_name)
{
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);
    info.password = true;

    gs_ask(&info, "\\info\\", &got);
    ASSERT(strstr(got.data[0], "\\hostname\\*Test\\") != NULL);
    gs_ask(&info, "\\rules\\", &got);
    ASSERT(strstr(got.data[0], "\\password\\1") != NULL);
}

TEST(is_query_detection)
{
    const u8 query[] = "\\basic\\";
    ASSERT(bc_gamespy_is_query(query, sizeof(query) - 1));

    const u8 game_pkt[] = { 0xFF, 0x01, 0x04, 0x02 };
    ASSERT(!bc_gamespy_is_query(game_pkt, sizeof(game_pkt)));

    ASSERT(!bc_gamespy_is_query(NULL, 0));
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

TEST(secure_is_answered_with_the_validation_alone)
{
    bc_server_info_t info;
    gs_got_t got;
    gs_full(&info);

    /* As the stock server answered "ABCDEF" */
    ASSERT(gs_ask(&info, "\\secure\\ABCDEF", &got) == 1);
    ASSERT(gs_is(&got, 0, "\\validate\\zfmiAycI\\final\\"));
    gs_ask(&info, "\\basic\\\\secure\\ABCDEF", &got);
    ASSERT(gs_is(&got, 0, GS_BASIC "\\validate\\zfmiAycI\\final\\"));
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

    gs_got_t got;
    ASSERT(gs_ask(&info, "\\players\\", &got) == 1);
    const char *buf = got.data[0];
    int len = got.len[0];

    /* Every player entry must appear in the response */
    ASSERT(gs_has_value(buf, len, "player_0", "Dedicated Server"));
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        char key[16], val[16];
        snprintf(key, sizeof(key), "player_%d", i);
        snprintf(val, sizeof(val), "Player%d", i);
        ASSERT(gs_has_value(buf, len, key, val));
    }
}

/* ======================================================================
 * Integration tests: server responds to GameSpy queries
 * ====================================================================== */

#define GS_PORT      29830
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

TEST(server_numbers_its_answers)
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
            ASSERT(gs_has_key((char *)resp, got, "queryid"));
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

            ASSERT(!gs_has_key((char *)resp, got, "gamename"));  /* validation alone */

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
                                      u16 master_port, const char *manifest,
                                      const char *const *more)  /* NULL, or up to 10 */
{
    bc_test_take_children_with_us();
    memset(srv, 0, sizeof(*srv));
    srv->port = game_port;

#ifdef _WIN32
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "build\\openbc-server.exe --manifest %s -v --log-file server_test.log "
             "--master 127.0.0.1:%u --bind 127.0.0.1 --no-lan -p %u",
             manifest, master_port, game_port);
    for (int i = 0; more && more[i]; i++) {
        size_t used = strlen(cmd);
        snprintf(cmd + used, sizeof(cmd) - used, " %s", more[i]);
    }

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
        const char *args[24] = { "build/openbc-server", "--manifest", manifest, "-v",
                                 "--log-file", "server_test.log", "--master", arg_master,
                                 "--bind", "127.0.0.1", "--no-lan", "-p", arg_port };
        for (int i = 0, n = 13; more && more[i] && i < 10; i++)
            args[n++] = more[i];
        execv(args[0], (char *const *)args);
        _exit(1);
    }

    bc_test_watch_child(pid);
    srv->pid = pid;
    srv->running = true;
    test_server_registry_add(srv->pid);
#endif
    return true;
}

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; goto cleanup; \
    } \
} while(0)

/* Mission, system, collision and master given both ways: the command line's hold, in
 * what a browser is told, what the server records of itself, and who it tells of
 * itself. Both masters are sockets of this test. */
TEST(the_command_line_beats_the_file_for_map_collision_and_master)
{
    static const char *const more[] = {
        "--config", "test_both_ways.toml", "-m", "Multiplayer.Episode.Mission2.Mission2",
        "--system", "3", "--no-collision", "--telemetry", "file:test_both_ways.jsonl", NULL
    };
    bc_socket_t of_line, of_file, asker;
    bc_test_server_t srv;
    bool line_ok = false, file_ok = false, asker_ok = false, srv_ok = false;
    char status[1500] = { 0 }, record[4096] = { 0 };
    u8 buf[2048];
    bc_addr_t from;
    int fail = 0, to_line = 0, to_file = 0;

    FILE *f = fopen("test_both_ways.toml", "w");
    ASSERT(f != NULL);
    fprintf(f, "[game]\nmap = \"Multiplayer.Episode.Mission1.Mission1\"\nsystem = 5\n"
               "collision_damage = true\n[gamespy]\nmaster = [\"127.0.0.1:%u\"]\n",
            MOCK_MASTER_PORT + 2);
    fclose(f);
    remove("test_both_ways.jsonl");

    CHECK(bc_net_init());
    CHECK(bc_socket_open_at(&of_line, htonl(0x7F000001), MOCK_MASTER_PORT));
    line_ok = true;
    CHECK(bc_socket_open_at(&of_file, htonl(0x7F000001), MOCK_MASTER_PORT + 2));
    file_ok = true;
    CHECK(bc_socket_open(&asker, 0));
    asker_ok = true;
    CHECK(start_server_with_master(&srv, MOCK_GAME_PORT, MOCK_MASTER_PORT,
                                   MANIFEST_PATH, more));
    srv_ok = true;

    {
        const bc_addr_t at = { htonl(0x7F000001), htons(MOCK_GAME_PORT) };
        const u8 query[] = "\\status\\";
        for (int i = 0; i < 50 && (!status[0] || !to_line); i++) {
            bc_socket_send(&asker, &at, query, sizeof(query) - 1);
            Sleep(100);
            const int got = bc_socket_recv(&asker, &from, buf, sizeof(buf));
            if (got > 0 && got < (int)sizeof(status)) memcpy(status, buf, (size_t)got);
            while (bc_socket_recv(&of_line, &from, buf, sizeof(buf)) > 0) to_line++;
            while (bc_socket_recv(&of_file, &from, buf, sizeof(buf)) > 0) to_file++;
        }
    }
    CHECK(strstr(status, "\\missionscript\\Multiplayer.Episode.Mission2.Mission2\\"));
    CHECK(strstr(status, "\\system\\Multi3\\"));
    CHECK(to_line > 0);
    CHECK(to_file == 0);

    /* The record is written as the server goes: give it a few seconds. */
    bool off = false;
    for (int i = 0; i < 50 && !off; i++) {
        Sleep(100);
        FILE *r = fopen("test_both_ways.jsonl", "rb");
        if (!r) continue;
        while (!off && fgets(record, sizeof(record), r))
            off = strstr(record, "\"server.start\"") && strstr(record, "\"collision\":0");
        fclose(r);
    }
    CHECK(off);

cleanup:
    if (srv_ok) test_server_stop(&srv);
    if (asker_ok) bc_socket_close(&asker);
    if (file_ok) bc_socket_close(&of_file);
    if (line_ok) bc_socket_close(&of_line);
    remove("test_both_ways.toml");
    remove("test_both_ways.jsonl");
    bc_net_shutdown();
    ASSERT(fail == 0);
}

TEST(mock_master_full_handshake)
{
    bc_socket_t master;
    bc_test_server_t srv;
    bool net_ok = false, sock_ok = false, srv_ok = false;
    int fail = 0;

    CHECK(bc_net_init());
    net_ok = true;

    /* Step 1: Open mock master socket */
    CHECK(bc_socket_open_at(&master, htonl(0x7F000001), MOCK_MASTER_PORT));
    sock_ok = true;

    /* Step 2: Start server with our mock master */
    CHECK(start_server_with_master(&srv, MOCK_GAME_PORT, MOCK_MASTER_PORT,
                                     MANIFEST_PATH, NULL));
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
                    CHECK(!gs_has_key((char *)recv_buf, got, "gamename"));  /* validation alone */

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

    gs_got_t got;
    ASSERT(gs_ask(&info, "\\status\\", &got) == 1);
    const char *buf = got.data[0];
    int len = got.len[0];

    /* The real numplayers must still be "1", not "99". */
    ASSERT(gs_has_value(buf, len, "numplayers", "1"));

    /* The sanitized player name "Evenumplayers99" must appear once. */
    int vlen = 0;
    const char *player_val = gs_find_value(buf, len, "player_1", &vlen);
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

    gs_got_t got;
    ASSERT(gs_ask(&info, "\\status\\", &got) == 1);
    const char *buf = got.data[0];
    int len = got.len[0];

    /* The legitimate hostname must be "RealHost", not "FakeHost". */
    ASSERT(gs_has_value(buf, len, "hostname", "RealHost"));
}

/* ======================================================================
 * Test runner
 * ====================================================================== */

/* A master whose challenge gets no validation reply has not registered us. */
TEST(an_unanswered_challenge_leaves_the_master_unverified)
{
    static bc_master_list_t ml;
    bc_addr_t from = { 0 };
    char query[100] = "\\secure\\";
    memset(query + 8, 'a', BC_GAMESPY_CHALLENGE_MAX);
    from.ip = 1;
    memset(&ml, 0, sizeof(ml));
    ml.count = 1;
    ml.entries[0].enabled = true;
    ml.entries[0].addr = from;
    snprintf(ml.entries[0].hostname, sizeof(ml.entries[0].hostname), "master");

    bool answered = bc_gamespy_validates((const u8 *)query, (int)strlen(query));
    ASSERT(!answered);
    ASSERT(bc_master_mark_verified(&ml, &from, answered) == NULL);
    ASSERT(!ml.entries[0].verified);

    answered = bc_gamespy_validates((const u8 *)"\\secure\\abcdef", 14);
    ASSERT(answered);
    ASSERT(bc_master_mark_verified(&ml, &from, answered) != NULL);
    ASSERT(ml.entries[0].verified);
}

/* The original names the system; ours knows maps 8 and 9 by the region ships are in. */
TEST(list_is_told_the_system_not_the_region)
{
    ASSERT(strcmp(bc_rotation_listed_system("Albirea3", "Albirea"), "Albirea") == 0);
    ASSERT(strcmp(bc_rotation_listed_system("Poseidon2", "Poseidon"), "Poseidon") == 0);
    ASSERT(strcmp(bc_rotation_listed_system("Multi1", "Asteroids"), "Multi1") == 0);
    ASSERT(strcmp(bc_rotation_listed_system("ModPlace", "ModPlace"), "ModPlace") == 0);
}

TEST_MAIN_BEGIN()
    RUN(an_unanswered_challenge_leaves_the_master_unverified);

    /* Unit tests: response building */
    RUN(list_sites_are_told_the_mode_in_words_and_the_map_by_name);
    RUN(answer_holds_only_what_was_asked);
    RUN(a_player_name_cannot_forge_reply_fields);
    RUN(an_ordinary_name_reaches_the_reply_byte_for_byte);
    RUN(rate_limit_allows_a_normal_source_then_caps_a_flood);
    RUN(rate_limit_keeps_sources_independent);
    RUN(rate_limit_has_a_global_ceiling);
    RUN(loopback_is_answered_and_not_counted);
    RUN(answer_order_is_the_servers_not_the_querys);
    RUN(unknown_and_unclosed_keys_get_only_final);
    RUN(query_number_rises_and_parts_count_from_one);
    RUN(a_long_answer_is_split_before_1350);
    RUN(secure_is_answered_with_the_validation_alone);
    RUN(is_query_detection);
    RUN(a_password_marks_the_name);
    RUN(missions_are_named_as_by_their_scripts);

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
    RUN(player_names_covers_all_slots);
    RUN(list_is_told_the_system_not_the_region);

    /* Integration tests */
    RUN(server_responds_to_lan_query);
    RUN(server_numbers_its_answers);
    RUN(server_responds_to_secure_challenge);

    /* Mock master server test */
    RUN(mock_master_full_handshake);
    RUN(the_command_line_beats_the_file_for_map_collision_and_master);

TEST_MAIN_END()
