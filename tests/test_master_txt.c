/* ports: any free */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/master.h"

#ifdef _WIN32
#  include <winsock2.h>
#else
#  include <arpa/inet.h>
#  include <netinet/in.h>
#endif

#include <stdio.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * masterserver.txt parser tests (#201)
 *
 * bc_master_parse_txt() reads a masterserver.txt-style file (one "host:port"
 * per line, '#' comments, blank lines skipped) into a caller buffer. These
 * tests exercise the parser purely from disk -- no DNS, no sockets.
 * ---------------------------------------------------------------------- */

/* Write text to a temp file; returns the path (static buffer). */
static const char *write_temp(const char *content)
{
    static char path[] = "obc_master_txt_test.tmp";
    FILE *f = fopen(path, "wb");
    if (!f) return NULL;
    fwrite(content, 1, strlen(content), f);
    fclose(f);
    return path;
}

static void remove_temp(const char *path)
{
    if (path) remove(path);
}

TEST(parse_simple_two_entries)
{
    const char *path = write_temp(
        "masterserver.example.com:27900\n"
        "backup.example.com:27900\n");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT_EQ_INT(n, 2);
    ASSERT(strcmp(out[0], "masterserver.example.com:27900") == 0);
    ASSERT(strcmp(out[1], "backup.example.com:27900") == 0);
}

TEST(comments_and_blanks_skipped)
{
    const char *path = write_temp(
        "# this is a comment\n"
        "\n"
        "   \t  \n"
        "  # indented comment\n"
        "master.example.com:27900\n"
        "\n"
        "# trailing comment\n");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT_EQ_INT(n, 1);
    ASSERT(strcmp(out[0], "master.example.com:27900") == 0);
}

TEST(whitespace_and_crlf_trimmed)
{
    /* CRLF line endings + surrounding whitespace must be trimmed. */
    const char *path = write_temp(
        "   master.example.com:27900   \r\n"
        "\tbackup.example.com:28900\t\r\n");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT_EQ_INT(n, 2);
    ASSERT(strcmp(out[0], "master.example.com:27900") == 0);
    ASSERT(strcmp(out[1], "backup.example.com:28900") == 0);
}

TEST(inline_trailing_comment_stripped)
{
    const char *path = write_temp(
        "master.example.com:27900  # primary master\n");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT_EQ_INT(n, 1);
    ASSERT(strcmp(out[0], "master.example.com:27900") == 0);
}

TEST(first_line_wins_ordering)
{
    /* Older "first non-comment line wins" consumers read out[0]. */
    const char *path = write_temp(
        "# header\n"
        "primary.example.com:27900\n"
        "secondary.example.com:27900\n");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT(n >= 1);
    ASSERT(strcmp(out[0], "primary.example.com:27900") == 0);
}

TEST(missing_file_returns_negative)
{
    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt("this_file_does_not_exist_obc.tmp",
                                out, BC_MASTERSERVER_TXT_MAX);
    ASSERT(n < 0);
}

TEST(respects_max_out_cap)
{
    const char *path = write_temp(
        "a.example.com:27900\n"
        "b.example.com:27900\n"
        "c.example.com:27900\n");
    ASSERT(path != NULL);

    char out[2][128];
    int n = bc_master_parse_txt(path, out, 2);
    remove_temp(path);

    ASSERT_EQ_INT(n, 2);
    ASSERT(strcmp(out[0], "a.example.com:27900") == 0);
    ASSERT(strcmp(out[1], "b.example.com:27900") == 0);
}

TEST(empty_file_returns_zero)
{
    const char *path = write_temp("");
    ASSERT(path != NULL);

    char out[BC_MASTERSERVER_TXT_MAX][128];
    int n = bc_master_parse_txt(path, out, BC_MASTERSERVER_TXT_MAX);
    remove_temp(path);

    ASSERT_EQ_INT(n, 0);
}

/* -------------------------------------------------------------------------
 * How often a master hears from us. The master is a socket on this machine
 * and the clock is made up, so nothing leaves the computer.
 * ---------------------------------------------------------------------- */

static bc_socket_t g_us, g_master;
static bc_addr_t g_master_at;
static char g_last[256];

static bool open_pair(bc_master_list_t *ml)
{
    u32 local = htonl(INADDR_LOOPBACK);
    u16 port = 0;
    if (!bc_net_init() || !bc_socket_open_at(&g_us, local, 0)) return false;
    for (u16 p = 39100; p < 39200 && !port; p++)
        if (bc_socket_open_at(&g_master, local, p)) port = p;
    if (!port) return false;

    memset(ml, 0, sizeof(*ml));
    ml->count = 1;
    ml->game_port = 22101;
    ml->entries[0].enabled = true;
    ml->entries[0].addr.ip = local;
    ml->entries[0].addr.port = htons(port);
    g_master_at = ml->entries[0].addr;
    ml->entries[0].last_beat = 1000;   /* the one sent at start */
    return true;
}

