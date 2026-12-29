#include "test_util.h"
#include "openbc/telemetry.h"
#include "openbc/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#endif

#define FILE_OUT "telemetry_test.jsonl"

static char g_text[4 * 1024 * 1024];

static const char *read_out(void)
{
    FILE *f = fopen(FILE_OUT, "rb");
    size_t n = 0;
    if (f) {
        n = fread(g_text, 1, sizeof(g_text) - 1, f);
        fclose(f);
    }
    g_text[n] = '\0';
    return g_text;
}

static bool start(bool personal, u32 ring)
{
    remove(FILE_OUT);
    const bc_tel_config_t c = {
        .sink = "file:" FILE_OUT, .run = "test-run", .machine = "here",
        .scene = "scene", .build = "abc", .source = "server", .key = "a key",
        .personal = personal, .ring_bytes = ring,
    };
    return bc_tel_start(&c);
}

TEST(off_until_started)
{
    int reads = 0;
    remove(FILE_OUT);
    ASSERT(!bc_tel_on);
    TEL("never", 1, TEL_N("x", ++reads));
    ASSERT_EQ_INT(reads, 0);        /* the values are not even read */
    const bc_tel_config_t nowhere = { .sink = "" };
    ASSERT(!bc_tel_start(&nowhere));
    const bc_tel_config_t wrong = { .sink = "somewhere" };
    ASSERT(!bc_tel_start(&wrong));
    ASSERT(!bc_tel_on);
}

TEST(events_are_written_as_rows)
{
    ASSERT(start(false, 0));
    bc_tel_at(7, 1.5f);
    bc_tel_cause(42, 3);
    TEL("shot.hit", 2, TEL_OTHER(4), TEL_N("damage", 12.5), TEL_S("weapon", "a \"b\"\n"));
    bc_tel_stop(3000);
    const char *t = read_out();
    ASSERT(strstr(t, "\"run\":\"test-run\"") != NULL);
    ASSERT(strstr(t, "\"server\":\"ours\"") != NULL);
    ASSERT(strstr(t, "\"event\":\"shot.hit\",\"seq\":2,\"tick\":7,\"game_time\":1.500,"
                     "\"slot\":2,\"other\":4,\"conn\":3,\"trace\":42,"
                     "\"n\":{\"damage\":12.5},\"s\":{\"weapon\":\"a \\\"b\\\"\\u000a\"}}")
           != NULL);
    ASSERT(strstr(t, "\"event\":\"telemetry.end\"") != NULL);
}

TEST(names_and_bytes_are_hidden_unless_asked_for)
{
    static const u8 bytes[] = { 'J', 'e', 'a', 'n' };
    ASSERT(start(false, 0));
    TEL("player", 1, TEL_WHO("name", "Jean-Luc"), TEL_BYTES("bytes", bytes, 4));
    LOG_INFO("net", "player %s joined", "Jean-Luc");
    bc_tel_stop(3000);
    const char *t = read_out();
    ASSERT(strstr(t, "Jean") == NULL);
    ASSERT(strstr(t, "4a65616e") == NULL);
    ASSERT(strstr(t, "\"name\":\"#") != NULL);
    ASSERT(strstr(t, "player %s joined") != NULL);

    ASSERT(start(true, 0));
    TEL("player", 1, TEL_WHO("name", "Jean-Luc"), TEL_BYTES("bytes", bytes, 4));
    LOG_INFO("net", "player %s joined", "Jean-Luc");
    bc_tel_stop(3000);
    t = read_out();
    ASSERT(strstr(t, "\"name\":\"Jean-Luc\"") != NULL);
    ASSERT(strstr(t, "\"bytes\":\"4a65616e\"") != NULL);
    ASSERT(strstr(t, "player Jean-Luc joined") != NULL);
}

/* A ring too small for what is told loses rows, never waits, and says how many. */
TEST(what_does_not_fit_is_dropped_and_counted)
{
    ASSERT(start(false, 4096));
    for (int i = 0; i < 20000; i++) TEL("flood", -1, TEL_N("i", i));
    u64 dropped = bc_tel_dropped();
    bc_tel_stop(5000);
    ASSERT(dropped > 0);
    ASSERT(strstr(read_out(), "\"event\":\"telemetry.lost\"") != NULL);
    remove(FILE_OUT);
}

/* The sender's own rows are long ones: every line must still be a whole row. */
TEST(the_heartbeat_is_a_whole_row)
{
    ASSERT(start(false, 0));
    TEL("one", -1, TEL_N("x", 1));
#ifdef _WIN32
    Sleep(5600);
#else
    usleep(5600000);
#endif
    bc_tel_stop(3000);
    const char *t = read_out(), *beat = strstr(t, "\"event\":\"telemetry.heartbeat\"");
    ASSERT(beat != NULL);
    const char *end = strchr(beat, '\n'), *last = strstr(beat, "\"seconds\":");
    ASSERT(end != NULL && last != NULL && last < end && end[-1] == '}' && end[-2] == '}');
    for (const char *line = t; *line; line = strchr(line, '\n') + 1) {
        const char *stop = strchr(line, '\n');
        ASSERT(stop != NULL && line[0] == '{' && stop[-1] == '}');
    }
    remove(FILE_OUT);
}

TEST_MAIN_BEGIN()
    bc_log_init(LOG_QUIET, NULL);
    RUN(off_until_started);
    RUN(events_are_written_as_rows);
    RUN(names_and_bytes_are_hidden_unless_asked_for);
    RUN(what_does_not_fit_is_dropped_and_counted);
    RUN(the_heartbeat_is_a_whole_row);
TEST_MAIN_END()
