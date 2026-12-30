/* The launcher for the stock client (tools/steady_clock): a program started by it
 * sees clocks that begin near zero and run at the right speed, and with
 * OPENBC_NO_DRAW a DirectDraw that draws nothing. This program plays the game's
 * part itself, started with "--as-game" and the like. */
#include "test_util.h"
#include "../tools/steady_clock/game_start.h"

TEST(a_start_is_taken_only_within_its_bounds)
{
    ASSERT_EQ_INT(openbc_game_start(NULL), 60000);
    ASSERT_EQ_INT(openbc_game_start(""), 60000);
    ASSERT_EQ_INT(openbc_game_start("60000"), 60000);
    ASSERT_EQ_INT(openbc_game_start("412345"), 412345);
    ASSERT_EQ_INT(openbc_game_start("600000"), 600000);
    ASSERT_EQ_INT(openbc_game_start("59999"), 60000);
    ASSERT_EQ_INT(openbc_game_start("600001"), 60000);
    ASSERT_EQ_INT(openbc_game_start("99999999999999999999"), 60000);
    ASSERT_EQ_INT(openbc_game_start("-90000"), 60000);
    ASSERT_EQ_INT(openbc_game_start("90000ms"), 60000);
}

#ifndef _WIN32
TEST(launcher_is_for_windows_only)
{
    printf("(the stock client only runs on Windows: nothing to check here) ");
}

TEST_MAIN_BEGIN()
    RUN(a_start_is_taken_only_within_its_bounds);
    RUN(launcher_is_for_windows_only);
TEST_MAIN_END()
#else
#define CINTERFACE
#define COBJMACROS
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <d3d.h>
#include <ras.h>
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

/* 0 if every clock begins at about OPENBC_GAME_START */
static int as_late_game(void)
{
    double at = atof(getenv("OPENBC_GAME_START"));
    double clocks[3] = { GetTickCount(), timeGetTime(), counter_ms() };
    for (int i = 0; i < 3; i++)
        if (clocks[i] < at || clocks[i] >= at + 15000.0) return i + 1;
    return 0;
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

static unsigned long long wall_ms(void)
{
    SYSTEMTIME now;
    FILETIME at;
    GetSystemTime(&now);
    SystemTimeToFileTime(&now, &at);
    return ((unsigned long long)at.dwHighDateTime << 32 | at.dwLowDateTime) / 10000;
}

/* Run at four times the speed: all clocks, the date among them, and Sleep agree with
 * each other and are four times as fast as ntdll's, which is left alone */
static int as_fast_game(void)
{
    typedef BOOL (WINAPI *counter_fn)(LARGE_INTEGER *);
    counter_fn read;
    FARPROC raw = GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlQueryPerformanceCounter");
    memcpy(&read, &raw, sizeof(read));
    LARGE_INTEGER per_second, before, after;
    QueryPerformanceFrequency(&per_second);
    read(&before);
    double tick = GetTickCount(), time = timeGetTime(), counter = counter_ms();
    unsigned long long date = wall_ms();
    Sleep(2000);                                /* a quarter of that in real time */
    double by_tick = GetTickCount() - tick, by_time = timeGetTime() - time;
    double by_counter = counter_ms() - counter, by_date = (double)(wall_ms() - date);
    read(&after);
    double real = (double)(after.QuadPart - before.QuadPart) * 1000.0 /
                  (double)per_second.QuadPart;
    if (real < 450.0 || real > 900.0) return 1;                 /* Sleep */
    double want = real * 4.0;
    if (by_tick < want - 200 || by_tick > want + 200) return 2;
    if (by_time < want - 200 || by_time > want + 200) return 3;
    if (by_counter < want - 200 || by_counter > want + 200) return 4;
    if (by_date < want - 200 || by_date > want + 200) return 5;
    return 0;
}

static char g_driver[64];

static BOOL WINAPI note_driver(GUID *guid, LPSTR description, LPSTR name, LPVOID context)
{
    (void)guid;
    (void)name;
    (void)context;
    snprintf(g_driver, sizeof(g_driver), "%s", description);
    return DDENUMRET_OK;
}

/* Takes the renderer's steps on the stand-in; 0, or the step that failed */
static int as_renderer(void)
{
    typedef HRESULT (WINAPI *create_fn)(GUID *, void **, REFIID, IUnknown *);
    DirectDrawEnumerateA(note_driver, NULL);
    if (strcmp(g_driver, "OpenBC no drawing") != 0) return 1;

    FARPROC found = GetProcAddress(GetModuleHandleA("ddraw.dll"), "DirectDrawCreateEx");
    create_fn create;
    memcpy(&create, &found, sizeof(create));
    IDirectDraw7 *dd;
    IDirect3D7 *d3d;
    if (create(NULL, (void **)&dd, &IID_IDirectDraw7, NULL) != DD_OK) return 2;
    if (IDirectDraw7_QueryInterface(dd, &IID_IDirect3D7, (void **)&d3d) != DD_OK) return 3;

    DDSURFACEDESC2 desc;
    IDirectDrawSurface7 *screen, *back;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (IDirectDraw7_CreateSurface(dd, &desc, &screen, NULL) != DD_OK) return 4;
    desc.dwFlags |= DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE;
    desc.dwWidth = 800;
    desc.dwHeight = 600;
    if (IDirectDraw7_CreateSurface(dd, &desc, &back, NULL) != DD_OK) return 5;

    DDSURFACEDESC2 locked;
    locked.dwSize = sizeof(locked);
    if (IDirectDrawSurface7_Lock(back, NULL, &locked, 0, NULL) != DD_OK) return 6;
    memset(locked.lpSurface, 0xAB, (size_t)locked.lPitch * locked.dwHeight);
    IDirectDrawSurface7_Unlock(back, NULL);

    IDirect3DDevice7 *device;
    if (IDirect3D7_CreateDevice(d3d, &IID_IDirect3DTnLHalDevice, back, &device) != D3D_OK)
        return 7;
    D3DVERTEXBUFFERDESC vertices = { sizeof(vertices), 0, D3DFVF_XYZ | D3DFVF_NORMAL, 100 };
    IDirect3DVertexBuffer7 *buffer;
    void *data;
    DWORD size;
    if (IDirect3D7_CreateVertexBuffer(d3d, &vertices, &buffer, 0) != D3D_OK) return 8;
    if (IDirect3DVertexBuffer7_Lock(buffer, 0, &data, &size) != D3D_OK || size != 2400) return 9;
    memset(data, 0, size);
    IDirect3DVertexBuffer7_Release(buffer);
    IDirect3DDevice7_Release(device);

    /* 33 pictures at 64 a second take half a second */
    MSG msg;
    DWORD began = GetTickCount();
    for (int i = 0; i < 33; i++) {
        PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE);
        IDirectDrawSurface7_Blt(screen, NULL, back, NULL, DDBLT_WAIT, NULL);
    }
    DWORD took = GetTickCount() - began;
    if (took < 450 || took > 900) return 10;
    IDirectDrawSurface7_Release(back);
    IDirectDrawSurface7_Release(screen);
    return 0;
}

