/* openbc-play: starts the stock client with clocks that begin near zero, so it
 * runs smoothly on a PC that has been up for days. See clock_dll.c.
 *
 *   openbc-play [--keep-qpc] [--music-fix] "C:\path\to\game.exe" [the game's own options]
 *
 * --music-fix (or OPENBC_MUSIC_FIX=1) cures the stall that grows with every new
 * enemy ship: see scripts/site.py. Off unless asked for.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <stdbool.h>

static wchar_t g_dll[MAX_PATH];
static wchar_t g_game[MAX_PATH];
static wchar_t g_folder[MAX_PATH];
static wchar_t g_command[8192];

static int fail(const char *what)
{
    char text[256];
    snprintf(text, sizeof(text), "%s (Windows error %lu)", what, GetLastError());
    fprintf(stderr, "openbc-play: %s\n", text);
    /* Started from Explorer: the console closes with us, so show a box */
    DWORD ids[2];
    if (GetConsoleProcessList(ids, 2) == 1)
        MessageBoxA(NULL, text, "openbc-play", MB_OK | MB_ICONERROR);
    return 1;
}

/* Copy one word of a command line, without its quotes; returns what follows */
static const wchar_t *next_word(const wchar_t *p, wchar_t *out, size_t size)
{
    size_t n = 0;
    bool quoted = false;
    while (*p == L' ' || *p == L'\t') p++;
    for (; *p && (quoted || (*p != L' ' && *p != L'\t')); p++) {
        if (*p == L'"') quoted = !quoted;
        else if (n + 1 < size) out[n++] = *p;
    }
    out[n] = L'\0';
    while (*p == L' ' || *p == L'\t') p++;
    return p;
}

static bool same_bits_as_us(HANDLE process)
{
    BOOL them = FALSE, us = FALSE;
    return IsWow64Process(process, &them) &&
           IsWow64Process(GetCurrentProcess(), &us) && them == us;
}

/* Have the new process load the clock DLL before the game's first instruction */
static bool load_clock(HANDLE process)
{
    SIZE_T size = (wcslen(g_dll) + 1) * sizeof(wchar_t);
    void *name = VirtualAllocEx(process, NULL, size, MEM_COMMIT | MEM_RESERVE,
                                PAGE_READWRITE);
    if (!name || !WriteProcessMemory(process, name, g_dll, size, NULL)) return false;

    FARPROC load = GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryW");
    LPTHREAD_START_ROUTINE start;
    memcpy(&start, &load, sizeof(start));
    HANDLE thread = CreateRemoteThread(process, NULL, 0, start, name, 0, NULL);
    if (!thread) return false;

    DWORD loaded = 0;
    bool done = WaitForSingleObject(thread, 15000) == WAIT_OBJECT_0 &&
                GetExitCodeThread(thread, &loaded);
    CloseHandle(thread);
    if (done) VirtualFreeEx(process, name, 0, MEM_RELEASE);
    return done && loaded != 0;
}

/* Have the game's own Python run openbc-scripts\site.py from beside us, by way of
 * PYTHONPATH. g_dll names a file of our folder, and slash its last separator. */
static bool use_music_fix(const wchar_t *slash)
{
    static wchar_t folder[MAX_PATH], site[MAX_PATH], path[32768];
    size_t own = (size_t)(slash + 1 - g_dll);
    if (own + sizeof("openbc-scripts\\site.py") > MAX_PATH) return false;
    memcpy(folder, g_dll, own * sizeof(wchar_t));
    wcscpy(folder + own, L"openbc-scripts");
    wcscpy(site, folder);
    wcscat(site, L"\\site.py");
    /* A semicolon separates the folders of PYTHONPATH */
    if (GetFileAttributesW(site) == INVALID_FILE_ATTRIBUTES || wcschr(folder, L';'))
        return false;

    wcscpy(path, folder);
    size_t n = wcslen(path);
    DWORD room = (DWORD)(sizeof(path) / sizeof(path[0]) - n - 1);
    DWORD had = GetEnvironmentVariableW(L"PYTHONPATH", path + n + 1, room);
    if (had >= room) return false;
    if (had) path[n] = L';';
    return SetEnvironmentVariableW(L"PYTHONPATH", path) != 0;
}

int main(void)
{
    char asked[2];
    bool music = GetEnvironmentVariableA("OPENBC_MUSIC_FIX", asked, sizeof(asked)) == 1 &&
                 asked[0] == '1';
    const wchar_t *rest = next_word(GetCommandLineW(), g_game, MAX_PATH);
    rest = next_word(rest, g_game, MAX_PATH);
    for (;;) {
        if (wcscmp(g_game, L"--keep-qpc") == 0)
            SetEnvironmentVariableA("OPENBC_CLOCK_KEEP_QPC", "1");
        else if (wcscmp(g_game, L"--music-fix") == 0)
            music = true;
        else
            break;
        rest = next_word(rest, g_game, MAX_PATH);
    }
    if (!g_game[0]) {
        fprintf(stderr, "Usage: openbc-play [--keep-qpc] [--music-fix] <game.exe> [game options]\n");
        return 2;
    }

    /* The DLL sits beside us; the game expects to start in its own folder */
    DWORD len = GetModuleFileNameW(NULL, g_dll, MAX_PATH);
    wchar_t *slash = len > 0 && len < MAX_PATH ? wcsrchr(g_dll, L'\\') : NULL;
    if (!slash || (size_t)(slash + 1 - g_dll) + 17 > MAX_PATH)
        return fail("cannot find openbc-clock.dll");
    memcpy(slash + 1, L"openbc-clock.dll", 17 * sizeof(wchar_t));
    if (GetFileAttributesW(g_dll) == INVALID_FILE_ATTRIBUTES)
        return fail("openbc-clock.dll must be in the same folder as openbc-play");

    if (music) {
        if (!use_music_fix(slash))
            return fail("the music fix needs openbc-scripts\\site.py beside openbc-play, "
                        "in a folder without a semicolon in its path");
        fprintf(stderr, "openbc-play: music fix on\n");
    }

    len = GetFullPathNameW(g_game, MAX_PATH, g_folder, NULL);
    if (len == 0 || len >= MAX_PATH) return fail("bad path to the game");
    memcpy(g_game, g_folder, sizeof(g_game));
    slash = wcsrchr(g_folder, L'\\');
    if (slash) *slash = L'\0';

    if (wcslen(g_game) + wcslen(rest) + 4 > sizeof(g_command) / sizeof(g_command[0]))
        return fail("the game's options are too long");
    wcscpy(g_command, L"\"");
    wcscat(g_command, g_game);
    wcscat(g_command, L"\" ");
    wcscat(g_command, rest);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessW(g_game, g_command, NULL, NULL, FALSE, CREATE_SUSPENDED,
                        NULL, g_folder, &si, &pi))
        return fail("cannot start the game");

    if (!same_bits_as_us(pi.hProcess) || !load_clock(pi.hProcess)) {
        int result = fail("cannot give the game a steady clock");
        TerminateProcess(pi.hProcess, 1);
        return result;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    DWORD ids[2];
    if (GetConsoleProcessList(ids, 2) == 1) FreeConsole();

    DWORD code = 1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return (int)code;
}
