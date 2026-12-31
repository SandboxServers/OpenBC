#include "test_util.h"
#include "openbc/telemetry.h"
#include "openbc/log.h"
#include "openbc/torpedo_tracker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <io.h>
#  include <windows.h>
#  define dup _dup
#  define dup2 _dup2
#  define close _close
#  define fileno _fileno
#else
#  include <unistd.h>
#endif

#define FILE_OUT "telemetry_test.jsonl"
/* The stop's limit where all is to arrive. It returns as soon as the sender is done, so
 * the length costs nothing, and on a full machine the sender may be long in coming. */
#define PATIENT  60000

static char g_text[4 * 1024 * 1024];

static void pause_ms(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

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
    bc_tel_stop(PATIENT);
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
    bc_tel_stop(PATIENT);
    const char *t = read_out();
    ASSERT(strstr(t, "Jean") == NULL);
    ASSERT(strstr(t, "4a65616e") == NULL);
    ASSERT(strstr(t, "\"name\":\"#") != NULL);
    ASSERT(strstr(t, "player %s joined") != NULL);

    ASSERT(start(true, 0));
    TEL("player", 1, TEL_WHO("name", "Jean-Luc"), TEL_BYTES("bytes", bytes, 4));
    LOG_INFO("net", "player %s joined", "Jean-Luc");
    bc_tel_stop(PATIENT);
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
    bc_tel_stop(PATIENT);
    ASSERT(dropped > 0);
    ASSERT(strstr(read_out(), "\"event\":\"telemetry.lost\"") != NULL);
    remove(FILE_OUT);
}

