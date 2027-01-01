#ifdef _WIN32
#  define _CRT_RAND_S            /* rand_s */
#  include <stdlib.h>
#  include <winsock2.h>
#  include <windows.h>
#else
#  ifdef __linux__
#    include <sys/prctl.h>
#  endif
#  ifdef __APPLE__
#    include <mach-o/dyld.h>
#  endif
#  include <errno.h>
#  include <fcntl.h>
#  include <signal.h>
#  include <stdlib.h>
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

#include "server_captains.h"
#include "server_random.h"

#include "openbc/access.h"
#include "openbc/log.h"
#include "openbc/telemetry.h"

#include <stdio.h>
#include <string.h>

#define SECRET_LEN    32           /* hex digits */
#define AGAIN_MS      5000u        /* from its end to its next start */
#define LOG_FILE      "openbc-captains.log"
#define SHORT_MS      10000u       /* an end this soon after a start is a failure */
#define SHORT_MOST    5            /* so many in a row and it is left alone */

static int  g_seats;
static char g_secret[SECRET_LEN + 1];
static char g_exe[600], g_join[32], g_count[8], g_seed[12], g_data[512], g_side0[32];
static char g_ships[2048];
static u32 g_wanted_seed;
static u32  g_ended_ms, g_started_ms;
static int  g_short_ends, g_error;         /* why the last start failed, the system's */
static bool g_wanted, g_running, g_teams;

#ifdef _WIN32
static HANDLE g_process, g_job;
#else
static pid_t g_pid;
#endif

bool bc_captains_prepare(int seats)
{
    u8 raw[SECRET_LEN / 2];
    g_seats = 0;
    if (seats <= 0) return true;
    if (!bc_random_bytes(raw, (int)sizeof(raw))) return false;
    for (int i = 0; i < (int)sizeof(raw); i++)
        snprintf(g_secret + 2 * i, 3, "%02x", raw[i]);
    g_seats = seats;
#ifdef _WIN32
    return _putenv_s("OPENBC_CAPTAIN_SECRET", g_secret) == 0;   /* a child's too */
#else
    return setenv("OPENBC_CAPTAIN_SECRET", g_secret, 1) == 0;
#endif
}

int bc_captains_seats(void) { return g_seats; }

bool bc_captains_knows(const u8 *password, int len, u32 from_ip, u32 bound)
{
    u8 first;
    memcpy(&first, &from_ip, 1);             /* network order: 127 comes first */
    if (g_seats <= 0 || (first != 127 && (bound == 0 || from_ip != bound))) return false;
    return password && len >= 2 * SECRET_LEN &&
           bc_password_matches(g_secret, password, len);
}

bool bc_captains_ships(const bc_game_registry_t *reg, const char *names, bool teams,
                       const char *side0, char *why, size_t room)
{
    const bool sides = teams && side0 && side0[0];
    int of_side[2] = { 0, 0 };
    g_ships[0] = '\0';
    if (!names || !names[0]) return true;
    /* It goes on a command line, where these cannot be handed on as they are. */
    if (strpbrk(names, "\"\\") || strlen(names) >= sizeof(g_ships)) {
        snprintf(why, room, "captain_ships has a quote or a backslash in a name, or is too long");
        return false;
    }
    for (const char *p = names; *p; ) {
        const size_t len = strcspn(p, ",");
        const int shown = (int)(len < 60 ? len : 60);
        const bc_ship_class_t *s = NULL;
        for (int i = 0; i < reg->ship_count && !s; i++)
            if (strlen(reg->ships[i].name) == len && strncmp(reg->ships[i].name, p, len) == 0)
                s = &reg->ships[i];
        if (!s) {
            snprintf(why, room, "captain_ships names %.*s, and the game's data has no such ship", shown, p);
            return false;
        }
        if (s->server_only || s->off_menu || !bc_ship_fights(s)) {
            snprintf(why, room, "captain_ships names %.*s, which %s", shown, p,
                     s->server_only || s->off_menu ? "players can't choose"
                                                   : "can't both fly and shoot");
            return false;
        }
        if (sides) of_side[strcmp(s->faction, side0) != 0]++;
        p += len + (p[len] == ',');
    }
    if (sides && (!of_side[0] || !of_side[1])) {
        snprintf(why, room, "captain_ships has no ship for one side of this mission: one flies "
                 "%s, the other everything else", side0);
        return false;
    }
    snprintf(g_ships, sizeof(g_ships), "%s", names);
    return true;
}

