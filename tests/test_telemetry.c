#include "test_util.h"
#include "openbc/telemetry.h"
#include "openbc/log.h"
#include "shared/telemetry/lz4/lz4.h"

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

static void set_env(const char *name, const char *value)
{
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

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
    for (int i = 0; i < 600 && !strstr(read_out(), "\"telemetry.heartbeat\""); i++) {
#ifdef _WIN32
        Sleep(50);
#else
        usleep(50000);
#endif
    }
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

/* Nothing takes them: however the stop ends, every row told is counted as lost. */
/* A sink that ends in .lz4 is written as LZ4 frames; LZ4's own reader gets the rows back. */
TEST(a_packed_file_unpacks_to_the_rows)
{
    const bc_tel_config_t c = { .sink = "file:telemetry_packed.jsonl.lz4", .run = "r" };
    static u8 packed[256 * 1024];
    static char rows[1024 * 1024];
    remove("telemetry_packed.jsonl.lz4");
    ASSERT(bc_tel_start(&c));
    for (int i = 0; i < 2000; i++) TEL("packed", -1, TEL_N("i", i));
    bc_tel_stop(3000);
    FILE *f = fopen("telemetry_packed.jsonl.lz4", "rb");
    ASSERT(f != NULL);
    const size_t len = fread(packed, 1, sizeof(packed), f);
    fclose(f);
    remove("telemetry_packed.jsonl.lz4");
    ASSERT(len > 0 && len < sizeof(packed));

    size_t at = 0, got = 0;
    while (at + 7 <= len) {
        ASSERT(memcmp(packed + at, "\x04\x22\x4D\x18\x60\x70\x73", 7) == 0);
        at += 7;
        for (;;) {
            u32 n = 0;
            ASSERT(at + 4 <= len);
            for (int i = 0; i < 4; i++) n |= (u32)packed[at + (size_t)i] << (8 * i);
            at += 4;
            if (!n) break;
            const u32 size = n & 0x7FFFFFFFu;
            ASSERT(at + size <= len);
            int made = (int)size;
            if (n >> 31) memcpy(rows + got, packed + at, size);
            else made = LZ4_decompress_safe((const char *)packed + at, rows + got,
                                            (int)size, (int)(sizeof(rows) - 1 - got));
            ASSERT(made > 0);
            got += (size_t)made;
            at += size;
        }
    }
    ASSERT_EQ_INT((int)at, (int)len);
    rows[got] = '\0';
    ASSERT(got > 3 * len);                      /* it did pack */
    ASSERT(strstr(rows, "\"i\":1999") != NULL);
    ASSERT(strstr(rows, "\"event\":\"telemetry.end\"") != NULL);
}

/* A disk with less room than is to be left gets nothing: the program goes on. */
TEST(a_full_disk_stops_the_file)
{
    const bc_tel_config_t c = { .sink = "file:telemetry_full.jsonl", .run = "r" };
    remove("telemetry_full.jsonl");
    set_env("OPENBC_TELEMETRY_KEEP_FREE_MB", "4000000000");
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bc_tel_stop(3000);
    set_env("OPENBC_TELEMETRY_KEEP_FREE_MB", "0");
    FILE *f = fopen("telemetry_full.jsonl", "rb");
    ASSERT(f != NULL);
    ASSERT_EQ_INT(fgetc(f), EOF);
    fclose(f);
    remove("telemetry_full.jsonl");
}

/* A store that does not answer: the rows go to the file named for that, none are lost. */
TEST(a_silent_store_fills_the_spool)
{
    const bc_tel_config_t c = { .sink = "http://127.0.0.1:9", .run = "spooled" };
    remove("telemetry_spool.jsonl.lz4");
    set_env("OPENBC_TELEMETRY_SPOOL", "telemetry_spool.jsonl.lz4");
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bc_tel_stop(20000);
    set_env("OPENBC_TELEMETRY_SPOOL", "");
    FILE *f = fopen("telemetry_spool.jsonl.lz4", "rb");
    ASSERT(f != NULL);
    ASSERT_EQ_INT(fgetc(f), 0x04);
    ASSERT_EQ_INT(fgetc(f), 0x22);
    fclose(f);
    remove("telemetry_spool.jsonl.lz4");
}

TEST(a_password_stays_on_this_machine)
{
    const bc_tel_config_t elsewhere = { .sink = "http://192.0.2.1:9", .run = "r", .password = "p" };
    const bc_tel_config_t posing = { .sink = "http://127.example:9", .run = "r", .password = "p" };
    ASSERT(!bc_tel_start(&elsewhere));
    ASSERT(!bc_tel_start(&posing));
    ASSERT(!bc_tel_on);
}

TEST(what_never_arrives_is_counted)
{
    const bc_tel_config_t c = { .sink = "http://127.0.0.1:9", .run = "lost", .source = "server" };
    ASSERT(bc_tel_start(&c));
    for (int i = 0; i < 100; i++) TEL("flood", -1, TEL_N("i", i));
    bc_tel_stop(200);
    ASSERT(bc_tel_dropped() >= 100);
    /* A refused connection is slow on some systems: the sender may still be at it, and
     * a new start waits for it to end. */
    int waits = 0;
    while (!start(false, 0) && waits++ < 1000) {
#ifdef _WIN32
        Sleep(10);
#else
        usleep(10000);
#endif
    }
    ASSERT(waits < 1000 && bc_tel_on);
    bc_tel_stop(3000);
    remove(FILE_OUT);
}

/* A shot stays its shooter's ship after the seat has another, and a trace taken up
 * again still leads back to the event it began with. */
TEST(a_shot_keeps_its_ship_and_a_trace_its_root)
{
    ASSERT(start(false, 0));
    const u64 first = bc_tel_new_trace();
    bc_tel_cause(first, 0);
    TEL("root", -1, TEL_N("x", 1));
    bc_tel_cause(bc_tel_new_trace(), 0);
    TEL("other", -1, TEL_N("x", 2));
    bc_tel_ship(2, 10);
    const u32 fired_by = bc_tel_ship_of(2);
    bc_tel_ship(2, 11);
    bc_tel_cause(first, 0);
    bc_tel_shot(5, 2, fired_by);
    TEL("late", 2, TEL_N("x", 3));
    TEL("struck", 3, TEL_OTHER(2));       /* the shooter named as the other party */
    bc_tel_shot(0, -1, 0);
    TEL("new", 2, TEL_N("x", 4));
    bc_tel_cause(0, 0);
    bc_tel_stop(3000);
    const char *t = read_out(), *late = strstr(t, "\"event\":\"late\""),
               *now = strstr(t, "\"event\":\"new\"");
    ASSERT(late != NULL && now != NULL);
    const char *ship = strstr(late, "\"ship\":10,"), *parent = strstr(late, "\"parent\":");
    ASSERT(ship != NULL && ship < strchr(late, '\n'));
    ASSERT(parent != NULL && parent < strchr(late, '\n'));
    const char *struck = strstr(t, "\"event\":\"struck\""), *theirs;
    ASSERT(struck != NULL);
    theirs = strstr(struck, "\"ship_other\":10,");
    ASSERT(theirs != NULL && theirs < strchr(struck, '\n'));
    ship = strstr(now, "\"ship\":11,");
    ASSERT(ship != NULL && ship < strchr(now, '\n'));
    remove(FILE_OUT);
}

TEST_MAIN_BEGIN()
    bc_log_init(LOG_QUIET, NULL);
    RUN(off_until_started);
    RUN(events_are_written_as_rows);
    RUN(names_and_bytes_are_hidden_unless_asked_for);
    RUN(what_does_not_fit_is_dropped_and_counted);
    RUN(the_heartbeat_is_a_whole_row);
    RUN(a_packed_file_unpacks_to_the_rows);
    RUN(a_full_disk_stops_the_file);
    RUN(a_silent_store_fills_the_spool);
    RUN(a_password_stays_on_this_machine);
    RUN(what_never_arrives_is_counted);
    RUN(a_shot_keeps_its_ship_and_a_trace_its_root);
TEST_MAIN_END()