/* Asks for a dial-up connection the way the game does: 0 when one is connected */
static int as_dialling_game(void)
{
    typedef DWORD (APIENTRY *lines_fn)(LPRASCONNA, LPDWORD, LPDWORD);
    typedef DWORD (APIENTRY *status_fn)(HRASCONN, LPRASCONNSTATUSA);
    HMODULE ras = LoadLibraryA("RASAPI32.DLL");
    if (!ras) return 2;
    FARPROC found[2] = { GetProcAddress(ras, "RasEnumConnectionsA"),
                         GetProcAddress(ras, "RasGetConnectStatusA") };
    lines_fn lines;
    status_fn state;
    memcpy(&lines, &found[0], sizeof(lines));
    memcpy(&state, &found[1], sizeof(state));
    RASCONNA line;
    DWORD bytes = sizeof(line), count = 0;
    memset(&line, 0, sizeof(line));
    line.dwSize = sizeof(line);
    if (lines(&line, &bytes, &count) != 0) return 3;
    for (DWORD i = 0; i < count && i < 1; i++) {
        RASCONNSTATUSA status;
        memset(&status, 0, sizeof(status));
        status.dwSize = sizeof(status);
        if (state(line.hrasconn, &status) == 0 && status.dwError == 0 &&
            status.rasconnstate == RASCS_Connected)
            return 0;
    }
    return 1;
}

