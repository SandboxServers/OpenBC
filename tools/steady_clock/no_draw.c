/* Stands in for DirectDraw and Direct3D 7 in a game under test, accepting
 * everything and drawing nothing, so that a test needs no graphics card. See
 * clock_dll.c, which loads it, and docs/guides/staged-fights.md.
 *
 * OPENBC_NO_DRAW=N       stand in, and hand over a picture every 1/N second
 * OPENBC_FRAME_LOG=FILE  write once a second how many pictures the game handed
 *                        over, with or without the stand-in
 *
 * Only the game's table of Windows functions is changed, in memory. */
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#  define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#include <mmsystem.h>
#include <stddef.h>
#include <ddraw.h>
#include <d3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "no_draw.h"
#include <winternl.h>

/* ---------- counting and pacing ---------- */

static LONG     g_pictures, g_locks, g_turns;
static wchar_t  g_log_path[MAX_PATH];
static HANDLE   g_log = INVALID_HANDLE_VALUE;
static LONGLONG g_per_second, g_next, g_period;
static DWORD    g_logged_at;
static BOOL     g_stand_in;
static LONG     g_speed = 1;          /* see clock_dll.c */
static HANDLE   g_timer;              /* for waits shorter than Sleep can make */
static LONGLONG g_waited;             /* counts spent waiting for the next picture */
static LONGLONG g_shown, g_halt;      /* the last picture, and the longest wait for one */

static LONGLONG counter(void)
{
    typedef BOOL (WINAPI *counter_fn)(LARGE_INTEGER *);
    static counter_fn read;
    LARGE_INTEGER now;
    if (!read) {       /* ntdll's, which the steady clock leaves alone */
        FARPROC raw = GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlQueryPerformanceCounter");
        memcpy(&read, &raw, sizeof(read));
    }
    read(&now);
    return now.QuadPart;
}

/* What the process has used of the processors so far, in real milliseconds */
static unsigned long used_ms(void)
{
    FILETIME made, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return 0;
    ULONGLONG sum = ((ULONGLONG)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime) +
                    ((ULONGLONG)user.dwHighDateTime << 32 | user.dwLowDateTime);
    return (unsigned long)(sum / 10000);
}

static void log_line(void)
{
    static LONG pictures, locks, turns;
    static unsigned long used;
    static LONGLONG waited;
    DWORD now = (DWORD)GetTickCount64();
    if (g_log == INVALID_HANDLE_VALUE || now - g_logged_at < 1000) return;
    /* milliseconds of game time, pictures, locks, turns, then what it cost: real
     * milliseconds of processor time, and of waiting for the next picture, and
     * the longest time between two pictures, in the game's milliseconds */
    char line[128];
    unsigned long cpu = used_ms();
    long wait = g_per_second ? (long)((g_waited - waited) * 1000 / g_per_second) : 0;
    int len = snprintf(line, sizeof(line), "%lu\t%ld\t%ld\t%ld\t%lu\t%ld\t%ld\n",
                       (unsigned long)(now - g_logged_at) * (unsigned long)g_speed,
                       g_pictures - pictures, g_locks - locks, g_turns - turns, cpu - used, wait,
                       g_per_second ? (long)(g_halt * 1000 * g_speed / g_per_second) : 0);
    g_halt = 0;
    used = cpu;
    waited = g_waited;
    DWORD written;
    WriteFile(g_log, line, (DWORD)len, &written, NULL);
    g_logged_at = now;
    pictures = g_pictures;
    locks = g_locks;
    turns = g_turns;
}

/* The game asks for a message once on every turn of its loop */
typedef BOOL (WINAPI *peek_fn)(MSG *, HWND, UINT, UINT, UINT);
static peek_fn g_peek;

static BOOL WINAPI counted_peek(MSG *msg, HWND window, UINT first, UINT last, UINT how)
{
    g_turns++;
    log_line();
    return g_peek(msg, window, first, last, how);
}

/* The game runs as fast as it can hand over pictures: the simulation takes a
 * step on every turn of its loop. So a picture takes as long here as on screen. */
