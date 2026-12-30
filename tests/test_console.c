/* The owner's console: its answers never wait for whoever reads them, are shown at every
 * log level, and no player's name can write escape codes to the owner's terminal. */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/server_state.h"
#include "server_admin.h"
#include "server_console.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#endif

/* Standard output into a pipe nobody reads yet, and back. */
#ifdef _WIN32
static HANDLE g_read, g_write, g_kept;
static bool unread_begin(void)
{
    if (!CreatePipe(&g_read, &g_write, NULL, 4096)) return false;
    g_kept = GetStdHandle(STD_OUTPUT_HANDLE);
    return SetStdHandle(STD_OUTPUT_HANDLE, g_write);
}
static int unread_read(char *buf, int size)
{
    DWORD got = 0;
    if (!ReadFile(g_read, buf, (DWORD)size, &got, NULL)) return 0;
    return (int)got;
}
static void unread_end(void)
{
    SetStdHandle(STD_OUTPUT_HANDLE, g_kept);
    CloseHandle(g_write);
    CloseHandle(g_read);
}
#else
static int g_pipe[2], g_kept;
static bool unread_begin(void)
{
    fflush(stdout);
    if (pipe(g_pipe) != 0) return false;
    g_kept = dup(STDOUT_FILENO);
    return dup2(g_pipe[1], STDOUT_FILENO) >= 0;
}
static int unread_read(char *buf, int size)
{
    return (int)read(g_pipe[0], buf, (size_t)size);
}
static void unread_end(void)
{
    dup2(g_kept, STDOUT_FILENO);
    close(g_kept);
    close(g_pipe[0]);
    close(g_pipe[1]);
}
#endif

TEST(answers_wait_for_nobody_and_carry_no_escape_codes)
{
    static char got[1 << 19];
    size_t len = 0;
    bc_peer_t *peer = &g_peers.peers[1];
    peer->state = PEER_LOBBY;
    snprintf(peer->name, sizeof(peer->name), "\x1b[31mEvil\x9b\r");

    bc_log_init(LOG_WARN, NULL);        /* the answers show all the same */
    ASSERT(unread_begin());
    bc_log_threaded(true);
    u64 began = bc_us_now();
    bool listed = bc_console_do("players");
    for (int i = 0; i < 2000; i++) bc_console_do("help");     /* far more than a pipe holds */
    const bool unknown = !bc_console_do("kick N\x1b[2Jobody");
    LOG_WARN("t", "%s", "\xc3\xa9t\xc3\x9b \xe9t\xe9 \xc2\x9b\x85|");     /* letters stay, codes go */
    const bool last = !bc_console_do("kick Last");
    const u64 took = bc_us_now() - began;

    int n;
    while (len < sizeof(got) - 4097 && (n = unread_read(got + len, 4096)) > 0) {
        len += (size_t)n;
        got[len] = '\0';
        if (strstr(got, "called Last")) break;
    }
    bc_log_threaded(false);
    unread_end();

    size_t kept = 0;                    /* Windows ends its lines with \r\n */
    for (size_t i = 0; i < len; i++)
        if (!(got[i] == '\r' && got[i + 1] == '\n')) got[kept++] = got[i];
    got[kept] = '\0';

    ASSERT(listed && unknown && last);
    ASSERT(took < 2000000);             /* nobody was reading */
    ASSERT(strstr(got, "player ?[31mEvil??\n") != NULL);
    ASSERT(strstr(got, "no one player is called N?[2Jobody\n") != NULL);
    ASSERT(strstr(got, "called Last\n") != NULL);
    ASSERT(strstr(got, "\xc3\xa9t\xc3\x9b \xe9t\xe9 ") != NULL && strstr(got, "?|\n") != NULL);
    ASSERT(strstr(got, "\xc2\x9b") == NULL);
    ASSERT(strchr(got, 0x1b) == NULL && strchr(got, '\r') == NULL);

    ASSERT(bc_console_do("kick ?[31mEvil??"));             /* typed as it was shown */
    ASSERT_EQ_INT(peer->state, PEER_REFUSED);

    /* a space at the end is shown as what can be typed for it */
    peer->state = PEER_LOBBY;
    snprintf(peer->name, sizeof(peer->name), "Ali ce ");
    ASSERT(!bc_console_do("kick Ali ce "));
    ASSERT(bc_console_do("kick Ali ce_"));
}

/* An announced shutdown ends the server when its time is over, and not once called off. */
TEST(an_announced_shutdown_can_be_called_off)
{
    bc_log_init(LOG_WARN, NULL);
    g_running = true;
    ASSERT(!bc_console_do("shutdown soon") && !bc_console_do("shutdown -1") &&
           !bc_console_do("shutdown 3601") && !bc_console_do("shutdown cancel"));
    ASSERT(bc_console_do("shutdown 90 update"));
    bc_admin_tick(bc_ms_now() + 80000);
    ASSERT(g_running);
    ASSERT(bc_console_do("shutdown cancel"));
    bc_admin_tick(bc_ms_now() + 100000);
    ASSERT(g_running);
    ASSERT(bc_console_do("shutdown 5"));
    bc_admin_tick(bc_ms_now() + 4000);
    ASSERT(g_running);
    bc_admin_tick(bc_ms_now() + 5001);
    ASSERT(!g_running);
    g_running = true;
}

TEST(a_password_is_set_and_taken_off_and_not_logged)
{
    char logged[64];
    bc_log_init(LOG_WARN, NULL);
    ASSERT(bc_console_do("captains"));
    ASSERT(!bc_console_do("captains 99") && !bc_console_do("captains x"));
    ASSERT(!bc_console_do("captains 2"));        /* this program has no way to start any */
    ASSERT(bc_console_do("password"));
    ASSERT(bc_console_do("password Red Alert"));
    ASSERT(strcmp(g_password, "Red Alert") == 0 && g_info.password);
    ASSERT(!bc_console_do("password \xc3\xa9") && strcmp(g_password, "Red Alert") == 0);
    ASSERT(bc_console_do("password none"));
    ASSERT(g_password[0] == '\0' && !g_info.password);
    bc_admin_logged("  password Red Alert", logged, sizeof(logged));
    ASSERT(strcmp(logged, "password ...") == 0);
    bc_admin_logged("say password x", logged, sizeof(logged));
    ASSERT(strcmp(logged, "say password x") == 0);
}

TEST_MAIN_BEGIN()
    RUN(answers_wait_for_nobody_and_carry_no_escape_codes);
    RUN(an_announced_shutdown_can_be_called_off);
    RUN(a_password_is_set_and_taken_off_and_not_logged);
TEST_MAIN_END()
