/* Gives the program it is loaded into clocks that start near zero.
 *
 * Windows counts its clocks from boot. The stock client times each frame with the
 * performance counter, turned into a 32-bit float of seconds, which loses precision
 * as it grows: after 12 days up it moves in steps of 1/8 second and the game
 * stutters. A restart of Windows cures it; this does the same for one program.
 *
 * Only Windows' own functions are replaced, in this process's memory. Nothing of
 * the program itself is read or changed.
 *
 * For tests, OPENBC_GAME_ADDRESS names the one address of this PC the game uses, so
 * that Windows does not ask whether others may reach it. The search for games on the
 * local network then asks that address only and stays on this PC. OPENBC_GAME_PORT names
 * another port than 22101, which the game always uses, so that several servers can
 * run on one PC; the game goes on thinking it is 22101. These two do change the
 * program's table of Windows functions, in memory. */
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <string.h>

#include "no_draw.h"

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

/* --- Another port than the game's own --- */

#define GAME_PORT 22101

typedef int (WINAPI *bind_fn)(SOCKET, const struct sockaddr *, int);
typedef int (WINAPI *sendto_fn)(SOCKET, const char *, int, int,
                                const struct sockaddr *, int);
typedef int (WINAPI *recvfrom_fn)(SOCKET, char *, int, int, struct sockaddr *, int *);

static bind_fn     g_bind;
static sendto_fn   g_sendto;
static recvfrom_fn g_recvfrom;
static u_short     g_theirs, g_ours;      /* as they go over the wire */
static u_long      g_own;                 /* the address to use; 0 = every one */

/* The address with one port in place of another */
static struct sockaddr_in other_port(const struct sockaddr *addr, int len,
                                     u_short from, u_short to)
{
    struct sockaddr_in in;
    memset(&in, 0, sizeof(in));
    if (addr && len >= (int)sizeof(in)) memcpy(&in, addr, sizeof(in));
    if (in.sin_family == AF_INET && in.sin_port == from) in.sin_port = to;
    return in;
}

static int WINAPI bind_there(SOCKET s, const struct sockaddr *addr, int len)
{
    struct sockaddr_in in = other_port(addr, len, g_theirs, g_ours);
    if (in.sin_family == AF_INET && in.sin_addr.s_addr == INADDR_ANY)
        in.sin_addr.s_addr = g_own;
    return g_bind(s, (const struct sockaddr *)&in, sizeof(in));
}

static int WINAPI sendto_there(SOCKET s, const char *data, int size, int flags,
                               const struct sockaddr *addr, int len)
{
    if (g_own) {
        /* A client never asks for an address. Once a socket has one this does nothing. */
        struct sockaddr_in own;
        memset(&own, 0, sizeof(own));
        own.sin_family = AF_INET;
        own.sin_addr.s_addr = g_own;
        g_bind(s, (const struct sockaddr *)&own, sizeof(own));
    }
    struct sockaddr_in in = other_port(addr, len, g_theirs, g_ours);
    if (g_own && in.sin_family == AF_INET && in.sin_addr.s_addr == INADDR_BROADCAST)
        in.sin_addr.s_addr = g_own;
    return g_sendto(s, data, size, flags, (const struct sockaddr *)&in, sizeof(in));
}

static int WINAPI recvfrom_there(SOCKET s, char *data, int size, int flags,
                                 struct sockaddr *addr, int *len)
{
    int got = g_recvfrom(s, data, size, flags, addr, len);
    if (got >= 0 && addr && len && *len >= (int)sizeof(struct sockaddr_in)) {
        struct sockaddr_in in = other_port(addr, *len, g_ours, g_theirs);
        memcpy(addr, &in, sizeof(in));
    }
    return got;
}

/* Have the program call ours wherever it would have called theirs */
static BOOL redirect(FARPROC theirs, DWORD ours)
{
    const BYTE *base = (const BYTE *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS nt;
    memcpy(&dos, base, sizeof(dos));
    memcpy(&nt, base + dos.e_lfanew, sizeof(nt));
    DWORD at = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!theirs || !at) return FALSE;

    DWORD wanted;
    memcpy(&wanted, &theirs, sizeof(wanted));
    for (;; at += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
        IMAGE_IMPORT_DESCRIPTOR dll;
        memcpy(&dll, base + at, sizeof(dll));
        if (!dll.Name) return FALSE;
        for (DWORD entry = dll.FirstThunk;; entry += sizeof(DWORD)) {
            DWORD function, old;
            BYTE *place = (BYTE *)(ULONG_PTR)(base + entry);
            memcpy(&function, place, sizeof(function));
            if (!function) break;
            if (function != wanted) continue;
            if (!VirtualProtect(place, sizeof(ours), PAGE_READWRITE, &old)) return FALSE;
            memcpy(place, &ours, sizeof(ours));
            VirtualProtect(place, sizeof(ours), old, &old);
            return TRUE;
        }
    }
}

static BOOL use_other_port(void)
{
    char text[20];
    DWORD len = GetEnvironmentVariableA("OPENBC_GAME_ADDRESS", text, sizeof(text));
    if (len >= sizeof(text)) return FALSE;
    if (len) {
        g_own = inet_addr(text);
        if (g_own == INADDR_NONE) return FALSE;
    }
    len = GetEnvironmentVariableA("OPENBC_GAME_PORT", text, sizeof(text));
    if (len == 0 && !g_own) return TRUE;
    int port = len == 0 ? GAME_PORT : len < sizeof(text) ? atoi(text) : 0;
    HMODULE sockets = GetModuleHandleA("wsock32.dll");
    if (port < 1024 || port > 65535 || !sockets) return FALSE;
    g_theirs = (u_short)((GAME_PORT & 0xFF) << 8 | GAME_PORT >> 8);
    g_ours = (u_short)((port & 0xFF) << 8 | port >> 8);

    FARPROC theirs[3] = { GetProcAddress(sockets, "bind"),
                          GetProcAddress(sockets, "sendto"),
                          GetProcAddress(sockets, "recvfrom") };
    memcpy(&g_bind, &theirs[0], sizeof(g_bind));
    memcpy(&g_sendto, &theirs[1], sizeof(g_sendto));
    memcpy(&g_recvfrom, &theirs[2], sizeof(g_recvfrom));
    return redirect(theirs[0], (DWORD)(ULONG_PTR)bind_there) &&
           redirect(theirs[1], (DWORD)(ULONG_PTR)sendto_there) &&
           redirect(theirs[2], (DWORD)(ULONG_PTR)recvfrom_there);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    if (!use_no_draw()) return FALSE;

    /* For tests: how is the game with Windows' own clocks? */
    char own[4];
    if (GetEnvironmentVariableA("OPENBC_CLOCK_KEEP_ALL", own, sizeof(own)) == 1)
        return use_other_port();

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

    if (!use_other_port()) return FALSE;

    /* winmm must stay loaded: keep a real use of it in the import table */
    return timeGetTime() >= START_MS;
}
