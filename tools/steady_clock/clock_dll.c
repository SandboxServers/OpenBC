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
 * program's table of Windows functions, in memory.
 *
 * OPENBC_GAME_START, in milliseconds, begins the game's clocks there instead of at
 * 60000 (game_start.h): games that begin elsewhere draw their random numbers elsewhere.
 *
 * OPENBC_PACKET_LOG names a file that every datagram the game sends and gets is added to:
 * microseconds since 1970 (real time), the game's own milliseconds, '>' or '<', the other
 * end, the length and the bytes in hex, tabs between. It holds addresses: keep it on the
 * machine. Off unless named.
 *
 * OPENBC_GAME_MODEM=1 has the game believe the PC is on a dial-up connection: the two
 * functions of rasapi32 it asks with answer with one connected line. There is no modem
 * to have, and the game tells the others which it is on. */
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <ras.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_start.h"
#include "no_draw.h"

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

static int        g_speed = 1;        /* OPENBC_GAME_SPEED: game seconds to a real one */
static unsigned   g_start = GAME_START_MS;    /* OPENBC_GAME_START, see game_start.h */

static LONGLONG counts_since_start(void)
{
    LARGE_INTEGER now;
    g_read_counter(&now);
    return (now.QuadPart - g_count_base) * g_speed;
}

static DWORD WINAPI steady_tick_count(void)
{
    if (g_speed != 1) return (DWORD)(counts_since_start() * 1000 / g_per_second + g_start);
    return (DWORD)(GetTickCount64() - g_tick_base + g_start);
}

static DWORD WINAPI steady_time(void)
{
    return (DWORD)(counts_since_start() * 1000 / g_per_second + g_start);
}