void no_draw_picture(void)
{
    g_pictures++;
    LONGLONG shown = counter();
    if (g_shown && shown - g_shown > g_halt) g_halt = shown - g_shown;
    g_shown = shown;
    log_line();
    if (!g_stand_in || !g_period) return;
    LONGLONG now = counter();
    /* Late: do not catch up. Sped up, a period is shorter than Windows keeps time to,
     * and giving up each one missed loses pictures: there, catch up to 10 ms. */
    LONGLONG late = g_speed == 1 ? g_period : g_per_second / 100;
    if (now > g_next + late) g_next = now;
    g_next += g_period;
    LONGLONG began = now;
    while ((now = counter()) < g_next) {
        if (g_timer) {
            LARGE_INTEGER wait;                     /* negative: from now, in 100 ns */
            wait.QuadPart = -((g_next - now) * 10000000 / g_per_second + 1);
            if (SetWaitableTimer(g_timer, &wait, 0, NULL, NULL, FALSE)) {
                WaitForSingleObject(g_timer, INFINITE);
                continue;
            }
        }
        DWORD ms = (DWORD)((g_next - now) * 1000 / g_per_second);
        Sleep(ms > 0 ? ms : 1);
    }
    g_waited += counter() - began;
}

/* ---------- the real DirectDraw, counted ---------- */

typedef HRESULT (WINAPI *create_fn)(GUID *, void **, REFIID, IUnknown *);
static create_fn g_real_create;
static HRESULT (WINAPI *g_real_blt)(IDirectDrawSurface7 *, RECT *, IDirectDrawSurface7 *,
                                    RECT *, DWORD, DDBLTFX *);
static HRESULT (WINAPI *g_real_flip)(IDirectDrawSurface7 *, IDirectDrawSurface7 *, DWORD);
static HRESULT (WINAPI *g_real_lock)(IDirectDrawSurface7 *, RECT *, DDSURFACEDESC2 *,
                                     DWORD, HANDLE);
static HRESULT (WINAPI *g_real_surface)(IDirectDraw7 *, DDSURFACEDESC2 *,
                                        IDirectDrawSurface7 **, IUnknown *);
static IDirectDrawSurface7 *g_screen;

static HRESULT WINAPI counted_blt(IDirectDrawSurface7 *s, RECT *to, IDirectDrawSurface7 *from,
                                  RECT *part, DWORD flags, DDBLTFX *fx)
{
    HRESULT result = g_real_blt(s, to, from, part, flags, fx);
    if (s == g_screen) no_draw_picture();
    return result;
}

static HRESULT WINAPI counted_flip(IDirectDrawSurface7 *s, IDirectDrawSurface7 *to, DWORD flags)
{
    HRESULT result = g_real_flip(s, to, flags);
    if (result == DD_OK) no_draw_picture();
    return result;
}

static HRESULT WINAPI counted_lock(IDirectDrawSurface7 *s, RECT *part, DDSURFACEDESC2 *desc,
                                   DWORD flags, HANDLE event)
{
    g_locks++;
    return g_real_lock(s, part, desc, flags, event);
}

/* Put ours into a table of methods, keeping theirs */
static void hook(void *table, size_t offset, const void *ours, void *theirs)
{
    BYTE *place = (BYTE *)table + offset;
    DWORD old;
    if (memcmp(place, ours, sizeof(void *)) == 0) return;
    if (!VirtualProtect(place, sizeof(void *), PAGE_READWRITE, &old)) return;
    memcpy(theirs, place, sizeof(void *));
    memcpy(place, ours, sizeof(void *));
    VirtualProtect(place, sizeof(void *), old, &old);
}

static HRESULT WINAPI counted_surface(IDirectDraw7 *dd, DDSURFACEDESC2 *desc,
                                      IDirectDrawSurface7 **out, IUnknown *outer)
{
    HRESULT result = g_real_surface(dd, desc, out, outer);
    if (result != DD_OK) return result;
    void *table = (*out)->lpVtbl;
    void *blt, *flip, *lock;
    HRESULT (WINAPI *b)(IDirectDrawSurface7 *, RECT *, IDirectDrawSurface7 *, RECT *, DWORD,
                        DDBLTFX *) = counted_blt;
    HRESULT (WINAPI *f)(IDirectDrawSurface7 *, IDirectDrawSurface7 *, DWORD) = counted_flip;
    HRESULT (WINAPI *l)(IDirectDrawSurface7 *, RECT *, DDSURFACEDESC2 *, DWORD, HANDLE) =
        counted_lock;
    memcpy(&blt, &b, sizeof(blt));
    memcpy(&flip, &f, sizeof(flip));
    memcpy(&lock, &l, sizeof(lock));
    hook(table, offsetof(IDirectDrawSurface7Vtbl, Blt), &blt, &g_real_blt);
    hook(table, offsetof(IDirectDrawSurface7Vtbl, Flip), &flip, &g_real_flip);
    hook(table, offsetof(IDirectDrawSurface7Vtbl, Lock), &lock, &g_real_lock);
    if (desc->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) g_screen = *out;
    return result;
}

