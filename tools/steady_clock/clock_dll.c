/* Gives the program it is loaded into clocks that start near zero.
 *
 * Windows counts its clocks from boot. The stock client times each frame with the
 * performance counter, turned into a 32-bit float of seconds, which loses precision
 * as it grows: after 12 days up it moves in steps of 1/8 second and the game
 * stutters. A restart of Windows cures it; this does the same for one program.
 *
 * Only Windows' own functions are replaced, in this process's memory. Nothing of
 * the program itself is read or changed. */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

/* Not zero: programs use 0 for "never" */
#define START_MS 60000u

#ifndef _M_IX86
#ifndef __i386__
#error "The stock client is a 32-bit program: build this with a 32-bit compiler"
#endif
#endif

typedef BOOL (WINAPI *counter_fn)(LARGE_INTEGER *);

static ULONGLONG  g_tick_base;
static LONGLONG   g_count_base;
static LONGLONG   g_per_second;
static counter_fn g_read_counter;      /* ntdll's, which is never replaced */

static LONGLONG counts_since_start(void)
{
    LARGE_INTEGER now;
    g_read_counter(&now);
    return now.QuadPart - g_count_base;
}

static DWORD WINAPI steady_tick_count(void)
{
    return (DWORD)(GetTickCount64() - g_tick_base + START_MS);
}

static DWORD WINAPI steady_time(void)
{
    return (DWORD)(counts_since_start() * 1000 / g_per_second + START_MS);
}

static BOOL WINAPI steady_counter(LARGE_INTEGER *out)
{
    out->QuadPart = counts_since_start() + g_per_second * (START_MS / 1000);
    return TRUE;
}

/* Make a Windows function jump to ours */
static BOOL replace(const char *dll, const char *name, DWORD target)
{
    HMODULE mod = GetModuleHandleA(dll);
    FARPROC theirs = mod ? GetProcAddress(mod, name) : NULL;
    if (!theirs) return FALSE;
    /* Never the one we read the time with ourselves: it would call itself for ever */
    if (memcmp(&theirs, &g_read_counter, sizeof(theirs)) == 0) return FALSE;

    BYTE *at;
    memcpy(&at, &theirs, sizeof(at));

    BYTE jump[5] = { 0xE9 };
    DWORD distance = target - ((DWORD)(ULONG_PTR)at + sizeof(jump));
    memcpy(jump + 1, &distance, sizeof(distance));

    DWORD old;
    if (!VirtualProtect(at, sizeof(jump), PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    memcpy(at, jump, sizeof(jump));
    VirtualProtect(at, sizeof(jump), old, &old);
    return FlushInstructionCache(GetCurrentProcess(), at, sizeof(jump));
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);

    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    FARPROC raw = ntdll ? GetProcAddress(ntdll, "RtlQueryPerformanceCounter") : NULL;
    LARGE_INTEGER v;
    if (!raw || !QueryPerformanceFrequency(&v) || v.QuadPart <= 0) return FALSE;
    memcpy(&g_read_counter, &raw, sizeof(g_read_counter));
    g_per_second = v.QuadPart;
    g_read_counter(&v);
    g_count_base = v.QuadPart;
    g_tick_base = GetTickCount64();

    if (!replace("kernel32.dll", "GetTickCount", (DWORD)(ULONG_PTR)steady_tick_count)) return FALSE;
    if (!replace("winmm.dll", "timeGetTime", (DWORD)(ULONG_PTR)steady_time)) return FALSE;

    /* The one that cures the stutter. It can be left alone in case a graphics
     * driver compares it with times that come from outside the program. */
    char keep[4];
    if (GetEnvironmentVariableA("OPENBC_CLOCK_KEEP_QPC", keep, sizeof(keep)) != 1 &&
        !replace("kernel32.dll", "QueryPerformanceCounter", (DWORD)(ULONG_PTR)steady_counter))
        return FALSE;

    /* winmm must stay loaded: keep a real use of it in the import table */
    return timeGetTime() >= START_MS;
}
