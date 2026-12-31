/* Runs the server and keeps what it says, within a size and an age. Docker's own log has no
 * limit of age, and the lines hold players' addresses.
 *
 *   openbc-logkeep <folder> <fifo> -- <program> [argument...]
 *
 * The program's stdout and stderr, and whatever is written into <fifo> (the computer
 * captains' log), go into <folder>/openbc-YYYYMMDD-NNNN.log, a new file each day (UTC) and
 * at a tenth of the size limit. Settings:
 *   OPENBC_LOG_DAYS  a day's files are deleted when the day is this many days back (30)
 *   OPENBC_LOG_MB    all files together; the oldest go first (1024)
 * SIGTERM and SIGINT go on to the program, and this ends with the program's exit status.
 * A program that ends without having been told to is counted: a line in <folder>/restarts.txt,
 * which holds a time and a status only and is kept. */
#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define NAME_LEN 24     /* openbc-YYYYMMDD-NNNN.log */

static volatile sig_atomic_t g_child, g_told;

static void pass_on(int sig)
{
    g_told = 1;
    if (g_child > 0) kill((pid_t)g_child, sig);
}

static long setting(const char *name, long otherwise, long most)
{
    const char *v = getenv(name);
    char *end = NULL;
    if (!v || !*v) return otherwise;
    const long n = strtol(v, &end, 10);
    if (*end || n < 1 || n > most) {
        fprintf(stderr, "openbc-logkeep: %s=%s is not a number from 1 to %ld\n", name, v, most);
        exit(2);
    }
    return n;
}

/* The day so many days before now, as YYYYMMDD. */
static long day_back(long days)
{
    const time_t then = time(NULL) - (time_t)days * 86400;
    struct tm t;
    gmtime_r(&then, &t);
    return (t.tm_year + 1900L) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

static int ours(const char *name)
{
    return strlen(name) == NAME_LEN && strncmp(name, "openbc-", 7) == 0 &&
           strcmp(name + 20, ".log") == 0;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(a, b);
}

/* The names of our files in folder, in order, which is the order they were made in.
 * Returns how many; the list is to be freed. */
static size_t list_files(const char *folder, char (**out)[NAME_LEN + 1])
{
    char (*names)[NAME_LEN + 1] = NULL;
    size_t n = 0, room = 0;
    DIR *d = opendir(folder);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (!ours(e->d_name)) continue;
        if (n == room) {
            void *more = realloc(names, (room ? room * 2 : 256) * sizeof(*names));
            if (!more) break;           /* the next sweep sees the rest */
            names = more;
            room = room ? room * 2 : 256;
        }
        memcpy(names[n++], e->d_name, NAME_LEN + 1);
    }
    if (d) closedir(d);
    if (n) qsort(names, n, sizeof(*names), by_name);
    *out = names;
    return n;
}

/* Deletes what is too old, then the oldest until `room` more bytes fit. */
static void sweep(const char *folder, long days, long long all, long long room)
{
    char (*names)[NAME_LEN + 1];
    const size_t n = list_files(folder, &names);
    long long total = 0, *size = n ? malloc(n * sizeof(*size)) : NULL;
    const long gone = day_back(days);
    char path[PATH_MAX];
    struct stat st;
    for (size_t i = 0; size && i < n; i++) {
        snprintf(path, sizeof(path), "%s/%.*s", folder, NAME_LEN, names[i]);
        size[i] = stat(path, &st) == 0 ? (long long)st.st_size : 0;
        if (strtol(names[i] + 7, NULL, 10) <= gone && unlink(path) == 0) size[i] = -1;
        else total += size[i];
    }
    for (size_t i = 0; size && i < n && total + room > all; i++) {
        if (size[i] < 0) continue;
        snprintf(path, sizeof(path), "%s/%.*s", folder, NAME_LEN, names[i]);
        if (unlink(path) == 0) total -= size[i];
    }
    free(size);
    free(names);
}

/* The highest number a file of this day has, 0 for none: numbering goes on from there,
 * so that the order of names stays the order of age over a restart. */
static int last_number(const char *folder, long day)
{
    char (*names)[NAME_LEN + 1];
    const size_t n = list_files(folder, &names);
    int last = 0;
    for (size_t i = 0; i < n; i++)
        if (strtol(names[i] + 7, NULL, 10) == day) {
            const int number = (int)strtol(names[i] + 16, NULL, 10);
            if (number > last) last = number;
        }
    free(names);
    return last;
}

