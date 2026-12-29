/* Writing never holds up the game: a writer that hangs for a second, ticks that go on. */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/writer.h"
#include "openbc/track.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <fcntl.h>
#  include <io.h>
#  include <windows.h>
static void nap(unsigned ms) { Sleep(ms); }
#else
#  include <time.h>
#  include <unistd.h>
static void nap(unsigned ms)
{
    struct timespec ts = { ms / 1000u, (long)(ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
}
#endif

/* A writer's place to write to, which holds its first write until the gate is opened. */
typedef struct {
    atomic_bool open, returned;
    char        got[1 << 16];
    size_t      len;
} sink_t;

static void gated_out(void *ctx, const char *data, size_t len)
{
    sink_t *s = ctx;
    while (!atomic_load(&s->open)) nap(1);
    if (s->len + len < sizeof(s->got)) {
        memcpy(s->got + s->len, data, len);
        s->len += len;
    }
    atomic_store(&s->returned, true);
}

TEST(a_writer_that_hangs_holds_up_no_tick)
{
    static sink_t sink;
    bc_writer_t *w = bc_writer_start(gated_out, &sink, 1 << 16);
    ASSERT(w != NULL);
    int lines = 0, taken = 0;
    /* Every put returns while the writer cannot write at all. */
    for (int tick = 0; tick < 30; tick++) {
        for (int i = 0; i < 10; i++, lines++) {
            char line[32];
            int n = snprintf(line, sizeof(line), "line %d\n", lines);
            taken += bc_writer_put(w, line, (size_t)n);
        }
    }
    bool nothing_yet = !atomic_load(&sink.returned);
    atomic_store(&sink.open, true);
    ASSERT(bc_writer_stop(w, 5000));            /* a clean stop writes everything */
    ASSERT(nothing_yet);
    ASSERT_EQ_INT(taken, lines);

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
    bc_writer_t *w = bc_writer_start(gated_out, &sink, 25);
    ASSERT(w != NULL);
    int taken = 0;
    for (int i = 0; i < 10; i++) taken += bc_writer_put(w, "123456789\n", 10);
    unsigned long dropped = bc_writer_dropped(w);
    atomic_store(&sink.open, true);
    ASSERT(bc_writer_stop(w, 5000));
    ASSERT(taken == 2);
    ASSERT(dropped == 8);
    ASSERT(sink.len == 20 && memcmp(sink.got, "123456789\n123456789\n", 20) == 0);
}

TEST(a_writer_that_never_comes_back_is_given_up)
{
    static sink_t sink;                         /* stays in the thread's use */
    bc_writer_t *w = bc_writer_start(gated_out, &sink, 64);
    ASSERT(w != NULL);
    ASSERT(bc_writer_put(w, "x\n", 2));
    u64 began = bc_us_now();
    bool stopped = bc_writer_stop(w, 100);
    u64 took = bc_us_now() - began;
    atomic_store(&sink.open, true);             /* let it finish before the program does */
    while (!atomic_load(&sink.returned)) nap(1);
    nap(50);
    ASSERT(!stopped);
    ASSERT(took < 2000000);
}

/* A file writer stuck in a write holds nothing stdio would wait for. A pipe that nobody
 * reads stands for the disk. */
TEST(a_stuck_file_writer_holds_no_lock_of_the_stream)
{
    FILE *stuck;
#ifdef _WIN32
    HANDLE in, out;
    ASSERT(CreatePipe(&in, &out, NULL, 4096));
    int fd = _open_osfhandle((intptr_t)out, 0);
    stuck = _fdopen(fd, "w");
#else
    int ends[2];
    ASSERT(pipe(ends) == 0);
    stuck = fdopen(ends[1], "w");
#endif
    ASSERT(stuck != NULL);
    static char much[1 << 20];
    memset(much, 'x', sizeof(much));
    bc_writer_t *w = bc_writer_file(stuck, sizeof(much));
    ASSERT(w != NULL);
    ASSERT(bc_writer_put(w, much, sizeof(much)));
    nap(100);                                   /* into the write it cannot finish */
    ASSERT(!bc_writer_stop(w, 100));
    ASSERT(fflush(stuck) == 0);                 /* would wait for the stream's lock */

    /* Read it all, so that the thread ends before the program does. */
    size_t got = 0;
    static char buf[1 << 16];
    while (got < sizeof(much)) {
#ifdef _WIN32
        DWORD n = 0;
        if (!ReadFile(in, buf, sizeof(buf), &n, NULL) || n == 0) break;
#else
        ssize_t n = read(ends[0], buf, sizeof(buf));
        if (n <= 0) break;
#endif
        got += (size_t)n;
    }
    ASSERT(got == sizeof(much));
    nap(50);
    fclose(stuck);
}

/* A file written by its thread reads as one written directly. */
TEST(a_file_writer_writes_lines_as_stdio_does)
{
    const char *paths[2] = { "test_writer_direct.txt", "test_writer_queued.txt" };
    char got[2][64];
    size_t n[2];
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "w");
        ASSERT(f != NULL);
        fputs("first\n", f);
        if (i == 0) {
            fputs("second\nthird\n", f);
        } else {
            bc_writer_t *w = bc_writer_file(f, 256);
            ASSERT(w != NULL);
            ASSERT(bc_writer_put(w, "second\nthird\n", 13));
            ASSERT(bc_writer_stop(w, 5000));
        }
        fclose(f);
        f = fopen(paths[i], "rb");
        ASSERT(f != NULL);
        n[i] = fread(got[i], 1, sizeof(got[i]), f);
        fclose(f);
        remove(paths[i]);
    }
    ASSERT(n[0] == n[1] && memcmp(got[0], got[1], n[0]) == 0);
}

