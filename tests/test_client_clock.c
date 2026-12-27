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

TEST(game_options_and_exit_code_pass_through)
{
    ASSERT_EQ_INT(launch("", "--exit-with \"4 2\""), 42);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--as-game") == 0) return as_game();
    if (argc == 3 && strcmp(argv[1], "--exit-with") == 0)
        return strcmp(argv[2], "4 2") == 0 ? 42 : 1;
    RUN(clocks_start_near_zero_and_keep_time);
    RUN(performance_counter_can_be_left_alone);
    RUN(game_options_and_exit_code_pass_through);
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
#endif
