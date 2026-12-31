#include "openbc/shot_record.h"

#include "openbc/log.h"
#include "openbc/net.h"
#include "openbc/track.h"        /* bc_wall_ms(): the clock servers on a machine share */
#include "script/script_files.h"
#include "server_random.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#endif

#define ENTRIES     256             /* of one server, so of one file */
#define PER_ADDRESS 8               /* of them for one address */
#define FILES       64              /* of other servers, read */
#define EXPIRE_MS   (8ull * 3600 * 1000)
#define ENTRY_BYTES 32
#define HEAD_BYTES  12
#define FILE_BYTES  (HEAD_BYTES + ENTRIES * ENTRY_BYTES)
#define KEY_BYTES   32
#define SECRET_MIN  16              /* of a key file, as rcon's secret */
#define SECRET_MAX  256
#define SHOTS_MOST  10000000u
#define PATH_BYTES  512             /* the folder and any name in it */
#define SLOW_MS     100             /* a folder slower than this is left alone */
#define LEFT_ALONE_MS (10 * 60 * 1000)

typedef struct {
    u8  who[8];                     /* the address, hashed */
    u64 seen, at;                   /* last noted; when the number arrived */
    u32 shots;
    u16 number;
    u8  told;
} entry_t;

static entry_t g_entries[ENTRIES];
static int     g_count;
static bool    g_changed;
static char    g_folder[200];
static char    g_own[32];           /* the name of this server's file, without ".rec" */
static u8      g_key[KEY_BYTES];
static bool    g_have_key;          /* of the key file or the folder; else of this process */
static bool    g_no_sharing;        /* a key file was named and is not to be had */
static bool    g_own_key_made;
static u32     g_left_alone_at;
static bool    g_left_alone;

/* --- Whether it is the same game ----------------------------------------- */

/* A game seeds its generator with the milliseconds it has been running and sends the
 * first number drawn: ((seed * 214013 + 2531011) >> 16) & 0x7fff. So two numbers of
 * one game differ by the time between them times 214013 / 65536, whatever the game's
 * age. 0 is no game's, and 38 is what a seed of 0 gives (a game started to join at
 * once): neither says how long a game has run. */
static bool says_nothing(u32 number) { return number == 0 || number == 38; }

/* How far the two clocks may be apart: the time a frame and a packet take, and what
 * two computers' clocks drift. */
#define WINDOW_MS      100
#define DRIFT_DIVISOR  10000        /* 100 parts in a million */

bool bc_shot_record_same_game(u32 key1, u64 ms1, u32 key2, u64 ms2)
{
    if (says_nothing(key1) || says_nothing(key2)) return false;
    const i64 between = (i64)(ms2 - ms1);
    const u64 window = WINDOW_MS + (u64)(between < 0 ? -between : between) / DRIFT_DIVISOR;
    if (window >= 5000) return true;                    /* every number fits */
    const u32 units = (u32)(window * 214013 / 65536) + 1;
    /* The number is sent again each second until answered: one may have been lost. */
    for (i64 lost = -1000; lost <= 1000; lost += 1000) {
        const u32 step = (u32)(((u64)(between + lost) * 214013u) >> 16);
        const u32 off = (key2 - key1 - step) & 0x7fff;
        if (off <= units || 0x8000 - off <= units) return true;
    }
    return false;
}

/* --- Files ---------------------------------------------------------------- */

static void path_of(char *out, size_t size, const char *name)
{
    snprintf(out, size, "%s/%s", g_folder, name);
}

/* The whole of an ordinary file of at most size bytes. -1: not to be had. */
static int read_whole(const char *path, u8 *out, int size)
{
#ifdef _WIN32
    struct _stat st;
    if (_stat(path, &st) != 0 || !(st.st_mode & _S_IFREG) || st.st_size > size) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    const int n = (int)fread(out, 1, (size_t)size, f);
    fclose(f);
    return n;
#else
    /* Never wait on what is not a file: a pipe of that name would hold the server. */
    const int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    struct stat st;
    int n = -1;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size <= size)
        n = (int)read(fd, out, (size_t)size);
    close(fd);
    return n;
#endif
}