/* Without a thread the log file is written directly and says so, and so is the track. */
TEST(without_a_thread_files_are_written_directly_and_it_is_said)
{
    const char *log = "test_writer_direct.log", *tsv = "test_writer_direct.tsv";
    bc_log_init(LOG_INFO, log);
    bool opened = bc_track_open(tsv);
    bc_writer_refuse_starts(true);
    bc_log_threaded(true);
    bool threaded = bc_track_threaded(true);
    LOG_INFO("test", "written all the same");
    bc_track_row_t row;
    memset(&row, 0, sizeof(row));
    if (opened) bc_track_write(&row);
    bc_writer_refuse_starts(false);
    bc_log_shutdown();
    bc_track_close();

    static char text[4096];
    FILE *f = fopen(log, "rb");
    size_t n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    text[n] = '\0';
    if (f) fclose(f);
    int rows = 0, ch;
    f = fopen(tsv, "rb");
    while (f && (ch = fgetc(f)) != EOF) rows += ch == '\n';
    if (f) fclose(f);
    remove(log);
    remove(tsv);
    ASSERT(opened);
    ASSERT(!threaded);
    ASSERT(strstr(text, "written directly") != NULL);
    ASSERT(strstr(text, "written all the same") != NULL);
    ASSERT_EQ_INT(rows, 2);
}

/* A closing window's time is shared: after the first, the others get what is left. */
TEST(stops_share_the_time_they_are_given)
{
    static sink_t sinks[3];
    bc_writer_t *w[3];
    for (int i = 0; i < 3; i++) {
        w[i] = bc_writer_start(gated_out, &sinks[i], 64);
        ASSERT(w[i] != NULL);
        ASSERT(bc_writer_put(w[i], "x\n", 2));
    }
    bc_writer_leave_within(300);
    u64 began = bc_us_now();
    int stopped = 0;
    for (int i = 0; i < 3; i++) stopped += bc_writer_stop(w[i], 5000);
    u64 took = bc_us_now() - began;
    for (int i = 0; i < 3; i++) atomic_store(&sinks[i].open, true);
    for (int i = 0; i < 3; i++)
        while (!atomic_load(&sinks[i].returned)) nap(1);
    nap(50);
    ASSERT_EQ_INT(stopped, 0);
    ASSERT(took < 2000000);                     /* not three times five seconds */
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
    RUN(a_stuck_file_writer_holds_no_lock_of_the_stream);
    RUN(a_file_writer_writes_lines_as_stdio_does);
    RUN(without_a_thread_files_are_written_directly_and_it_is_said);
    /* Last: the time given holds for every stop after it. */
    RUN(stops_share_the_time_they_are_given);
TEST_MAIN_END()