static HRESULT WINAPI counted_create(GUID *driver, void **out, REFIID iid, IUnknown *outer)
{
    HRESULT result = g_real_create(driver, out, iid, outer);
    if (result != DD_OK) return result;
    IDirectDraw7 *dd = *out;
    HRESULT (WINAPI *c)(IDirectDraw7 *, DDSURFACEDESC2 *, IDirectDrawSurface7 **, IUnknown *) =
        counted_surface;
    void *ours;
    memcpy(&ours, &c, sizeof(ours));
    hook(dd->lpVtbl, offsetof(IDirectDraw7Vtbl, CreateSurface), &ours, &g_real_surface);
    return result;
}

/* ---------- hanging it in ---------- */

typedef FARPROC (WINAPI *find_fn)(HMODULE, LPCSTR);
static find_fn g_find;

static FARPROC WINAPI find_function(HMODULE module, LPCSTR name)
{
    FARPROC theirs = g_find(module, name);
    if (!theirs || !HIWORD(name) || module != GetModuleHandleA("ddraw.dll")) return theirs;
    if (strcmp(name, "DirectDrawCreateEx") == 0) {
        create_fn ours = g_stand_in ? stand_in_create : counted_create;
        memcpy(&g_real_create, &theirs, sizeof(g_real_create));
        memcpy(&theirs, &ours, sizeof(theirs));
        return theirs;
    }
    /* The game asks for this first, and without it uses the plain one */
    if (g_stand_in && strcmp(name, "DirectDrawEnumerateExA") == 0) return NULL;
    return theirs;
}

/* Point the game's import of a named function at ours */
static BOOL import(const char *wanted, FARPROC ours, FARPROC *theirs)
{
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS nt;
    memcpy(&dos, base, sizeof(dos));
    memcpy(&nt, base + dos.e_lfanew, sizeof(nt));
    DWORD at = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    for (; at; at += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
        IMAGE_IMPORT_DESCRIPTOR dll;
        memcpy(&dll, base + at, sizeof(dll));
        if (!dll.Name) break;
        DWORD names = dll.OriginalFirstThunk, places = dll.FirstThunk;
        for (; names; names += sizeof(DWORD), places += sizeof(DWORD)) {
            DWORD name, old;
            memcpy(&name, base + names, sizeof(name));
            if (!name) break;
            if (name & IMAGE_ORDINAL_FLAG32) continue;
            if (strcmp((const char *)base + name + 2, wanted) != 0) continue;
            if (!VirtualProtect(base + places, sizeof(ours), PAGE_READWRITE, &old)) return FALSE;
            memcpy(theirs, base + places, sizeof(*theirs));
            memcpy(base + places, &ours, sizeof(ours));
            VirtualProtect(base + places, sizeof(ours), old, &old);
            return TRUE;
        }
    }
    return FALSE;
}

/* ---------- no keyboard ---------- */

/* DirectInput asks InputHost.dll for an input host on a thread of its own. Under an account
 * that may not reach a desktop's input, as a server's service account, that ends the
 * program. Nobody types into a game that draws nothing, so the two functions it asks
 * answer as Windows' own do where there is no such thing: not implemented. Windows tells
 * of every library before its first code runs; that is when they are changed. */
typedef struct {
    ULONG flags;
    const UNICODE_STRING *path, *name;
    BYTE *base;
    ULONG size;
} library_t;

