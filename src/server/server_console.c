#include "server_console.h"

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
    return (int)read(STDIN_FILENO, buf, (size_t)size);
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
            if (peer->state >= PEER_WAITING) printf("player %s\n", peer->name);
        }
    } else if (strncmp(words, "kick ", 5) == 0) {
        const char *name = words + 5;
        while (*name == ' ') name++;
        done = bc_boot_by_name(name);
        printf(done ? "kicked %s\n" : "nobody here is called %s\n", name);
    } else {
        done = false;
        printf("commands: players, kick NAME\n");
    }
    fflush(stdout);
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
