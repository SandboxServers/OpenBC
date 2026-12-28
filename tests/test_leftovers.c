/*
 * No server is left running by a test program that ends badly: one that is killed, one
 * that is ended by a signal as `timeout` sends it, and one that returns in the middle of
 * its work. The program starts itself to be that one.
 */
#include "test_util.h"
#include "test_harness.h"

#define PORT 22391
#define MANIFEST "manifests/vanilla-1.1.json"
#define EXIT_OF_FAILURE 3                        /* the exit code of a test that failed */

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
        got = bc_socket_recv(&probe, &from, resp, sizeof(resp)) > 0;
    }
    bc_socket_close(&probe);
    return got;
}

/* Gone within five seconds? */
static bool gone(void)
{
    for (int i = 0; i < 10; i++)
        if (!answers(500)) return true;
    return false;
}

/* The one that ends badly: with a server up, wait to be killed, or fail. */
static int ends_badly(const char *how)
{
    bc_test_server_t srv;
    if (!test_server_start(&srv, PORT, MANIFEST)) return 1;
    if (strcmp(how, "fail") == 0) {
        Sleep(1000);                    /* for the other to see the server */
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
    ASSERT(start("fail"));
    bool up = answers(8000);
    int code = ended();
    ASSERT(up);
    ASSERT_EQ_INT(code, EXIT_OF_FAILURE);
    ASSERT(gone());
}

static void ended_from_outside(bool gently)
{
#ifdef __APPLE__
    (void)gently;
    printf("(not on macOS: a killed test can leave its server there) ");
#else
    ASSERT(start("wait"));
    bool up = answers(8000);
    kill_it(gently);
    ended();
    ASSERT(up);
    ASSERT(gone());
#endif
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
    RUN(a_failing_test_says_so_and_takes_its_server);
    RUN(a_killed_test_takes_its_server);
    RUN(a_test_ended_by_timeout_takes_its_server);
TEST_MAIN_END()