/* Make an exported function answer E_NOTIMPL, taking its arguments off the stack */
static void not_implemented(BYTE *base, const char *wanted, BYTE arguments)
{
    const BYTE answer[] = { 0xB8, 0x01, 0x40, 0x00, 0x80, 0xC2, arguments, 0x00 };
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS nt;
    IMAGE_EXPORT_DIRECTORY table;
    memcpy(&dos, base, sizeof(dos));
    memcpy(&nt, base + dos.e_lfanew, sizeof(nt));
    DWORD at = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
    if (!at) return;
    memcpy(&table, base + at, sizeof(table));
    for (DWORD i = 0; i < table.NumberOfNames; i++) {
        DWORD name, place, old;
        WORD number;
        memcpy(&name, base + table.AddressOfNames + i * sizeof(name), sizeof(name));
        if (strcmp((const char *)base + name, wanted) != 0) continue;
        memcpy(&number, base + table.AddressOfNameOrdinals + i * sizeof(number), sizeof(number));
        memcpy(&place, base + table.AddressOfFunctions + number * sizeof(place), sizeof(place));
        if (!VirtualProtect(base + place, sizeof(answer), PAGE_EXECUTE_READWRITE, &old)) return;
        memcpy(base + place, answer, sizeof(answer));
        VirtualProtect(base + place, sizeof(answer), old, &old);
        FlushInstructionCache(GetCurrentProcess(), base + place, sizeof(answer));
        return;
    }
}

static void CALLBACK library_loaded(ULONG why, const library_t *library, void *context)
{
    static const WCHAR wanted[] = L"InputHost.dll";
    (void)context;
    if (why != 1 || library->name->Length != sizeof(wanted) - sizeof(WCHAR) ||
        _wcsnicmp(library->name->Buffer, wanted, sizeof(wanted) / sizeof(WCHAR) - 1) != 0)
        return;
    not_implemented(library->base, "CreateInputHostForProcess", 4);
    not_implemented(library->base, "CreateGenericInputHost", 8);
}

static void leave_input_host_out(void)
{
    LONG (NTAPI *tell_me)(ULONG, void (CALLBACK *)(ULONG, const library_t *, void *), void *,
                          void **);
    static void *cookie;
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    FARPROC found = ntdll ? GetProcAddress(ntdll, "LdrRegisterDllNotification") : NULL;
    if (!found) return;
    memcpy(&tell_me, &found, sizeof(tell_me));
    tell_me(0, library_loaded, NULL, &cookie);
}

BOOL use_no_draw(void)
{
    char text[20];
    DWORD len = GetEnvironmentVariableA("OPENBC_NO_DRAW", text, sizeof(text));
    int rate = len > 0 && len < sizeof(text) ? atoi(text) : 0;
    DWORD log_len = GetEnvironmentVariableW(L"OPENBC_FRAME_LOG", g_log_path, MAX_PATH);
    if (len == 0 && log_len == 0) return TRUE;
    if (len && (rate < 1 || rate > 1000)) return FALSE;

    LARGE_INTEGER f;
    if (!QueryPerformanceFrequency(&f) || f.QuadPart <= 0) return FALSE;
    g_per_second = f.QuadPart;
    g_stand_in = len != 0;
    char speed[8];
    DWORD digits = GetEnvironmentVariableA("OPENBC_GAME_SPEED", speed, sizeof(speed));
    if (digits && digits < sizeof(speed) && atoi(speed) > 1) g_speed = atoi(speed);
    /* N pictures a second of the game's time, which may run faster than ours */
    g_period = rate ? g_per_second / ((LONGLONG)rate * g_speed) : 0;
    if (g_speed != 1)
        g_timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                         TIMER_ALL_ACCESS);
    if (log_len) {
        if (log_len >= MAX_PATH) return FALSE;
        g_log = CreateFileW(g_log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_log == INVALID_HANDLE_VALUE) return FALSE;
        g_logged_at = (DWORD)GetTickCount64();
    }

    find_fn ours = find_function;
    FARPROC found, was;
    memcpy(&found, &ours, sizeof(found));
    if (!import("GetProcAddress", found, &was)) return FALSE;
    memcpy(&g_find, &was, sizeof(g_find));
    peek_fn peek = counted_peek;
    memcpy(&found, &peek, sizeof(found));
    if (!import("PeekMessageA", found, &was)) return FALSE;
    memcpy(&g_peek, &was, sizeof(g_peek));

    if (g_stand_in) {
        leave_input_host_out();
        timeBeginPeriod(1);        /* so that a picture's time can be slept */
        BOOL (WINAPI *e)(LPDDENUMCALLBACKA, LPVOID) = stand_in_enumerate;
        FARPROC mine;
        memcpy(&mine, &e, sizeof(mine));
        if (!import("DirectDrawEnumerateA", mine, &was)) return FALSE;
    }
    return TRUE;
}