/* The sender's own rows are long ones: every line must still be a whole row. */
TEST(the_heartbeat_is_a_whole_row)
{
    ASSERT(start(false, 0));
    TEL("one", -1, TEL_N("x", 1));
    for (int i = 0; i < 1200 && !strstr(read_out(), "\"telemetry.heartbeat\""); i++) {
#ifdef _WIN32
        Sleep(50);
#else
        usleep(50000);
#endif
    }
    bc_tel_stop(PATIENT);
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
/* A sink that ends in .zst is written as zstd frames (RFC 8878): whole ones, smaller than
 * what they hold. The rows themselves are not unpacked here: only zstd's compressor is in
 * the tree. */
TEST(a_packed_file_is_whole_zstd_frames)
{
    const bc_tel_config_t c = { .sink = "file:telemetry_packed.jsonl.zst", .run = "r" };
    static u8 packed[256 * 1024];
    remove("telemetry_packed.jsonl.zst");
    ASSERT(bc_tel_start(&c));
    for (int i = 0; i < 2000; i++) TEL("packed", -1, TEL_N("i", i));
    bc_tel_stop(PATIENT);
    FILE *f = fopen("telemetry_packed.jsonl.zst", "rb");
    ASSERT(f != NULL);
    const size_t len = fread(packed, 1, sizeof(packed), f);
    fclose(f);
    remove("telemetry_packed.jsonl.zst");
    ASSERT(len > 0 && len < sizeof(packed));

    size_t at = 0;
    u64 held = 0;
    while (at + 6 <= len) {
        ASSERT(memcmp(packed + at, "\x28\xB5\x2F\xFD", 4) == 0);
        const u8 flags = packed[at + 4];
        const int single = flags >> 5 & 1, dict = flags & 3, size = flags >> 6;
        const int width = size == 0 ? single : 1 << size;
        at += 5u + (single ? 0u : 1u) + (dict == 3 ? 4u : (size_t)dict);
        u64 content = 0;
        for (int i = 0; i < width; i++) content |= (u64)packed[at + (size_t)i] << (8 * i);
        held += content + (width == 2 ? 256u : 0u);
        at += (size_t)width;
        for (;;) {
            ASSERT(at + 3 <= len);
            const u32 block = (u32)packed[at] | (u32)packed[at + 1] << 8 |
                              (u32)packed[at + 2] << 16;
            at += 3u + ((block >> 1 & 3) == 1 ? 1u : block >> 3);
            if (block & 1) break;
        }
        if (flags & 4) at += 4;
    }
    ASSERT_EQ_INT((int)at, (int)len);
    ASSERT(held > 3 * (u64)len);                /* it did pack */
}

/* A disk with less room than is to be left gets nothing: the program goes on. */
TEST(a_full_disk_stops_the_file)
{
    const bc_tel_config_t c = { .sink = "file:telemetry_full.jsonl", .run = "r" };
    remove("telemetry_full.jsonl");
    set_env("OPENBC_TELEMETRY_KEEP_FREE_MB", "4000000000");
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bc_tel_stop(PATIENT);
    set_env("OPENBC_TELEMETRY_KEEP_FREE_MB", "0");
    FILE *f = fopen("telemetry_full.jsonl", "rb");
    ASSERT(f != NULL);
    ASSERT_EQ_INT(fgetc(f), EOF);
    fclose(f);
    remove("telemetry_full.jsonl");
}

/* A file that has its most, counting what was there before, gets nothing more. */
TEST(a_file_grows_no_further_than_its_most)
{
    const bc_tel_config_t c = { .sink = "file:telemetry_most.jsonl", .run = "r" };
    FILE *f = fopen("telemetry_most.jsonl", "wb");
    ASSERT(f != NULL);
    static char held[1 << 20];
    memset(held, 'x', sizeof(held));
    ASSERT(fwrite(held, 1, sizeof(held), f) == sizeof(held));
    fclose(f);
    set_env("OPENBC_TELEMETRY_MAX_MB", "1");
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bc_tel_stop(PATIENT);
    f = fopen("telemetry_most.jsonl", "rb");
    ASSERT(f != NULL);
    ASSERT(fseek(f, 0, SEEK_END) == 0);
    ASSERT_EQ_INT((int)ftell(f), (int)sizeof(held));
    fclose(f);

    set_env("OPENBC_TELEMETRY_MAX_MB", "0");                  /* no limit */
    ASSERT(bc_tel_start(&c));
    TEL("two", -1, TEL_N("x", 2));
    bc_tel_stop(PATIENT);
    set_env("OPENBC_TELEMETRY_MAX_MB", "");
    f = fopen("telemetry_most.jsonl", "rb");
    ASSERT(f != NULL);
    ASSERT(fseek(f, 0, SEEK_END) == 0);
    ASSERT(ftell(f) > (long)sizeof(held));
    fclose(f);
    remove("telemetry_most.jsonl");
}

/* A store that does not answer: the rows go to the file named for that, none are lost. */
TEST(a_silent_store_fills_the_spool)
{
    const bc_tel_config_t c = { .sink = "http://127.0.0.1:9", .run = "spooled" };
    remove("telemetry_spool.jsonl.zst");
    set_env("OPENBC_TELEMETRY_SPOOL", "telemetry_spool.jsonl.zst");
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bc_tel_stop(PATIENT);
    set_env("OPENBC_TELEMETRY_SPOOL", "");
    FILE *f = fopen("telemetry_spool.jsonl.zst", "rb");
    ASSERT(f != NULL);
    ASSERT_EQ_INT(fgetc(f), 0x28);
    ASSERT_EQ_INT(fgetc(f), 0xB5);
    fclose(f);
    remove("telemetry_spool.jsonl.zst");
}

/* A store that refuses for longer than it rests between tries, while rows keep coming:
 * the ring does not fill, and every row is handed on, none dropped. On Windows a refused
 * connect holds the sender for all of its 3 s: at this rate the ring takes 7 s and more
 * to fill, which leaves 4 s for waiting for a processor. */
TEST(a_long_silent_store_loses_no_row)
{
    const bc_tel_config_t c = { .sink = "http://127.0.0.1:9", .run = "long" };
    remove("telemetry_long.jsonl.zst");
    set_env("OPENBC_TELEMETRY_SPOOL", "telemetry_long.jsonl.zst");
    ASSERT(bc_tel_start(&c));
#ifdef _WIN32
    /* The sender runs below normal, and on a full machine gets next to no processor:
     * rows are dropped then, as meant, and this would test the machine. The whole test is
     * raised a class for its length: the sender stays under the teller, over the load. */
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
#endif
    for (int i = 0; i < 1400; i++) {            /* 10,000 rows a second for 14 s and more */
        for (int j = 0; j < 100; j++) TEL("row", -1, TEL_N("i", j));
        pause_ms(10);
    }
    bc_tel_stop(PATIENT);
#ifdef _WIN32
    SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
#endif
    set_env("OPENBC_TELEMETRY_SPOOL", "");
    ASSERT_EQ_INT((int)bc_tel_dropped(), 0);
    remove("telemetry_long.jsonl.zst");
}

/* Tagged with a mod, a process tells the mod's name and the numbers: no text out of the
 * game's data, and no names or message bytes even where those were asked for. */
TEST(a_modded_process_tells_none_of_the_mods_texts)
{
    static const u8 bytes[] = { 'J', 'e' };
    bc_tel_config_t c = { .sink = "file:" FILE_OUT, .run = "test-run", .personal = true,
                          .tags = "pair=1,mod=A Mod 1.0" };
    for (int stock = 0; stock < 2; stock++) {
        if (stock) c.tags = "mod=,pair=1";          /* empty: the stock game */
        remove(FILE_OUT);
        ASSERT(bc_tel_start(&c));
        TEL("hit", 1, TEL_DATA("weapon", "Their Gun"), TEL_S("why", "ours"),
            TEL_BYTES("bytes", bytes, 2), TEL_N("damage", 7));
        bc_tel_stop(PATIENT);
        const char *t = read_out();
        ASSERT(strstr(t, "\"why\":\"ours\"") != NULL && strstr(t, "\"damage\":7") != NULL);
        ASSERT((strstr(t, "Their Gun") != NULL) == (stock == 1));
        /* as a field of its own: what stands there instead is a number with any digits */
        ASSERT((strstr(t, "\"bytes\":\"4a65\"") != NULL) == (stock == 1));
        ASSERT((strstr(t, "\"bytes\":\"#") != NULL) == (stock == 0));
        if (!stock) ASSERT(strstr(t, "\"mod\":\"A Mod 1.0\"") != NULL);
    }
    remove(FILE_OUT);
}

/* Neither more tags than a row has fields nor a full list of them loses the mod. */
TEST(a_mod_tag_is_not_cut_off)
{
    char tags[400] = "";
    for (int i = 0; i < 60; i++) {
        char tag[24];
        snprintf(tag, sizeof(tag), "key%02d=value%02d", i, i);
        bc_tel_add_tag(tags, sizeof(tags), tag);
    }
    bc_tel_add_tag(tags, sizeof(tags), "mod=Last 2.0");
    ASSERT(strncmp(tags, "mod=Last 2.0,key00=value00,", 27) == 0);
    ASSERT(strlen(tags) < sizeof(tags));
    remove(FILE_OUT);
    const bc_tel_config_t c = { .sink = "file:" FILE_OUT, .run = "test-run", .personal = true,
        .tags = "a=1,b=1,c=1,d=1,e=1,f=1,g=1,h=1,i=1,j=1,k=1,l=1,m=1,n=1,o=1,p=1,q=1,r=1,"
                "s=1,t=1,u=1,v=1,w=1,x=1,mod=Last 2.0" };
    ASSERT(bc_tel_start(&c));
    TEL("hit", 1, TEL_DATA("weapon", "Their Gun"));
    bc_tel_stop(PATIENT);
    const char *t = read_out(), *first = strstr(t, "\"mod\":\"Last 2.0\"");
    ASSERT(first != NULL && strstr(first + 1, "\"mod\":") == NULL);
    ASSERT(strstr(t, "Their Gun") == NULL);
    remove(FILE_OUT);
}

static bool holds(const char *path, const char *what)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(g_text, 1, sizeof(g_text) - 1, f);
    fclose(f);
    g_text[n] = '\0';
    return strstr(g_text, what) != NULL;
}