static void count_the_end(const char *folder, int code)
{
    char path[PATH_MAX], when[32];
    const time_t now = time(NULL);
    struct tm t;
    gmtime_r(&now, &t);
    strftime(when, sizeof(when), "%Y-%m-%dT%H:%M:%SZ", &t);
    snprintf(path, sizeof(path), "%s/restarts.txt", folder);
    FILE *f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "%s ended %d\n", when, code);
    fclose(f);
}

typedef struct {
    const char *folder;
    long days;
    long long all, each, written;
    long day;
    int fd, number;
} keep_t;

static void next_file(keep_t *k)
{
    if (k->fd >= 0) close(k->fd);
    k->fd = -1;
    if (k->day != day_back(0)) {
        k->day = day_back(0);
        k->number = last_number(k->folder, k->day);
    }
    sweep(k->folder, k->days, k->all, k->each);
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/openbc-%08ld-9999.log", k->folder, k->day);
    while (k->fd < 0 && k->number < 9999) {
        snprintf(path, sizeof(path), "%s/openbc-%08ld-%04d.log", k->folder, k->day, ++k->number);
        k->fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0640);
        if (k->fd < 0 && errno != EEXIST) break;
    }
    /* A day's numbers are used up: its last file goes on, and stays the newest by name. */
    if (k->fd < 0 && k->number >= 9999) k->fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0640);
    k->written = 0;
}

static void keep(keep_t *k, const char *data, long long n)
{
    while (n > 0) {
        if (k->fd < 0 || k->written >= k->each || k->day != day_back(0)) next_file(k);
        if (k->fd < 0) return;          /* nowhere to write: the server goes on */
        long long part = k->each - k->written;
        if (part > n) part = n;
        const ssize_t put = write(k->fd, data, (size_t)part);
        if (put <= 0) {
            close(k->fd);
            k->fd = -1;
            return;
        }
        k->written += put;
        data += put;
        n -= put;
    }
}

int main(int argc, char **argv)
{
    if (argc < 5 || strcmp(argv[3], "--") != 0) {
        fprintf(stderr, "usage: openbc-logkeep <folder> <fifo> -- <program> [argument...]\n");
        return 2;
    }
    keep_t k = { .folder = argv[1], .fd = -1 };
    k.days = setting("OPENBC_LOG_DAYS", 30, 3650);
    k.all = (long long)setting("OPENBC_LOG_MB", 1024, 100000) * 1024 * 1024;
    k.each = k.all / 10;

    unlink(argv[2]);
    if (mkfifo(argv[2], 0600) != 0) {
        perror("openbc-logkeep: fifo");
        return 2;
    }
    /* Held open for writing too, so that it never ends. */
    const int fifo = open(argv[2], O_RDWR | O_NONBLOCK);
    int out[2];
    if (fifo < 0 || pipe(out) != 0) {
        perror("openbc-logkeep");
        return 2;
    }
    struct sigaction sa = { 0 };
    sa.sa_handler = pass_on;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    next_file(&k);
    if (k.fd < 0) {
        fprintf(stderr, "openbc-logkeep: cannot write in %s: %s\n", k.folder, strerror(errno));
        return 2;
    }
    const pid_t child = fork();
    if (child < 0) {
        perror("openbc-logkeep: fork");
        return 2;
    }
    if (child == 0) {
        dup2(out[1], 1);
        dup2(out[1], 2);
        close(out[0]);
        close(out[1]);
        close(fifo);
        close(k.fd);
        execv(argv[4], argv + 4);
        perror("openbc-logkeep: cannot start the program");
        _exit(127);
    }
    g_child = child;
    close(out[1]);

    struct pollfd from[2] = { { out[0], POLLIN, 0 }, { fifo, POLLIN, 0 } };
    char data[8192];
    int status = 0, over = 0;
    while (!over) {
        /* Woken every minute as well: a silent server's old files still have to go. */
        const int ready = poll(from, 2, 60000);
        if (ready == 0) sweep(k.folder, k.days, k.all, 0);
        if (ready <= 0) {
            if (waitpid(child, &status, WNOHANG) == child) over = 1;
            continue;
        }
        for (int i = 0; i < 2; i++) {
            if (!(from[i].revents & (POLLIN | POLLHUP))) continue;
            const ssize_t got = read(from[i].fd, data, sizeof(data));
            if (got > 0) keep(&k, data, got);
            else if (i == 0 && (got == 0 || errno != EINTR)) {
                waitpid(child, &status, 0);     /* the program has closed its output */
                over = 1;
            }
        }
    }
    const int code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    if (!g_told) count_the_end(k.folder, code);
    if (code) fprintf(stderr, "openbc-logkeep: the server ended with %d; see the log files\n", code);
    return code;
}
