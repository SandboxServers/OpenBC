#include "openbc/writer.h"
#include "openbc/log.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <io.h>
#  include <windows.h>
#else
#  include <errno.h>
#  include <pthread.h>
#  include <time.h>
#  include <unistd.h>
#endif

struct bc_writer {
    bc_writer_out_t out;
    void   *ctx;
    size_t  capacity, head, used;       /* the queue: a ring of bytes */
    unsigned long dropped;
    bool    stopping;
#ifdef _WIN32
    CRITICAL_SECTION lock;
    HANDLE  wake, thread;
#else
    pthread_mutex_t lock;
    pthread_cond_t  wake;
    pthread_t       thread;
    bool    done;
#endif
    char    queue[];
};

#ifdef _WIN32
#  define LOCK(w)   EnterCriticalSection(&(w)->lock)
#  define UNLOCK(w) LeaveCriticalSection(&(w)->lock)
#  define WAKE(w)   SetEvent((w)->wake)
#else
#  define LOCK(w)   pthread_mutex_lock(&(w)->lock)
#  define UNLOCK(w) pthread_mutex_unlock(&(w)->lock)
#  define WAKE(w)   pthread_cond_signal(&(w)->wake)
#endif

/* Write until told to stop and nothing is left. The bytes being written stay counted as
 * used, so that nobody puts over them; the lock is not held while writing. */
static void drain(bc_writer_t *w)
{
    LOCK(w);
    for (;;) {
        if (w->used == 0) {
            if (w->stopping) break;
#ifdef _WIN32
            UNLOCK(w);
            WaitForSingleObject(w->wake, INFINITE);
            LOCK(w);
#else
            pthread_cond_wait(&w->wake, &w->lock);
#endif
            continue;
        }
        size_t at = w->head, n = w->capacity - at;
        if (n > w->used) n = w->used;
        UNLOCK(w);
        w->out(w->ctx, w->queue + at, n);
        LOCK(w);
        w->head = (at + n) % w->capacity;
        w->used -= n;
    }
#ifndef _WIN32
    w->done = true;
#endif
    UNLOCK(w);
}

#ifdef _WIN32
static DWORD WINAPI run(LPVOID arg) { drain(arg); return 0; }
#else
static void *run(void *arg) { drain(arg); return NULL; }
#endif

static bool g_refuse_starts = false;
/* While set, when the stops must all be over (bc_us_now). */
static u64 g_leave_by = 0;

void bc_writer_refuse_starts(bool on)
{
    g_refuse_starts = on;
}

void bc_writer_leave_within(unsigned ms)
{
    g_leave_by = bc_us_now() + (u64)ms * 1000u;
}

bc_writer_t *bc_writer_start(bc_writer_out_t out, void *ctx, size_t capacity)
{
    bc_writer_t *w = capacity && !g_refuse_starts ? calloc(1, sizeof(*w) + capacity) : NULL;
    if (!w) return NULL;
    w->out = out;
    w->ctx = ctx;
    w->capacity = capacity;
#ifdef _WIN32
    InitializeCriticalSection(&w->lock);
    w->wake = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (w->wake) w->thread = CreateThread(NULL, 0, run, w, 0, NULL);
    if (!w->thread) {
        if (w->wake) CloseHandle(w->wake);
        DeleteCriticalSection(&w->lock);
        free(w);
        return NULL;
    }
#else
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->wake, NULL);
    if (pthread_create(&w->thread, NULL, run, w) != 0) {
        pthread_cond_destroy(&w->wake);
        pthread_mutex_destroy(&w->lock);
        free(w);
        return NULL;
    }
#endif
    return w;
}

#ifdef _WIN32
static bool write_all(HANDLE out, const char *data, size_t len)
{
    DWORD done;
    while (len) {
        if (!WriteFile(out, data, (DWORD)len, &done, NULL) || done == 0) return false;
        data += done;
        len -= done;
    }
    return true;
}

/* With the line ends stdio writes here in text mode. */
static void write_text(HANDLE out, const char *data, size_t len)
{
    char buf[4096];
    size_t at = 0;
    for (size_t i = 0; i < len; i++) {
        if (at + 2 > sizeof(buf)) {
            if (!write_all(out, buf, at)) return;
            at = 0;
        }
        if (data[i] == '\n') buf[at++] = '\r';
        buf[at++] = data[i];
    }
    write_all(out, buf, at);
}

static void to_file(void *ctx, const char *data, size_t len)
{
    write_text((HANDLE)_get_osfhandle(_fileno((FILE *)ctx)), data, len);
}

static void to_console(void *ctx, const char *data, size_t len)
{
    (void)ctx;
    write_text(GetStdHandle(STD_OUTPUT_HANDLE), data, len);
}
#else
static void write_all(int fd, const char *data, size_t len)
{
    while (len) {
        ssize_t n = write(fd, data, len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        data += n;
        len -= (size_t)n;
    }
}

static void to_file(void *ctx, const char *data, size_t len)
{
    write_all(fileno((FILE *)ctx), data, len);
}

static void to_console(void *ctx, const char *data, size_t len)
{
    (void)ctx;
    write_all(STDOUT_FILENO, data, len);
}
#endif

bc_writer_t *bc_writer_file(FILE *file, size_t capacity)
{
    if (!file) return NULL;
    fflush(file);
    return bc_writer_start(to_file, file, capacity);
}

bc_writer_t *bc_writer_console(size_t capacity)
{
    return bc_writer_start(to_console, NULL, capacity);
}

bool bc_writer_put(bc_writer_t *w, const char *data, size_t len)
{
    LOCK(w);
    bool fits = len <= w->capacity - w->used;
    if (fits) {
        size_t at = (w->head + w->used) % w->capacity;
        size_t first = w->capacity - at;
        if (first > len) first = len;
        memcpy(w->queue + at, data, first);
        memcpy(w->queue, data + first, len - first);
        w->used += len;
    } else {
        w->dropped++;
    }
    UNLOCK(w);
    if (fits) WAKE(w);
    return fits;
}

unsigned long bc_writer_dropped(bc_writer_t *w)
{
    LOCK(w);
    unsigned long n = w->dropped;
    UNLOCK(w);
    return n;
}

bool bc_writer_stop(bc_writer_t *w, unsigned wait_ms)
{
    if (g_leave_by) {
        u64 now = bc_us_now();
        u64 left = g_leave_by > now ? (g_leave_by - now) / 1000u : 0;
        if (left < wait_ms) wait_ms = (unsigned)left;
    }
    LOCK(w);
    w->stopping = true;
    UNLOCK(w);
    WAKE(w);
#ifdef _WIN32
    if (WaitForSingleObject(w->thread, wait_ms) != WAIT_OBJECT_0) {
        CloseHandle(w->thread);
        return false;
    }
    CloseHandle(w->thread);
    CloseHandle(w->wake);
    DeleteCriticalSection(&w->lock);
#else
    /* By the monotonic clock: the other can be set back, and macOS cannot time a
     * condition by this one, so it is looked at. */
    u64 until = bc_us_now() + (u64)wait_ms * 1000u;
    for (;;) {
        LOCK(w);
        bool done = w->done;
        UNLOCK(w);
        if (done) break;
        if (bc_us_now() >= until) {
            pthread_detach(w->thread);
            return false;
        }
        struct timespec nap = { 0, 2000000L };
        nanosleep(&nap, NULL);
    }
    pthread_join(w->thread, NULL);
    pthread_cond_destroy(&w->wake);
    pthread_mutex_destroy(&w->lock);
#endif
    free(w);
    return true;
}