/* A file that is not there yet, so that of two servers one makes the key. */
static void make_key_file(const char *path)
{
    u8 key[KEY_BYTES];
    if (!bc_random_bytes(key, KEY_BYTES)) return;
#ifdef _WIN32
    const int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, 0600);
    if (fd < 0) return;
    if (_write(fd, key, KEY_BYTES) != KEY_BYTES) LOG_WARN("shots", "Cannot write %s", path);
    _close(fd);
#else
    const int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return;
    if (write(fd, key, KEY_BYTES) != KEY_BYTES) LOG_WARN("shots", "Cannot write %s", path);
    close(fd);
#endif
}

/* The key from a file the owner named: what is in it, line ends apart, hashed. */
static bool key_from(const char *path)
{
    u8 secret[SECRET_MAX + 3];
    int n = read_whole(path, secret, SECRET_MAX + 2);
    if (n < 0) return false;
    while (n && (secret[n - 1] == '\n' || secret[n - 1] == '\r')) n--;
    if (n < SECRET_MIN || n > SECRET_MAX) return false;
    script_sha256_raw(secret, (size_t)n, g_key);
    memset(secret, 0, sizeof(secret));
#ifndef _WIN32
    struct stat st;
    if (stat(path, &st) == 0 && (st.st_mode & 077))
        LOG_WARN("shots", "The key file %s can be read by others than its owner", path);
#endif
    g_have_key = true;
    return true;
}

/* The key every server of the folder uses: the owner's, or one kept in the folder. */
static bool folder_key(void)
{
    if (!g_folder[0] || g_no_sharing) return false;
    if (g_have_key) return true;
    char path[PATH_BYTES];
    path_of(path, sizeof(path), "shots.key");
    u8 key[KEY_BYTES];
    if (read_whole(path, key, KEY_BYTES) != KEY_BYTES) {
        make_key_file(path);
        if (read_whole(path, key, KEY_BYTES) != KEY_BYTES) return false;
    }
    memcpy(g_key, key, KEY_BYTES);
    g_have_key = true;
    g_count = 0;                    /* what was hashed with another key fits nobody */
    return true;
}

static bool usable(void)
{
    if (!g_folder[0] || g_no_sharing) return false;
    if (g_left_alone && bc_ms_now() - g_left_alone_at < LEFT_ALONE_MS) return false;
    g_left_alone = false;
    return true;
}

static void took(u32 began)
{
    if (bc_ms_now() - began < SLOW_MS) return;
    g_left_alone = true;
    g_left_alone_at = bc_ms_now();
    LOG_WARN("shots", "The shot record's folder is slow: left alone for %d minutes",
             LEFT_ALONE_MS / 60000);
}

static void put(u8 *p, u64 v, int bytes)
{
    for (int i = 0; i < bytes; i++) p[i] = (u8)(v >> (8 * i));
}

static u64 get(const u8 *p, int bytes)
{
    u64 v = 0;
    for (int i = 0; i < bytes; i++) v |= (u64)p[i] << (8 * i);
    return v;
}

/* Whether a file name is one of ours, ending so: "shots-", 16 digits, the ending. */
static bool named_as(const char *name, const char *ending)
{
    if (strncmp(name, "shots-", 6) != 0) return false;
    for (int i = 6; i < 22; i++)
        if (!name[i] || !strchr("0123456789abcdef", name[i])) return false;
    return strcmp(name + 22, ending) == 0;
}

typedef void (*each_t)(const char *name, void *with);

static void each_file(each_t fn, void *with)
{
#ifdef _WIN32
    char pattern[PATH_BYTES];
    path_of(pattern, sizeof(pattern), "shots-*");
    WIN32_FIND_DATAA found;
    HANDLE h = FindFirstFileA(pattern, &found);
    if (h == INVALID_HANDLE_VALUE) return;
    int seen = 0;
    do fn(found.cFileName, with);
    while (++seen < 4 * FILES && FindNextFileA(h, &found));
    FindClose(h);
#else
    DIR *d = opendir(g_folder);
    if (!d) return;
    struct dirent *e;
    int seen = 0;
    while (seen < 4 * FILES && (e = readdir(d))) {
        if (strncmp(e->d_name, "shots-", 6) != 0) continue;
        seen++;
        fn(e->d_name, with);
    }
    closedir(d);
#endif
}

/* --- Entries -------------------------------------------------------------- */