static BOOL WINAPI steady_counter(LARGE_INTEGER *out)
{
    out->QuadPart = counts_since_start() + g_per_second * g_start / 1000;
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
static u_long      g_search;              /* where a search for games goes */

/* --- What goes over the wire --- */

static HANDLE g_packets = INVALID_HANDLE_VALUE;
static void (WINAPI *g_now)(FILETIME *) = GetSystemTimeAsFileTime;

static void open_packet_log(void)
{
    char path[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("OPENBC_PACKET_LOG", path, sizeof(path));
    if (len == 0 || len >= sizeof(path)) return;
    /* Appending: every write goes to the end as one, and is the system's at once, so
     * nothing is lost when the game is ended and nothing waits for the disk. */
    g_packets = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
    FARPROC precise = GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                     "GetSystemTimePreciseAsFileTime");
    if (precise) memcpy(&g_now, &precise, sizeof(g_now));
}

static void packet(char way, const char *data, int size, const struct sockaddr *addr, int len)
{
    static const char digits[] = "0123456789ABCDEF";
    if (g_packets == INVALID_HANDLE_VALUE || size <= 0 || size > 2048) return;

    DWORD error = GetLastError();       /* the game may ask for it after the call */
    struct sockaddr_in in;
    memset(&in, 0, sizeof(in));
    if (addr && len >= (int)sizeof(in)) memcpy(&in, addr, sizeof(in));
    const unsigned char *a = (const unsigned char *)&in.sin_addr;
    const unsigned char *p = (const unsigned char *)&in.sin_port;

    FILETIME now;
    g_now(&now);
    ULONGLONG us = ((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) / 10 -
                   11644473600000000ULL;
    char line[4352];
    int at = snprintf(line, 160, "%lu%06lu\t%lu\t%c\t%u.%u.%u.%u:%u\t%d\t",
                      (unsigned long)(us / 1000000u), (unsigned long)(us % 1000000u),
                      (unsigned long)timeGetTime(), way, a[0], a[1], a[2], a[3],
                      (unsigned)(p[0] << 8 | p[1]), size);
    for (int i = 0; i < size; i++) {
        unsigned char byte = (unsigned char)data[i];
        line[at++] = digits[byte >> 4];
        line[at++] = digits[byte & 15];
    }
    line[at++] = '\n';
    DWORD wrote;
    WriteFile(g_packets, line, (DWORD)at, &wrote, NULL);
    SetLastError(error);
}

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
        in.sin_addr.s_addr = g_search;
    packet('>', data, size, addr, len);      /* as the game means it */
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
    packet('<', data, got, addr, len ? *len : 0);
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

/* --- Game time that runs faster than real time --- */

/* The date, too: the test's runner reads the same clock, from the same start
 * (OPENBC_GAME_EPOCH, milliseconds since 1970). See tools/game_clock.py. */
#define UNIX_EPOCH 116444736000000000ULL     /* 1970 as a FILETIME */

static void (WINAPI *g_file_time)(FILETIME *);
static ULONGLONG g_epoch;                    /* FILETIME units */

static void WINAPI fast_file_time(FILETIME *out)
{
    FILETIME real;
    g_file_time(&real);
    ULONGLONG now = (ULONGLONG)real.dwHighDateTime << 32 | real.dwLowDateTime;
    now = g_epoch + (now - g_epoch) * (ULONGLONG)g_speed;
    out->dwLowDateTime = (DWORD)now;
    out->dwHighDateTime = (DWORD)(now >> 32);
}

static void WINAPI fast_system_time(SYSTEMTIME *out)
{
    FILETIME now;
    fast_file_time(&now);
    FileTimeToSystemTime(&now, out);
}

static void WINAPI fast_local_time(SYSTEMTIME *out)
{
    FILETIME now, local;
    fast_file_time(&now);
    FileTimeToLocalFileTime(&now, &local);
    FileTimeToSystemTime(&local, out);
}

static void (WINAPI *g_sleep)(DWORD);

static void WINAPI fast_sleep(DWORD ms)
{
    if (ms && ms != INFINITE) ms = ms > (DWORD)g_speed ? ms / (DWORD)g_speed : 1;
    g_sleep(ms);
}

/* Speed up what the program itself asks; a function it does not use is passed by */
static BOOL use_game_speed(void)
{
    char text[24];
    DWORD len = GetEnvironmentVariableA("OPENBC_GAME_EPOCH", text, sizeof(text));
    if (len == 0 || len >= sizeof(text)) return FALSE;
    g_epoch = strtoull(text, NULL, 10) * 10000 + UNIX_EPOCH;

    HMODULE kernel = GetModuleHandleA("kernel32.dll");
    FARPROC theirs[4] = { GetProcAddress(kernel, "GetSystemTimeAsFileTime"),
                          GetProcAddress(kernel, "GetSystemTime"),
                          GetProcAddress(kernel, "GetLocalTime"),
                          GetProcAddress(kernel, "Sleep") };
    memcpy(&g_file_time, &theirs[0], sizeof(g_file_time));
    memcpy(&g_sleep, &theirs[3], sizeof(g_sleep));
    redirect(theirs[0], (DWORD)(ULONG_PTR)fast_file_time);
    redirect(theirs[1], (DWORD)(ULONG_PTR)fast_system_time);
    redirect(theirs[2], (DWORD)(ULONG_PTR)fast_local_time);
    redirect(theirs[3], (DWORD)(ULONG_PTR)fast_sleep);
    return TRUE;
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
    /* OPENBC_GAME_SEARCH: a server at another address of this PC than the game's own. */
    g_search = g_own;
    len = GetEnvironmentVariableA("OPENBC_GAME_SEARCH", text, sizeof(text));
    if (len >= sizeof(text)) return FALSE;
    if (len) {
        g_search = inet_addr(text);
        if (g_search == INADDR_NONE) return FALSE;
    }
    len = GetEnvironmentVariableA("OPENBC_GAME_PORT", text, sizeof(text));
    open_packet_log();
    if (len == 0 && !g_own && g_packets == INVALID_HANDLE_VALUE) return TRUE;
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

/* --- A dial-up connection where there is none --- */

#define FAKE_LINE ((HRASCONN)(ULONG_PTR)0x0BC0DEu)

typedef DWORD (APIENTRY *lines_fn)(LPRASCONNA, LPDWORD, LPDWORD);

/* Never called: it has rasapi32 loaded with us, so it is there to be changed */
static volatile lines_fn g_keep_rasapi = RasEnumConnectionsA;

static DWORD APIENTRY one_line(LPRASCONNA lines, LPDWORD bytes, LPDWORD count)
{
    if (!bytes || !count) return ERROR_INVALID_PARAMETER;
    *count = 1;
    if (!lines || *bytes < sizeof(lines->dwSize) + sizeof(lines->hrasconn))
        return ERROR_INSUFFICIENT_BUFFER;
    lines->hrasconn = FAKE_LINE;
    return 0;
}

static DWORD APIENTRY line_connected(HRASCONN line, LPRASCONNSTATUSA status)
{
    if (line != FAKE_LINE || !status) return ERROR_INVALID_HANDLE;
    status->rasconnstate = RASCS_Connected;
    status->dwError = 0;
    return 0;
}

static BOOL use_modem(void)
{
    char text[2];
    if (GetEnvironmentVariableA("OPENBC_GAME_MODEM", text, sizeof(text)) != 1 ||
        text[0] != '1')
        return TRUE;
    return g_keep_rasapi != NULL &&
           replace("rasapi32.dll", "RasEnumConnectionsA", (DWORD)(ULONG_PTR)one_line) &&
           replace("rasapi32.dll", "RasGetConnectStatusA", (DWORD)(ULONG_PTR)line_connected);
}

/* For tests: beside the frame log, a .crash file with what an access violation was at:
 * the game's own report can stop after its first line. The first ones only, as a program
 * may handle some itself. */
static WCHAR g_crash_path[MAX_PATH + 8];

static int where(char *out, int room, DWORD address)
{
    MEMORY_BASIC_INFORMATION m;
    char name[MAX_PATH];
    if (!VirtualQuery((const void *)(ULONG_PTR)address, &m, sizeof(m)) ||
        m.Type != MEM_IMAGE ||
        !GetModuleFileNameA((HMODULE)m.AllocationBase, name, sizeof(name)))
        return snprintf(out, (size_t)room, "%08lX", (unsigned long)address);
    const char *base = strrchr(name, '\\');
    return snprintf(out, (size_t)room, "%08lX=%s+%lX", (unsigned long)address,
                    base ? base + 1 : name,
                    (unsigned long)(address - (DWORD)(ULONG_PTR)m.AllocationBase));
}

static LONG CALLBACK note_crash(EXCEPTION_POINTERS *info)
{
    static LONG noted;
    const EXCEPTION_RECORD *r = info->ExceptionRecord;
    const CONTEXT *c = info->ContextRecord;
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || InterlockedIncrement(&noted) > 20)
        return EXCEPTION_CONTINUE_SEARCH;
    char text[4096], at[MAX_PATH + 32];
    const int room = (int)sizeof(text) - 400;
    where(at, sizeof(at), (DWORD)(ULONG_PTR)r->ExceptionAddress);
    int n = snprintf(text, sizeof(text),
        "violation %ld at %s, %s %08lX, game ms %lu\r\n"
        "eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX\r\nstack:",
        (long)noted, at, r->ExceptionInformation[0] ? "writing" : "reading",
        (unsigned long)r->ExceptionInformation[1], (unsigned long)GetTickCount(),
        c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    /* Return addresses: whatever on the stack points into a program or a library. */
    for (DWORD i = 0; i < 1024 && n < room; i++) {
        DWORD value;
        MEMORY_BASIC_INFORMATION m;
        if (!ReadProcessMemory(GetCurrentProcess(),
                               (const void *)(ULONG_PTR)(c->Esp + 4 * i), &value, 4, NULL))
            break;
        if (value < 0x10000 || !VirtualQuery((const void *)(ULONG_PTR)value, &m, sizeof(m)) ||
            m.Type != MEM_IMAGE || !(m.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)))
            continue;
        where(at, sizeof(at), value);
        n += snprintf(text + n, sizeof(text) - (size_t)n, " %s", at);
    }
    if (n > (int)sizeof(text) - 3) n = (int)sizeof(text) - 3;
    text[n++] = '\r';
    text[n++] = '\n';
    HANDLE file = CreateFileW(g_crash_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(file, text, (DWORD)n, &written, NULL);
        CloseHandle(file);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void watch_for_crashes(void)
{
    DWORD len = GetEnvironmentVariableW(L"OPENBC_FRAME_LOG", g_crash_path, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    memcpy(g_crash_path + len, L".crash", sizeof(L".crash"));
    AddVectoredExceptionHandler(1, note_crash);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    watch_for_crashes();
    if (!use_no_draw() || !use_modem()) return FALSE;

    /* For tests: how is the game with Windows' own clocks? */
    char speed[8];
    DWORD digits = GetEnvironmentVariableA("OPENBC_GAME_SPEED", speed, sizeof(speed));
    if (digits >= sizeof(speed)) return FALSE;
    if (digits) g_speed = atoi(speed);
    if (g_speed < 1 || g_speed > 1000) return FALSE;

    char own[4];
    if (GetEnvironmentVariableA("OPENBC_CLOCK_KEEP_ALL", own, sizeof(own)) == 1)
        return g_speed == 1 && use_other_port();

    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    FARPROC raw = ntdll ? GetProcAddress(ntdll, "RtlQueryPerformanceCounter") : NULL;
    LARGE_INTEGER v;
    if (!raw || !QueryPerformanceFrequency(&v) || v.QuadPart <= 0) return FALSE;
    memcpy(&g_read_counter, &raw, sizeof(g_read_counter));
    g_per_second = v.QuadPart;
    g_read_counter(&v);
    g_count_base = v.QuadPart;
    g_tick_base = GetTickCount64();
    char at[12];
    DWORD given = GetEnvironmentVariableA("OPENBC_GAME_START", at, sizeof(at));
    if (given && given < sizeof(at)) g_start = openbc_game_start(at);

    if (!replace("kernel32.dll", "GetTickCount", (DWORD)(ULONG_PTR)steady_tick_count)) return FALSE;
    if (!replace("winmm.dll", "timeGetTime", (DWORD)(ULONG_PTR)steady_time)) return FALSE;

    /* The one that cures the stutter. It can be left alone in case a graphics
     * driver compares it with times that come from outside the program. */
    char keep[4];
    if (GetEnvironmentVariableA("OPENBC_CLOCK_KEEP_QPC", keep, sizeof(keep)) != 1 &&
        !replace("kernel32.dll", "QueryPerformanceCounter", (DWORD)(ULONG_PTR)steady_counter))
        return FALSE;

    if (g_speed != 1 && !use_game_speed()) return FALSE;

    if (!use_other_port()) return FALSE;

    /* winmm must stay loaded: keep a real use of it in the import table */
    return timeGetTime() >= GAME_START_MS;
}
