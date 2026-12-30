/* ports: 22391 */
/*
 * No server is left running by a test program that ends badly: one that is killed, one
 * that is ended by a signal as `timeout` sends it, and one that returns in the middle of
 * its work. The program starts itself to be that one.
 */
#include "test_util.h"
#include "test_harness.h"
#ifndef _WIN32
#  include <errno.h>
#endif

#define PORT 22391
#define MANIFEST "manifests/vanilla-1.1.json"
#define EXIT_OF_FAILURE 3                        /* the exit code of a test that failed */
#define PID_FILE "test_leftovers.pid"           /* the server of the one that ends badly */

/* Does a server answer on the port, within the milliseconds? */
static bool answers(int ms)
{
    bc_socket_t probe;
    if (!bc_socket_open(&probe, 0)) return false;
    bc_addr_t to, from;
    to.ip = htonl(0x7F000001);
    to.port = htons(PORT);
    u8 resp[1500];
    bool got = false;
    for (int waited = 0; !got && waited < ms; waited += 100) {
        bc_socket_send(&probe, &to, (const u8 *)"\\status\\", 8);
        Sleep(100);
        while (!got && bc_socket_recv(&probe, &from, resp, sizeof(resp)) > 0)
            got = from.ip == to.ip && from.port == to.port;    /* not a stray packet */
    }
    bc_socket_close(&probe);
    return got;
}

/* A process that can be asked after when it has ended. */
#ifdef _WIN32
typedef HANDLE process_t;
#define NO_PROCESS NULL
static process_t watch(long pid)
{
    return OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
}

static bool ended_within(process_t p, int ms)
{
    return WaitForSingleObject(p, (DWORD)ms) == WAIT_OBJECT_0;
}
#else
typedef long process_t;
#define NO_PROCESS 0
static process_t watch(long pid)
{
    return kill((pid_t)pid, 0) == 0 ? pid : NO_PROCESS;
}

static bool over(process_t p)
{
#ifdef __linux__
    char path[64], line[512];
    snprintf(path, sizeof(path), "/proc/%ld/stat", p);
    FILE *f = fopen(path, "r");
    if (!f) return true;
    const char *state = fgets(line, sizeof(line), f) ? strrchr(line, ')') : NULL;
    bool dead = state && (state[2] == 'Z' || state[2] == 'X');
    fclose(f);
    return dead;                        /* ended and not yet collected */
#else
    return kill((pid_t)p, 0) != 0 && errno == ESRCH;
#endif
}

static bool ended_within(process_t p, int ms)
{
    for (int waited = 0; waited < ms; waited += 100) {
        if (over(p)) return true;
        Sleep(100);
    }
    return over(p);
}
#endif

/* The server the one that ends badly has started, once it says which. */
static process_t its_server(void)
{
    for (int i = 0; i < 80; i++) {
        long pid = 0;
        FILE *f = fopen(PID_FILE, "r");
        if (f) {
            bool read = fscanf(f, "%ld;", &pid) == 1;
            fclose(f);
            if (read && pid > 0) {
                process_t server = watch(pid);
                remove(PID_FILE);       /* the one that fails waits for this */
                return server;
            }
        }
        Sleep(100);
    }
    return NO_PROCESS;
}

/* Ended within five seconds, and its port free of it? Silence alone proves nothing: a
 * server that hangs is silent too. */
static bool gone(process_t server)
{
    bool over_now = ended_within(server, 5000);
#ifdef _WIN32
    CloseHandle(server);
#endif
    return over_now && !answers(500);
}

/* The one that ends badly: with a server up, wait to be killed, or fail. */
static int ends_badly(const char *how)
{
    bc_test_server_t srv;
    if (strcmp(how, "sleep") == 0) {    /* no server: only there, and silent */
        Sleep(60000);
        return 1;
    }
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    FILE *f = fopen(PID_FILE, "w");
    if (!f) return 1;
#ifdef _WIN32
    fprintf(f, "%ld;", (long)srv.pi.dwProcessId);
#else
    fprintf(f, "%ld;", (long)srv.pid);
#endif
    fclose(f);
    if (strcmp(how, "fail") == 0) {
        for (int i = 0; i < 200; i++) { /* until the other has seen the server */
            f = fopen(PID_FILE, "r");
            if (!f) break;
            fclose(f);
            Sleep(100);
        }
        return EXIT_OF_FAILURE;
    }
    Sleep(60000);
    return 1;
}

#ifdef _WIN32
static PROCESS_INFORMATION g_child;

static bool start(const char *how)
{
    char self[MAX_PATH], cmd[MAX_PATH + 32];
    if (!GetModuleFileNameA(NULL, self, sizeof(self))) return false;
    snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, how);
    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    return CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &g_child);
}

static void kill_it(bool gently)
{
    (void)gently;                       /* Windows knows one way */
    TerminateProcess(g_child.hProcess, 1);
}

static int ended(void)
{
    DWORD code = 0;
    WaitForSingleObject(g_child.hProcess, 30000);
    GetExitCodeProcess(g_child.hProcess, &code);
    CloseHandle(g_child.hThread);
    CloseHandle(g_child.hProcess);
    return (int)code;
}
#else
static pid_t g_child;
static const char *g_self;

static bool start(const char *how)
{
    g_child = fork();
    if (g_child == 0) {
        execl(g_self, g_self, how, (char *)NULL);
        _exit(1);
    }
    return g_child > 0;
}

static void kill_it(bool gently)
{
    kill(g_child, gently ? SIGTERM : SIGKILL);
}

static int ended(void)
{
    int status = 0;
    waitpid(g_child, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
#endif

TEST(a_failing_test_says_so_and_takes_its_server)
{
    remove(PID_FILE);
    ASSERT(start("fail"));
    bool up = answers(8000);
    process_t server = its_server();
    int code = ended();
    ASSERT(up);
    ASSERT(server != NO_PROCESS);
    ASSERT_EQ_INT(code, EXIT_OF_FAILURE);
    ASSERT(gone(server));
}

static void ended_from_outside(bool gently)
{
    remove(PID_FILE);
    ASSERT(start("wait"));
    bool up = answers(8000);
    process_t server = its_server();
    kill_it(gently);
    ended();
    ASSERT(up);
    ASSERT(server != NO_PROCESS);
    ASSERT(gone(server));
}

TEST(a_silent_process_is_not_taken_for_gone)
{
    ASSERT(start("sleep"));
#ifdef _WIN32
    process_t it = watch((long)g_child.dwProcessId);
#else
    process_t it = watch((long)g_child);
#endif
    bool taken = it != NO_PROCESS && ended_within(it, 500);
    bool silent = !answers(500);
#ifdef _WIN32
    if (it != NO_PROCESS) CloseHandle(it);
#endif
    kill_it(false);
    ended();
    ASSERT(it != NO_PROCESS);
    ASSERT(silent);
    ASSERT(!taken);
}

TEST(a_killed_test_takes_its_server)
{
    ended_from_outside(false);
}

TEST(a_test_ended_by_timeout_takes_its_server)
{
    ended_from_outside(true);
}

int main(int argc, char **argv)
{
    bc_net_init();
    if (argc > 1) return ends_badly(argv[1]);
#ifndef _WIN32
    g_self = argv[0];
#endif
    printf("Running %s\n", __FILE__);
    RUN(a_silent_process_is_not_taken_for_gone);
    RUN(a_failing_test_says_so_and_takes_its_server);
    RUN(a_killed_test_takes_its_server);
    RUN(a_test_ended_by_timeout_takes_its_server);
TEST_MAIN_END()