static void who_is(u32 ip, u8 who[8])
{
    if (!folder_key() && !g_have_key && !g_own_key_made) {
        if (!bc_random_bytes(g_key, KEY_BYTES)) memset(g_key, 0, KEY_BYTES);
        g_own_key_made = true;
    }
    u8 data[KEY_BYTES + 4], hash[32];
    memcpy(data, g_key, KEY_BYTES);
    put(data + KEY_BYTES, ip, 4);
    script_sha256_raw(data, sizeof(data), hash);
    memcpy(who, hash, 8);
}

static bool current(u64 seen, u64 now)
{
    return seen <= now + 60000 && (seen >= now || now - seen <= EXPIRE_MS);
}

typedef struct {
    const u8 *who;
    u32 number;
    u64 joined, now;
    u32 shots;
    bool told;
    int files;
} search_t;

static void weigh(search_t *s, const entry_t *e)
{
    if (!current(e->seen, s->now) || memcmp(e->who, s->who, 8) != 0) return;
    /* A number that says nothing is taken for the furthest at its address. */
    if (!says_nothing(s->number) &&
        !bc_shot_record_same_game(e->number, e->at, s->number, s->joined))
        return;
    if (e->shots > s->shots) s->shots = e->shots;
    if (e->told) s->told = true;
}

static void weigh_file(const char *name, void *with)
{
    search_t *s = with;
    if (!named_as(name, ".rec") || strncmp(name, g_own, 22) == 0 || s->files >= FILES) return;
    s->files++;
    char path[PATH_BYTES];
    path_of(path, sizeof(path), name);
    static u8 data[FILE_BYTES];
    const int n = read_whole(path, data, FILE_BYTES);
    if (n < HEAD_BYTES || memcmp(data, "BCSR", 4) != 0 || get(data + 4, 4) != 1) return;
    const u64 count = get(data + 8, 4);
    if (count > ENTRIES || (u64)n != HEAD_BYTES + count * ENTRY_BYTES) return;
    for (u64 i = 0; i < count; i++) {
        const u8 *p = data + HEAD_BYTES + i * ENTRY_BYTES;
        entry_t e;
        memcpy(e.who, p, 8);
        e.seen = get(p + 8, 8);
        e.at = get(p + 16, 8);
        e.shots = (u32)get(p + 24, 4);
        e.number = (u16)get(p + 28, 2);
        e.told = p[30] != 0;
        if (e.shots <= SHOTS_MOST) weigh(s, &e);
    }
}

void bc_shot_record_find(u32 ip, u32 key, u64 joined_ms, u32 *shots, bool *told)
{
    u8 who[8];
    who_is(ip, who);
    search_t s = { .who = who, .number = key, .joined = joined_ms, .now = bc_wall_ms() };
    for (int i = 0; i < g_count; i++) weigh(&s, &g_entries[i]);
    if (usable() && g_have_key) {
        const u32 began = bc_ms_now();
        each_file(weigh_file, &s);
        took(began);
    }
    *shots = s.shots;
    *told = s.told;
}

void bc_shot_record_note(u32 ip, u32 key, u64 joined_ms, u32 shots, bool told)
{
    if (!shots && !told) return;
    u8 who[8];
    who_is(ip, who);
    const u64 now = bc_wall_ms();
    const u16 number = (u16)(key <= 0xffff ? key : 0);
    int at = -1, same_address = 0, oldest_there = -1, oldest = -1;
    for (int i = 0; i < g_count && at < 0; i++) {
        const entry_t *e = &g_entries[i];
        if (oldest < 0 || e->seen < g_entries[oldest].seen) oldest = i;
        if (memcmp(e->who, who, 8) != 0) continue;
        if (e->number == number && e->at == joined_ms) at = i;
        same_address++;
        if (oldest_there < 0 || e->seen < g_entries[oldest_there].seen) oldest_there = i;
    }
    if (at >= 0) {
        entry_t *e = &g_entries[at];
        if (shots <= e->shots && (!told || e->told) && now - e->seen < 60000) return;
    } else {
        at = same_address >= PER_ADDRESS ? oldest_there
           : g_count < ENTRIES ? g_count++ : oldest;
        entry_t *e = &g_entries[at];
        memset(e, 0, sizeof(*e));
        memcpy(e->who, who, 8);
        e->number = number;
        e->at = joined_ms;
    }
    entry_t *e = &g_entries[at];
    if (shots > e->shots) e->shots = shots > SHOTS_MOST ? SHOTS_MOST : shots;
    if (told) e->told = 1;
    e->seen = now;
    g_changed = true;
}