static bool run(void)
{
#ifdef _WIN32
    static char command[4096];
    int n = snprintf(command, sizeof(command),
                     "\"%s\" --captain --join %s --count %s --mind %s --deck "
                     "--log-file " LOG_FILE "%s", g_exe, g_join, g_count, g_seed,
                     g_teams ? " --teams" : "");
    if (g_data[0] && n > 0 && n < (int)sizeof(command))
        n += snprintf(command + n, sizeof(command) - (size_t)n, " --data \"%s\"", g_data);
    if (g_side0[0] && n > 0 && n < (int)sizeof(command))
        n += snprintf(command + n, sizeof(command) - (size_t)n, " --first-side-faction \"%s\"", g_side0);
    if (g_ships[0] && n > 0 && n < (int)sizeof(command))
        snprintf(command + n, sizeof(command) - (size_t)n, " --ship \"%s\"", g_ships);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        g_error = (int)GetLastError();
        return false;
    }
    if (g_job) AssignProcessToJobObject(g_job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    g_process = pi.hProcess;
    return true;
#else
    const char *args[20] = { g_exe, "--captain", "--join", g_join, "--count", g_count,
                             "--mind", g_seed, "--deck", "--log-file", LOG_FILE };
    int n = 11;
    if (g_teams) args[n++] = "--teams";
    if (g_data[0]) { args[n++] = "--data"; args[n++] = g_data; }
    if (g_side0[0]) { args[n++] = "--first-side-faction"; args[n++] = g_side0; }
    if (g_ships[0]) { args[n++] = "--ship"; args[n++] = g_ships; }
    args[n] = NULL;
    /* The child says through this why it could not start; a start closes it. */
    int why[2];
    if (pipe(why) != 0) { g_error = errno; return false; }
    fcntl(why[1], F_SETFD, FD_CLOEXEC);
    const pid_t pid = fork();
    if (pid < 0) {
        g_error = errno;
        close(why[0]);
        close(why[1]);
        return false;
    }
    if (pid == 0) {
        /* Only calls safe after a fork from here on. */
#ifdef __linux__
        prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
        const int nothing = open("/dev/null", O_RDWR);
        if (nothing >= 0) { dup2(nothing, 0); dup2(nothing, 1); dup2(nothing, 2); }
        for (int fd = 3; fd < 256; fd++)                 /* not the server's sockets */
            if (fd != why[1]) close(fd);
        execv(g_exe, (char *const *)args);
        const int e = errno;
        if (write(why[1], &e, sizeof(e)) < 0) _exit(126);
        _exit(127);
    }
    close(why[1]);
    int e = 0;
    ssize_t got;
    do got = read(why[0], &e, sizeof(e)); while (got < 0 && errno == EINTR);
    close(why[0]);
    if (got == (ssize_t)sizeof(e)) {
        waitpid(pid, NULL, 0);
        g_error = e;
        return false;
    }
    g_pid = pid;
    return true;
#endif
}

static void tell_start(bool again)
{
    TEL("captains.start", -1, TEL_N("count", g_seats), TEL_N("again", again),
        TEL_N("ok", g_running));
}

void bc_captains_program(const char *exe_of, char *out, size_t cap)
{
    /* Beside the server's own file, wherever it was found: argv[0] of one started
     * through PATH names no folder, so the system is asked first. */
    char self[560] = "";
#ifdef _WIN32
    const DWORD got = GetModuleFileNameA(NULL, self, sizeof(self));
    if (got == 0 || got >= sizeof(self)) self[0] = '\0';
#elif defined(__APPLE__)
    uint32_t room = sizeof(self);
    if (_NSGetExecutablePath(self, &room) != 0) self[0] = '\0';
#else
    const ssize_t got = readlink("/proc/self/exe", self, sizeof(self) - 1);
    self[got > 0 ? got : 0] = '\0';
#endif
    if (self[0]) exe_of = self;
    int dir = (int)strlen(exe_of);
    while (dir > 0 && exe_of[dir - 1] != '/' && exe_of[dir - 1] != '\\') dir--;
#ifdef _WIN32
    snprintf(out, cap, "%.*sopenbc-bot.exe", dir, exe_of);
#else
    snprintf(out, cap, "%.*sopenbc-bot", dir ? dir : 2, dir ? exe_of : "./");
#endif
}

/* The captains are left out from here on: an ordinary server. */
static void give_up(void)
{
    g_wanted = g_running = false;
    g_seats = 0;
}

static void cannot_start(void)
{
#ifdef _WIN32
    LOG_ERROR("captains", "Cannot start %s (error %d): the server goes on without "
              "captains", g_exe, g_error);
#else
    LOG_ERROR("captains", "Cannot start %s (%s): the server goes on without captains",
              g_exe, strerror(g_error));
#endif
    give_up();
}

static bool g_known;                    /* how to start them */

static bool begin(void);