/* The sending thread says its own lines, to stderr: the telling thread writes nothing for
 * it, so a full pipe behind the log cannot stop the game over telemetry. */
TEST(the_sender_says_its_own_lines)
{
    const bc_tel_config_t c = { .sink = "http://127.0.0.1:9", .run = "said" };
    remove("telemetry_said.jsonl.zst");
    set_env("OPENBC_TELEMETRY_SPOOL", "telemetry_said.jsonl.zst");
    bc_log_init(LOG_WARN, "telemetry_said.log");
    fflush(stderr);
    const int was = dup(fileno(stderr));
    ASSERT(was >= 0 && freopen("telemetry_said.err", "wb", stderr) != NULL);
    ASSERT(bc_tel_start(&c));
    TEL("one", -1, TEL_N("x", 1));
    bool said = false;                          /* with nothing more told meanwhile */
    for (int i = 0; i < 3000 && !said; i++) {
        pause_ms(10);
        said = holds("telemetry_said.err", "does not answer");
    }
    TEL("two", -1, TEL_N("x", 2));
    const bool logged = holds("telemetry_said.log", "does not answer");
    bc_tel_stop(PATIENT);
    const bool summed = holds("telemetry_said.log", "rows kept in telemetry_said.jsonl.zst");
    fflush(stderr);
    dup2(was, fileno(stderr));
    close(was);
    bc_log_shutdown();
    bc_log_init(LOG_QUIET, NULL);
    set_env("OPENBC_TELEMETRY_SPOOL", "");
    ASSERT(said);
    ASSERT(!logged);
    ASSERT(summed);                             /* one line at the end, in the log */
    remove("telemetry_said.jsonl.zst");
    remove("telemetry_said.log");
    remove("telemetry_said.err");
}

