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
#include <mmsystem.h>
#include <stddef.h>
#include <ddraw.h>
#include <d3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "no_draw.h"

/* ---------- counting and pacing ---------- */

static LONG     g_pictures, g_locks, g_turns;
static wchar_t  g_log_path[MAX_PATH];
static HANDLE   g_log = INVALID_HANDLE_VALUE;
static LONGLONG g_per_second, g_next, g_period;
static DWORD    g_logged_at;
static BOOL     g_stand_in;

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

static void log_line(void)
{
    static LONG pictures, locks, turns;
    DWORD now = (DWORD)GetTickCount64();
    if (g_log == INVALID_HANDLE_VALUE || now - g_logged_at < 1000) return;
    char line[96];
    int len = snprintf(line, sizeof(line), "%lu\t%ld\t%ld\t%ld\n",
                       (unsigned long)(now - g_logged_at), g_pictures - pictures, g_locks - locks,
                       g_turns - turns);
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
    log_line();
    if (!g_stand_in || !g_period) return;
    LONGLONG now = counter();
    if (now > g_next + g_period) g_next = now;     /* late: do not catch up */
    g_next += g_period;
    while ((now = counter()) < g_next) {
        DWORD ms = (DWORD)((g_next - now) * 1000 / g_per_second);
        Sleep(ms > 0 ? ms : 1);
    }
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

static FARPROC as_function(const void *p)
{
    FARPROC f;
    memcpy(&f, &p, sizeof(f));
    return f;
}

static FARPROC WINAPI find_function(HMODULE module, LPCSTR name)
{
    FARPROC theirs = g_find(module, name);
    if (!theirs || !HIWORD(name) || module != GetModuleHandleA("ddraw.dll")) return theirs;
    if (strcmp(name, "DirectDrawCreateEx") == 0) {
        create_fn ours = g_stand_in ? stand_in_create : counted_create;
        memcpy(&g_real_create, &theirs, sizeof(g_real_create));
        return as_function(&ours) ? (FARPROC)ours : theirs;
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
    g_period = rate ? g_per_second / rate : 0;
    if (log_len && log_len < MAX_PATH) {
        g_log = CreateFileW(g_log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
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
        timeBeginPeriod(1);        /* so that a picture's time can be slept */
        BOOL (WINAPI *e)(LPDDENUMCALLBACKA, LPVOID) = stand_in_enumerate;
        FARPROC mine;
        memcpy(&mine, &e, sizeof(mine));
        if (!import("DirectDrawEnumerateA", mine, &was)) return FALSE;
    }
    return TRUE;
}