/* What the master got up to now. On macOS a datagram is not there yet when the send
 * returns, so one of our own goes after the others: when it is there, they all are. */
static int heard(void)
{
    static const u8 MARK[] = "mark";
    u8 buf[256];
    bc_addr_t from;
    int n = 0;
    if (bc_socket_send(&g_us, &g_master_at, MARK, (int)sizeof(MARK)) <= 0) return -1;
    for (u32 start = bc_ms_now(); bc_ms_now() - start < 2000; ) {
        int len = bc_socket_recv(&g_master, &from, buf, (int)sizeof(buf) - 1);
        if (len <= 0) continue;
        if (len == (int)sizeof(MARK) && memcmp(buf, MARK, sizeof(MARK)) == 0) return n;
        memcpy(g_last, buf, (size_t)len);
        g_last[len] = '\0';
        n++;
    }
    return -1;
}

/* Seconds from..to, one tick a second */
static int heard_between(bc_master_list_t *ml, u32 from, u32 to)
{
    int n = 0;
    for (u32 s = from; s <= to; s++) {
        bc_master_tick(ml, &g_us, 1000 + s * 1000);
        n += heard();
    }
    return n;
}

TEST(answering_master_hears_every_five_minutes)
{
    bc_master_list_t ml;
    ASSERT(open_pair(&ml));
    ml.entries[0].verified = true;
    ASSERT_EQ_INT(heard_between(&ml, 1, 300), 0);
    ASSERT_EQ_INT(heard_between(&ml, 301, 301), 1);
    ASSERT(strcmp(g_last, "\\heartbeat\\22101\\gamename\\bcommander") == 0);
    ASSERT_EQ_INT(heard_between(&ml, 302, 3600), 10);
    bc_socket_close(&g_us);
    bc_socket_close(&g_master);
}

TEST(silent_master_is_retried_ten_times)
{
    bc_master_list_t ml;
    ASSERT(open_pair(&ml));
    ASSERT_EQ_INT(heard_between(&ml, 1, 30), 0);
    ASSERT_EQ_INT(heard_between(&ml, 31, 310), 10);
    ASSERT_EQ_INT(heard_between(&ml, 311, 610), 0);
    ASSERT_EQ_INT(heard_between(&ml, 611, 611), 1);
    bc_socket_close(&g_us);
    bc_socket_close(&g_master);
}

TEST(retries_stop_when_the_master_answers)
{
    bc_master_list_t ml;
    ASSERT(open_pair(&ml));
    ASSERT_EQ_INT(heard_between(&ml, 1, 62), 2);
    bc_master_record_status_check(&ml, &ml.entries[0].addr);
    ASSERT_EQ_INT(heard_between(&ml, 63, 362), 0);
    ASSERT_EQ_INT(heard_between(&ml, 363, 363), 1);
    bc_socket_close(&g_us);
    bc_socket_close(&g_master);
}

TEST(any_query_ends_the_early_repeats)
{
    bc_master_list_t ml;
    ASSERT(open_pair(&ml));
    ASSERT_EQ_INT(heard_between(&ml, 1, 62), 2);
    bc_master_note_query(&ml);                  /* a player's browser, not the master */
    ASSERT_EQ_INT(heard_between(&ml, 63, 362), 0);
    ASSERT_EQ_INT(heard_between(&ml, 363, 363), 1);
    bc_socket_close(&g_us);
    bc_socket_close(&g_master);
}

TEST(closing_is_told_once)
{
    bc_master_list_t ml;
    ASSERT(open_pair(&ml));
    bc_master_shutdown(&ml, &g_us);
    ASSERT_EQ_INT(heard(), 1);
    ASSERT(strcmp(g_last,
        "\\heartbeat\\22101\\gamename\\bcommander\\statechanged\\1") == 0);
    bc_master_shutdown(&ml, &g_us);
    ASSERT_EQ_INT(heard_between(&ml, 1, 900), 0);
    bc_socket_close(&g_us);
    bc_socket_close(&g_master);
}

TEST_MAIN_BEGIN()
    RUN(parse_simple_two_entries);
    RUN(comments_and_blanks_skipped);
    RUN(whitespace_and_crlf_trimmed);
    RUN(inline_trailing_comment_stripped);
    RUN(first_line_wins_ordering);
    RUN(missing_file_returns_negative);
    RUN(respects_max_out_cap);
    RUN(empty_file_returns_zero);
    RUN(answering_master_hears_every_five_minutes);
    RUN(silent_master_is_retried_ten_times);
    RUN(retries_stop_when_the_master_answers);
    RUN(any_query_ends_the_early_repeats);
    RUN(closing_is_told_once);
TEST_MAIN_END()