/* A file from before zstd gets no frames behind it: neither could be read then. */
TEST(frames_are_not_added_to_another_format)
{
    static const u8 lz4[] = { 0x04, 0x22, 0x4D, 0x18, 1, 2, 3 };
    FILE *f = fopen("telemetry_old.jsonl.lz4", "wb");
    ASSERT(f != NULL);
    fwrite(lz4, 1, sizeof(lz4), f);
    fclose(f);
    const bc_tel_config_t c = { .sink = "file:telemetry_old.jsonl.lz4", .run = "r" };
    ASSERT(!bc_tel_start(&c));
    u8 now[32];
    f = fopen("telemetry_old.jsonl.lz4", "rb");
    ASSERT(f != NULL);
    ASSERT_EQ_INT((int)fread(now, 1, sizeof(now), f), (int)sizeof(lz4));
    fclose(f);
    remove("telemetry_old.jsonl.lz4");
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
    while (!start(false, 0) && waits++ < 6000) {
#ifdef _WIN32
        Sleep(10);
#else
        usleep(10000);
#endif
    }
    ASSERT(waits < 6000 && bc_tel_on);
    bc_tel_stop(PATIENT);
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
    bc_tel_stop(PATIENT);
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

/* A shot looks along its way in pieces, and still tells once a step where it is. */
TEST(a_shot_in_flight_tells_once_a_step)
{
    static bc_torpedo_mgr_t mgr;
    bc_projectile_def_t kind = { .damage = 10.0f, .lifetime = 10.0f };
    bc_torpedo_mgr_init(&mgr);
    ASSERT(start(false, 0));
    ASSERT(bc_torpedo_spawn(&mgr, &kind, 1, -1, (bc_vec3_t){ 0, 0, 0 }, NULL,
                            (bc_vec3_t){ 0, 0, 0 }, (bc_vec3_t){ 0, 1, 0 }, 10.0f) >= 0);
    for (int n = 0; n < 5; n++) bc_torpedo_tick(&mgr, 0.033f, NULL, NULL, NULL, NULL);
    bc_tel_stop(PATIENT);
    int rows = 0;
    for (const char *t = read_out(); (t = strstr(t, "\"event\":\"shot.state\"")) != NULL; t++) rows++;
    ASSERT_EQ_INT(rows, 5);
    remove(FILE_OUT);
}

TEST_MAIN_BEGIN()
    bc_log_init(LOG_QUIET, NULL);
    RUN(off_until_started);
    RUN(events_are_written_as_rows);
    RUN(names_and_bytes_are_hidden_unless_asked_for);
    RUN(what_does_not_fit_is_dropped_and_counted);
    RUN(the_heartbeat_is_a_whole_row);
    RUN(a_packed_file_is_whole_zstd_frames);
    RUN(a_full_disk_stops_the_file);
    RUN(a_file_grows_no_further_than_its_most);
    RUN(a_silent_store_fills_the_spool);
    RUN(a_long_silent_store_loses_no_row);
    RUN(the_sender_says_its_own_lines);
    RUN(frames_are_not_added_to_another_format);
    RUN(a_password_stays_on_this_machine);
    RUN(what_never_arrives_is_counted);
    RUN(a_shot_keeps_its_ship_and_a_trace_its_root);
    RUN(a_shot_in_flight_tells_once_a_step);
    RUN(a_modded_process_tells_none_of_the_mods_texts);
    RUN(a_mod_tag_is_not_cut_off);
TEST_MAIN_END()
