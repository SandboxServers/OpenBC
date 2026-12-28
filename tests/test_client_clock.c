/* The launcher for the stock client (tools/steady_clock): a program started by it
 * sees clocks that begin near zero and run at the right speed. This program plays
 * the game's part itself, started with "--as-game". */
#include "test_util.h"

#ifndef _WIN32
TEST(launcher_is_for_windows_only)
{
    printf("(the stock client only runs on Windows: nothing to check here) ");
}

TEST_MAIN_BEGIN()
    RUN(launcher_is_for_windows_only);
TEST_MAIN_END()
#else
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <stdbool.h>

enum { TICK = 1, TIME = 2, COUNTER = 4 };

static bool near_start(double ms) { return ms >= 60000.0 && ms < 75000.0; }
static bool half_second(double ms) { return ms > 450.0 && ms < 900.0; }

static double counter_ms(void)
{
    LARGE_INTEGER now, per_second;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&per_second);
    return (double)now.QuadPart * 1000.0 / (double)per_second.QuadPart;
}

/* Exit code: which clocks were given a new start; 99 if one runs at a wrong speed */
static int as_game(void)
{
    double tick = GetTickCount(), time = timeGetTime(), counter = counter_ms();
    int fresh = (near_start(tick) ? TICK : 0) | (near_start(time) ? TIME : 0) |
                (near_start(counter) ? COUNTER : 0);
    Sleep(500);
    if (!half_second(GetTickCount() - tick) || !half_second(timeGetTime() - time) ||
        !half_second(counter_ms() - counter)) return 99;
    return fresh;
}

/* Opens the game's port and talks to itself there, and says which one it really was */
static int as_server(void)
{
    WSADATA data;
    struct sockaddr_in addr, from;
    int len = sizeof(addr), from_len = sizeof(from);
    char text[4] = "";
    if (WSAStartup(MAKEWORD(1, 1), &data) != 0) return 1;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(22101);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    struct sockaddr_in game = addr;
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) != 0) return 2;
    if (getsockname(s, (struct sockaddr *)&addr, &len) != 0) return 3;
    if (sendto(s, "hey", 3, 0, (struct sockaddr *)&game, sizeof(game)) != 3) return 4;
    if (recvfrom(s, text, sizeof(text), 0, (struct sockaddr *)&from, &from_len) != 3)
        return 5;
    if (from.sin_port != htons(22101)) return 6;    /* the game knows no other */

    /* A client, which asks for no address, has the one it was given. */
    SOCKET client = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    len = sizeof(from);
    if (sendto(client, "hey", 3, 0, (struct sockaddr *)&game, sizeof(game)) != 3) return 7;
    if (getsockname(client, (struct sockaddr *)&from, &len) != 0) return 8;
    if (from.sin_addr.s_addr != inet_addr("127.0.0.2")) return 9;

    /* A search of the whole network asks this PC only. */
    SOCKET here = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    DWORD wait = 2000;
    struct sockaddr_in any = game, all = game;
    any.sin_addr.s_addr = htonl(INADDR_ANY);
    all.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    if (bind(here, (struct sockaddr *)&any, sizeof(any)) != 0) return 10;
    setsockopt(here, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, sizeof(wait));
    if (sendto(client, "all", 3, 0, (struct sockaddr *)&all, sizeof(all)) != 3) return 11;
    if (recvfrom(here, text, sizeof(text), 0, NULL, NULL) != 3) return 12;
    return ntohs(addr.sin_port);
}

static int launch(const char *options, const char *game_options)
{
    static char self[MAX_PATH], folder[MAX_PATH], command[4 * MAX_PATH];
    GetModuleFileNameA(NULL, self, sizeof(self));
    snprintf(folder, sizeof(folder), "%s", self);
    *strrchr(folder, '\\') = '\0';
    snprintf(command, sizeof(command), "\"%s\\..\\openbc-play.exe\" %s \"%s\" %s",
             folder, options, self, game_options);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return -1;
    DWORD code = 98;
    WaitForSingleObject(pi.hProcess, 30000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}

TEST(clocks_start_near_zero_and_keep_time)
{
    ASSERT_EQ_INT(launch("", "--as-game"), TICK | TIME | COUNTER);
}

TEST(performance_counter_can_be_left_alone)
{
    int fresh = launch("--keep-qpc", "--as-game");
    ASSERT_EQ_INT(fresh & (TICK | TIME), TICK | TIME);
    ASSERT(fresh != 99 && fresh != 98);
}

TEST(all_clocks_can_be_left_alone)
{
    SetEnvironmentVariableA("OPENBC_CLOCK_KEEP_ALL", "1");
    int fresh = launch("", "--as-game");
    SetEnvironmentVariableA("OPENBC_CLOCK_KEEP_ALL", NULL);
    ASSERT_EQ_INT(fresh, 0);
}

TEST(game_options_and_exit_code_pass_through)
{
    ASSERT_EQ_INT(launch("", "--exit-with \"4 2\""), 42);
}

TEST(the_game_can_have_another_port)
{
    SetEnvironmentVariableA("OPENBC_GAME_PORT", "39301");
    SetEnvironmentVariableA("OPENBC_GAME_ADDRESS", "127.0.0.2");
    int port = launch("", "--as-server");
    SetEnvironmentVariableA("OPENBC_GAME_PORT", NULL);
    SetEnvironmentVariableA("OPENBC_GAME_ADDRESS", NULL);
    ASSERT_EQ_INT(port, 39301);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--as-game") == 0) return as_game();
    if (argc == 2 && strcmp(argv[1], "--as-server") == 0) return as_server();
    if (argc == 3 && strcmp(argv[1], "--exit-with") == 0)
        return strcmp(argv[2], "4 2") == 0 ? 42 : 1;
    RUN(clocks_start_near_zero_and_keep_time);
    RUN(performance_counter_can_be_left_alone);
    RUN(all_clocks_can_be_left_alone);
    RUN(game_options_and_exit_code_pass_through);
    RUN(the_game_can_have_another_port);
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
#endif
