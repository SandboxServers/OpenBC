#include "openbc/writer.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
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
    pthread_cond_t  wake, finished;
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
    pthread_cond_signal(&w->finished);
#endif
    UNLOCK(w);
}

#ifdef _WIN32
static DWORD WINAPI run(LPVOID arg) { drain(arg); return 0; }
#else
static void *run(void *arg) { drain(arg); return NULL; }
#endif

bc_writer_t *bc_writer_start(bc_writer_out_t out, void *ctx, size_t capacity)
{
    bc_writer_t *w = capacity ? calloc(1, sizeof(*w) + capacity) : NULL;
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
    pthread_cond_init(&w->finished, NULL);
    if (pthread_create(&w->thread, NULL, run, w) != 0) {
        pthread_cond_destroy(&w->finished);
        pthread_cond_destroy(&w->wake);
        pthread_mutex_destroy(&w->lock);
        free(w);
        return NULL;
    }
#endif
    return w;
}

static void to_file(void *ctx, const char *data, size_t len)
{
    fwrite(data, 1, len, ctx);
    fflush(ctx);
}

bc_writer_t *bc_writer_file(FILE *file, size_t capacity)
{
    return file ? bc_writer_start(to_file, file, capacity) : NULL;
}

static void to_console(void *ctx, const char *data, size_t len)
{
    (void)ctx;
#ifdef _WIN32
    /* Line ends as stdio writes them here. */
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD done;
    while (len) {
        const char *end = memchr(data, '\n', len);
        size_t n = end ? (size_t)(end - data) : len;
        if (n && !WriteFile(out, data, (DWORD)n, &done, NULL)) return;
        if (!end) return;
        if (!WriteFile(out, "\r\n", 2, &done, NULL)) return;
        data += n + 1;
        len -= n + 1;
    }
#else
    while (len) {
        ssize_t n = write(STDOUT_FILENO, data, len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        data += n;
        len -= (size_t)n;
    }
#endif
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
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += wait_ms / 1000u;
    until.tv_nsec += (long)(wait_ms % 1000u) * 1000000L;
    if (until.tv_nsec >= 1000000000L) {
        until.tv_sec++;
        until.tv_nsec -= 1000000000L;
    }
    LOCK(w);
    while (!w->done)
        if (pthread_cond_timedwait(&w->finished, &w->lock, &until) == ETIMEDOUT) break;
    bool done = w->done;
    UNLOCK(w);
    if (!done) {
        pthread_detach(w->thread);
        return false;
    }
    pthread_join(w->thread, NULL);
    pthread_cond_destroy(&w->finished);
    pthread_cond_destroy(&w->wake);
    pthread_mutex_destroy(&w->lock);
#endif
    free(w);
    return true;
}
