#include "server_console.h"

#include "openbc/log.h"
#include "openbc/server_door.h"
#include "openbc/server_state.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
static CRITICAL_SECTION g_lock;
#  define LOCK()   EnterCriticalSection(&g_lock)
#  define UNLOCK() LeaveCriticalSection(&g_lock)
#else
#  include <errno.h>
#  include <fcntl.h>
#  include <pthread.h>
#  include <signal.h>
#  include <unistd.h>
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
#  define LOCK()   pthread_mutex_lock(&g_lock)
#  define UNLOCK() pthread_mutex_unlock(&g_lock)
#endif

#define LINES 8          /* typed and not done yet; more than that is dropped */
#define WIDTH 128

static char g_typed[LINES][WIDTH];
static int  g_waiting = 0;
static bool g_started = false;

/* Past stdio, so that a thread waiting here holds no lock when the server ends. */
static int read_some(char *buf, int size)
{
#ifdef _WIN32
    DWORD got = 0;
    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), buf, (DWORD)size, &got, NULL)) return 0;
    return (int)got;
#else
    for (;;) {
        int got = (int)read(STDIN_FILENO, buf, (size_t)size);
        if (got >= 0 || (errno != EINTR && errno != EIO)) return got;
        sleep(1);                   /* in the background: until brought forward */
    }
#endif
}

static void take(const char *line)
{
    LOCK();
    if (g_waiting < LINES) snprintf(g_typed[g_waiting++], WIDTH, "%s", line);
    UNLOCK();
}

static void read_lines(void)
{
    char chunk[64], line[WIDTH];
    int at = 0, got;
    bool too_long = false;
    while ((got = read_some(chunk, (int)sizeof(chunk))) > 0) {
        for (int i = 0; i < got; i++) {
            if (chunk[i] == '\n') {
                line[at] = '\0';
                if (!too_long) take(line);      /* never half a name */
                at = 0;
                too_long = false;
            } else if (at < WIDTH - 1) {
                line[at++] = chunk[i];
            } else {
                too_long = true;
            }
        }
    }
    if (at && !too_long) {          /* the input ended without a newline */
        line[at] = '\0';
        take(line);
    }
}

#ifdef _WIN32
static DWORD WINAPI run(LPVOID unused)
{
    (void)unused;
    read_lines();
    return 0;
}
#else
static void *run(void *unused)
{
    (void)unused;
    read_lines();
    return NULL;
}
#endif

void bc_console_hold_streams(void)
{
#ifndef _WIN32
    int fd;
    do fd = open("/dev/null", O_RDWR);
    while (fd >= 0 && fd <= STDERR_FILENO);
    if (fd > STDERR_FILENO) close(fd);
#endif
}

bool bc_console_start(void)
{
#ifdef _WIN32
    InitializeCriticalSection(&g_lock);
    HANDLE thread = CreateThread(NULL, 0, run, NULL, 0, NULL);
    if (!thread) return false;
    CloseHandle(thread);
#else
    /* A server put in the background would be stopped for reading its terminal. */
    signal(SIGTTIN, SIG_IGN);
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) != 0) return false;
    pthread_detach(thread);
#endif
    g_started = true;
    return true;
}

bool bc_console_do(const char *line)
{
    char words[WIDTH];
    while (*line == ' ') line++;
    snprintf(words, sizeof(words), "%s", line);
    size_t n = strlen(words);
    while (n && (words[n - 1] == ' ' || words[n - 1] == '\r')) words[--n] = '\0';
    bool done = true;
    if (!n) return true;
    if (strcmp(words, "players") == 0) {
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            const bc_peer_t *peer = &g_peers.peers[i];
            if (peer->state < PEER_WAITING) continue;
            char shown[sizeof(peer->name)];         /* as it can be typed back */
            size_t k = 0;
            for (; peer->name[k]; k++) {
                const unsigned char ch = (unsigned char)peer->name[k];
                shown[k] = (ch < 0x20 || ch > 0x7e) ? '?' : (char)ch;
            }
            shown[k] = '\0';
            while (k && shown[k - 1] == ' ') shown[--k] = '_';   /* seen, and not cut off */
            bc_log_say("console", "player %s", shown);
        }
    } else if (strncmp(words, "kick ", 5) == 0) {
        const char *name = words + 5;
        while (*name == ' ') name++;
        done = bc_boot_by_name(name);
        bc_log_say("console", done ? "kicked %s" : "kicked nobody: no one player is called %s", name);
    } else {
        done = false;
        bc_log_say("console", "commands: players, kick NAME");
    }
    return done;
}

void bc_console_tick(void)
{
    if (!g_started) return;
    char typed[LINES][WIDTH];
    LOCK();
    int n = g_waiting;
    memcpy(typed, g_typed, (size_t)n * WIDTH);
    g_waiting = 0;
    UNLOCK();
    for (int i = 0; i < n; i++) bc_console_do(typed[i]);
}