bool bc_captains_start(const char *exe_of, u32 bound, u16 port, const char *data,
                       bool teams, const char *side0, u32 seed)
{
    bc_captains_program(exe_of, g_exe, sizeof(g_exe));
    g_teams = teams;
    /* It goes on a command line, where these two cannot be handed on as they are. */
    if (teams && side0 && strpbrk(side0, "\"\\")) {
        LOG_ERROR("captains", "The mission's side0_faction has a quote or a backslash, "
                  "which cannot be handed to the captains: take it out of the name");
        return false;
    }
    snprintf(g_side0, sizeof(g_side0), "%s", teams && side0 ? side0 : "");
    g_wanted_seed = seed;
    u8 ip[4] = { 127, 0, 0, 1 };
    if (bound) memcpy(ip, &bound, 4);
    snprintf(g_join, sizeof(g_join), "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], port);
    snprintf(g_data, sizeof(g_data), "%s", data ? data : "");
    g_known = true;
    return g_seats <= 0 || begin();
}

static bool begin(void)
{
    g_short_ends = 0;
#ifdef _WIN32
    if (!g_job) g_job = CreateJobObjectA(NULL, NULL);        /* it ends when the server does */
    if (g_job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit;
        memset(&limit, 0, sizeof(limit));
        limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &limit,
                                sizeof(limit));
    }
#endif
    snprintf(g_count, sizeof(g_count), "%d", g_seats);
    /* Other captains' ways at each start of the server */
    snprintf(g_seed, sizeof(g_seed), "%u",
             g_wanted_seed ? (unsigned)g_wanted_seed : (unsigned)(bc_ms_now() % 100000u) + 1u);
    g_wanted = true;
    g_started_ms = bc_ms_now();
    g_running = run();
    tell_start(false);
    if (!g_running) {
        cannot_start();
        return false;
    }
    LOG_INFO("captains", "%d captains started (%s), their log: " LOG_FILE, g_seats, g_exe);
    return true;
}

bool bc_captains_tick(u32 now_ms)
{
    if (!g_wanted) return false;
    if (g_running) {
        int code = -1;                        /* -1: ended by a signal */
#ifdef _WIN32
        DWORD said = 0;
        if (WaitForSingleObject(g_process, 0) != WAIT_OBJECT_0) return false;
        if (GetExitCodeProcess(g_process, &said)) code = (int)said;
        CloseHandle(g_process);
        g_process = NULL;
#else
        int status = 0;
        if (waitpid(g_pid, &status, WNOHANG) == 0) return false;
        if (WIFEXITED(status)) code = WEXITSTATUS(status);
#endif
        g_running = false;
        g_ended_ms = now_ms;
        TEL("captains.end", -1, TEL_N("code", code), TEL_N("stopped", 0));
        g_short_ends = now_ms - g_started_ms < SHORT_MS ? g_short_ends + 1 : 0;
        if (g_short_ends >= SHORT_MOST) {
            LOG_ERROR("captains", "The captains' program ended at once %d times in a row "
                      "(last: %d): the server goes on without captains. See " LOG_FILE,
                      SHORT_MOST, code);
            give_up();
            return true;
        }
        LOG_WARN("captains", "The captains' program ended (%d), starting it again in %u s",
                 code, AGAIN_MS / 1000u);
        return true;
    }
    if (now_ms - g_ended_ms < AGAIN_MS) return false;
    g_started_ms = now_ms;
    g_running = run();
    tell_start(true);
    if (!g_running) cannot_start();
    return false;
}

bool bc_captains_change(int seats)
{
    if (!g_known) return false;
    if (g_running) {
        TEL("captains.end", -1, TEL_N("stopped", 1));
        /* At once, not asked: nothing may wait here. */
#ifdef _WIN32
        TerminateProcess(g_process, 0);
        WaitForSingleObject(g_process, 2000);
        CloseHandle(g_process);
        g_process = NULL;
#else
        kill(g_pid, SIGKILL);
        waitpid(g_pid, NULL, 0);
#endif
        g_running = false;
    }
    g_wanted = false;
    if (!bc_captains_prepare(seats)) return false;
    return seats <= 0 || begin();
}

void bc_captains_stop(void)
{
    if (!g_wanted) return;
    g_wanted = false;
    if (!g_running) return;
    TEL("captains.end", -1, TEL_N("stopped", 1));    /* by the server, which is closing */
#ifdef _WIN32
    TerminateProcess(g_process, 0);
    WaitForSingleObject(g_process, 2000);
    CloseHandle(g_process);
    g_process = NULL;
#else
    kill(g_pid, SIGTERM);
    for (int i = 0; i < 200 && waitpid(g_pid, NULL, WNOHANG) == 0; i++) usleep(10000);
    if (waitpid(g_pid, NULL, WNOHANG) == 0) {
        kill(g_pid, SIGKILL);
        waitpid(g_pid, NULL, 0);
    }
#endif
    g_running = false;
}