void bc_shot_record_write(void)
{
    if (!g_changed || !usable() || !folder_key()) return;
    static u8 data[FILE_BYTES];
    const u64 now = bc_wall_ms();
    int count = 0;
    for (int i = 0; i < g_count; i++) {
        const entry_t *e = &g_entries[i];
        if (!current(e->seen, now)) continue;
        u8 *p = data + HEAD_BYTES + count++ * ENTRY_BYTES;
        memset(p, 0, ENTRY_BYTES);
        memcpy(p, e->who, 8);
        put(p + 8, e->seen, 8);
        put(p + 16, e->at, 8);
        put(p + 24, e->shots, 4);
        put(p + 28, e->number, 2);
        p[30] = e->told;
    }
    memcpy(data, "BCSR", 4);
    put(data + 4, 1, 4);
    put(data + 8, (u64)count, 4);

    char name[40], fresh[PATH_BYTES], kept[PATH_BYTES];
    snprintf(name, sizeof(name), "%s.tmp", g_own);
    path_of(fresh, sizeof(fresh), name);
    snprintf(name, sizeof(name), "%s.rec", g_own);
    path_of(kept, sizeof(kept), name);
    const u32 began = bc_ms_now();
    FILE *f = fopen(fresh, "wb");
    if (f) {
        const size_t size = HEAD_BYTES + (size_t)count * ENTRY_BYTES;
        bool ok = fwrite(data, 1, size, f) == size;
        ok = fclose(f) == 0 && ok;
        /* In one step, so that nobody reads half a file. It fails while another
         * server reads it on Windows: written the next time. */
#ifdef _WIN32
        ok = ok && MoveFileExA(fresh, kept, MOVEFILE_REPLACE_EXISTING) != 0;
#else
        ok = ok && rename(fresh, kept) == 0;
#endif
        if (ok) g_changed = false;
    }
    took(began);
}

/* Files of servers that are gone: nothing in one is current after EXPIRE_MS. */
static void sweep(const char *name, void *with)
{
    (void)with;
    if (!named_as(name, ".rec") && !named_as(name, ".tmp")) return;
    char path[PATH_BYTES];
    path_of(path, sizeof(path), name);
    struct stat st;
    if (stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG &&
        (u64)st.st_mtime * 1000 + EXPIRE_MS < bc_wall_ms())
        remove(path);
}

void bc_shot_record_open(const char *folder, const char *key_file)
{
    bc_shot_record_close();
    if (!folder || !folder[0]) return;
    if (strlen(folder) >= sizeof(g_folder)) {
        LOG_WARN("shots", "The shot record's folder has too long a name: not used");
        return;
    }
    snprintf(g_folder, sizeof(g_folder), "%s", folder);
    u8 id[8];
    if (!bc_random_bytes(id, sizeof(id))) put(id, bc_wall_ms(), 8);
    snprintf(g_own, sizeof(g_own), "shots-%02x%02x%02x%02x%02x%02x%02x%02x",
             id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7]);
    const bool named = key_file && key_file[0];
    if (named && !key_from(key_file)) {
        /* Never a key of its own here: the others could not read its entries, and
         * the owner asked for no key in the folder. */
        g_no_sharing = true;
        LOG_WARN("shots", "Cannot use the key file %s (16 to 256 bytes): shot counts "
                 "stay on this server", key_file);
    } else if (!folder_key()) {
        LOG_WARN("shots", "Cannot use %s: shot counts stay on this server until it can",
                 g_folder);
    } else {
        each_file(sweep, NULL);
        if (named)
            LOG_INFO("shots", "Shot counts are shared through %s, addresses hashed with "
                     "the key from %s", g_folder, key_file);
        else
            LOG_INFO("shots", "Shot counts are shared through %s, addresses hashed with "
                     "a key kept in that folder: whoever can read it can work them out "
                     "(see --shot-record-key-file)", g_folder);
    }
}

void bc_shot_record_close(void)
{
    g_count = 0;
    g_changed = g_have_key = g_own_key_made = g_left_alone = g_no_sharing = false;
    g_folder[0] = '\0';
}