/* PYTHONPATH of a game with the music fix: our scripts folder, then what it had */
static int as_cured_game(void)
{
    static char path[4 * MAX_PATH];
    DWORD len = GetEnvironmentVariableA("PYTHONPATH", path, sizeof(path));
    if (len == 0 || len >= sizeof(path)) return 2;
    char *had = strchr(path, ';');
    if (!had || strcmp(had + 1, "C:\\theirs") != 0) return 3;
    *had = '\0';
    char *name = strrchr(path, '\\');
    if (!name || strcmp(name + 1, "openbc-scripts") != 0) return 4;
    char site[4 * MAX_PATH + 16];
    snprintf(site, sizeof(site), "%s\\site.py", path);
    return GetFileAttributesA(site) == INVALID_FILE_ATTRIBUTES ? 5 : 0;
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

TEST(a_game_can_be_given_another_start)
{
    SetEnvironmentVariableA("OPENBC_GAME_START", "412345");
    int result = launch("", "--as-late-game");
    SetEnvironmentVariableA("OPENBC_GAME_START", NULL);
    ASSERT_EQ_INT(result, 0);
    SetEnvironmentVariableA("OPENBC_GAME_START", "700000");     /* too late: as none */
    result = launch("", "--as-game");
    SetEnvironmentVariableA("OPENBC_GAME_START", NULL);
    ASSERT_EQ_INT(result, TICK | TIME | COUNTER);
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

TEST(the_music_fix_is_given_to_the_games_python)
{
    SetEnvironmentVariableA("PYTHONPATH", "C:\\theirs");
    int flag = launch("--music-fix", "--as-cured-game");
    int both = launch("--keep-qpc --music-fix", "--as-cured-game");
    SetEnvironmentVariableA("OPENBC_MUSIC_FIX", "1");
    int variable = launch("", "--as-cured-game");
    SetEnvironmentVariableA("OPENBC_MUSIC_FIX", NULL);
    int off = launch("", "--as-cured-game");
    SetEnvironmentVariableA("PYTHONPATH", NULL);
    ASSERT_EQ_INT(flag, 0);
    ASSERT_EQ_INT(both, 0);
    ASSERT_EQ_INT(variable, 0);
    ASSERT_EQ_INT(off, 3);      /* what it had, and nothing of ours */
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

TEST(game_time_can_run_faster_than_real_time)
{
    char epoch[24];
    snprintf(epoch, sizeof(epoch), "%llu", wall_ms() - 11644473600000ULL);
    SetEnvironmentVariableA("OPENBC_GAME_SPEED", "4");
    SetEnvironmentVariableA("OPENBC_GAME_EPOCH", epoch);
    int result = launch("", "--as-fast-game");
    SetEnvironmentVariableA("OPENBC_GAME_SPEED", NULL);
    SetEnvironmentVariableA("OPENBC_GAME_EPOCH", NULL);
    ASSERT_EQ_INT(result, 0);
}

TEST(the_game_can_run_without_drawing)
{
    SetEnvironmentVariableA("OPENBC_NO_DRAW", "64");
    int step = launch("", "--as-renderer");
    SetEnvironmentVariableA("OPENBC_NO_DRAW", NULL);
    ASSERT_EQ_INT(step, 0);
}

TEST(the_game_can_be_told_it_is_on_a_modem)
{
    SetEnvironmentVariableA("OPENBC_GAME_MODEM", "1");
    int on = launch("", "--as-dialling-game");
    SetEnvironmentVariableA("OPENBC_GAME_MODEM", NULL);
    ASSERT_EQ_INT(on, 0);
    ASSERT(launch("", "--as-dialling-game") != 0);     /* this PC has no modem */
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--as-dialling-game") == 0) return as_dialling_game();
    if (argc == 2 && strcmp(argv[1], "--as-renderer") == 0) return as_renderer();
    if (argc == 2 && strcmp(argv[1], "--as-cured-game") == 0) return as_cured_game();
    if (argc == 2 && strcmp(argv[1], "--as-game") == 0) return as_game();
    if (argc == 2 && strcmp(argv[1], "--as-fast-game") == 0) return as_fast_game();
    if (argc == 2 && strcmp(argv[1], "--as-late-game") == 0) return as_late_game();
    if (argc == 2 && strcmp(argv[1], "--as-server") == 0) return as_server();
    if (argc == 3 && strcmp(argv[1], "--exit-with") == 0)
        return strcmp(argv[2], "4 2") == 0 ? 42 : 1;
    RUN(a_start_is_taken_only_within_its_bounds);
    RUN(clocks_start_near_zero_and_keep_time);
    RUN(a_game_can_be_given_another_start);
    RUN(performance_counter_can_be_left_alone);
    RUN(all_clocks_can_be_left_alone);
    RUN(the_music_fix_is_given_to_the_games_python);
    RUN(game_options_and_exit_code_pass_through);
    RUN(the_game_can_have_another_port);
    RUN(the_game_can_run_without_drawing);
    RUN(game_time_can_run_faster_than_real_time);
    RUN(the_game_can_be_told_it_is_on_a_modem);
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
#endif
