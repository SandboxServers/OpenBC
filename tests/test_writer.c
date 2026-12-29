/* Writing never holds up the game: a writer that hangs for a second, ticks that go on. */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/writer.h"
#include "openbc/track.h"
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
static void nap(unsigned ms) { Sleep(ms); }
#else
#  include <time.h>
static void nap(unsigned ms)
{
    struct timespec ts = { ms / 1000u, (long)(ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
}
#endif

typedef struct {
    unsigned hang_ms;           /* taken by the first write */
    char     got[1 << 16];
    size_t   len;
} sink_t;

static void slow_out(void *ctx, const char *data, size_t len)
{
    sink_t *s = ctx;
    if (s->hang_ms) { nap(s->hang_ms); s->hang_ms = 0; }
    if (s->len + len < sizeof(s->got)) {
        memcpy(s->got + s->len, data, len);
        s->len += len;
    }
}

TEST(a_writer_that_hangs_holds_up_no_tick)
{
    static sink_t sink;
    sink.hang_ms = 1000;
    bc_writer_t *w = bc_writer_start(slow_out, &sink, 1 << 16);
    ASSERT(w != NULL);
    u64 longest = 0, began = bc_us_now();
    int lines = 0;
    for (int tick = 0; tick < 30; tick++) {
        u64 t = bc_us_now();
        for (int i = 0; i < 10; i++, lines++) {
            char line[32];
            int n = snprintf(line, sizeof(line), "line %d\n", lines);
            ASSERT(bc_writer_put(w, line, (size_t)n));
        }
        u64 took = bc_us_now() - t;
        if (took > longest) longest = took;
        nap(10);
    }
    ASSERT(longest < 200000);                   /* the hang is a second */
    ASSERT(bc_us_now() - began < 950000);       /* and all ticks fit inside it */
    ASSERT(bc_writer_dropped(w) == 0);
    ASSERT(bc_writer_stop(w, 5000));            /* a clean stop writes everything */

    char *at = sink.got;
    sink.got[sink.len] = '\0';
    for (int i = 0; i < lines; i++) {
        char want[32];
        int n = snprintf(want, sizeof(want), "line %d\n", i);
        ASSERT(strncmp(at, want, (size_t)n) == 0);
        at += n;
    }
    ASSERT(*at == '\0');
}

TEST(a_full_queue_drops_whole_lines_and_counts_them)
{
    static sink_t sink;
    sink.hang_ms = 300;
    bc_writer_t *w = bc_writer_start(slow_out, &sink, 25);
    ASSERT(w != NULL);
    int taken = 0;
    for (int i = 0; i < 10; i++) taken += bc_writer_put(w, "123456789\n", 10);
    ASSERT(taken == 2);
    ASSERT(bc_writer_dropped(w) == 8);
    ASSERT(bc_writer_stop(w, 5000));
    ASSERT(sink.len == 20 && memcmp(sink.got, "123456789\n123456789\n", 20) == 0);
}

TEST(a_writer_that_never_comes_back_is_given_up)
{
    static sink_t sink;                         /* stays in the thread's use */
    sink.hang_ms = 1500;
    bc_writer_t *w = bc_writer_start(slow_out, &sink, 64);
    ASSERT(w != NULL);
    ASSERT(bc_writer_put(w, "x\n", 2));
    u64 began = bc_us_now();
    ASSERT(!bc_writer_stop(w, 100));
    ASSERT(bc_us_now() - began < 1000000);
    nap(1800);                                  /* let it finish before the program does */
}

/* The bot's and the server's track: queued rows are all there after switching back. */
TEST(a_threaded_track_is_whole_when_it_is_closed)
{
    const char *path = "test_writer_track.tsv";
    ASSERT(bc_track_open(path));
    bc_track_threaded(true);
    bc_track_row_t row;
    memset(&row, 0, sizeof(row));
    row.source = "bot";
    row.kind = "ship";
    row.name = "Cy";
    for (int i = 0; i < 500; i++) bc_track_write(&row);
    ASSERT(bc_track_dropped() == 0);
    bc_track_close();
    FILE *f = fopen(path, "rb");
    ASSERT(f != NULL);
    int lines = 0, ch;
    while ((ch = fgetc(f)) != EOF) lines += ch == '\n';
    fclose(f);
    remove(path);
    ASSERT_EQ_INT(lines, 501);
}

TEST_MAIN_BEGIN()
    RUN(a_threaded_track_is_whole_when_it_is_closed);
    RUN(a_writer_that_hangs_holds_up_no_tick);
    RUN(a_full_queue_drops_whole_lines_and_counts_them);
    RUN(a_writer_that_never_comes_back_is_given_up);
TEST_MAIN_END()
