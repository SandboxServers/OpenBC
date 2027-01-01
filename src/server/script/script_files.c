#include "script_files.h"
#include "pyint.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#  include <windows.h>
#  ifndef IO_REPARSE_TAG_SYMLINK
#    define IO_REPARSE_TAG_SYMLINK 0xA000000Cu
#  endif
#else
#  include <dirent.h>
#endif

#define MOST_FILES 2000
#define MOST_ONE   (512 * 1024)                 /* bytes in one file */
#define MOST_BYTES (24 * 1024 * 1024)           /* in all of them */
#define MOST_LIST  (4 * 1024 * 1024)
#define MOST_LOOKS 40000                        /* files asked for, there or not */
#define MODS       32                           /* on the list */
#define MOST_NAMES 4000                         /* in a folder a script looks into */
#define MOST_FOLDERS 200
#define MOST_PLACES 8                           /* folders the server itself looks into */
#define NAME_ROOM  224
#define PUT_BACK   "Put the mod's own files back, or start with --allow-unknown-scripts to "
#define IS_LINK    "The script %s is a link, or lies behind one. Put the file itself into the mod's folder"
#define WAY        "sha256 without the time stamp"      /* how the list hashes, said in it */

typedef struct {
    char path[NAME_ROOM];                       /* "Tactical/Projectiles/Pebble.pyc" */
    char *text;
    size_t len;
    u32 when;
    char hash[65];
    bool known;
} one;

struct script_files {
    char folder[300], name[80];
    one *file;
    int count, unknown, looks;
    size_t bytes;
    char *list;                                 /* the text of it */
    const char *mod[MODS], *end[MODS];          /* where each mod's lines are in it */
    int mods, best;                             /* the one it is, or -1 */
    struct { char path[NAME_ROOM], *names; } seen[MOST_FOLDERS];
    int folders;
    struct { char path[NAME_ROOM], *names; } place[MOST_PLACES];    /* what lies there, for ourselves */
    int places;
    bool any, fixed;
    bool link;                                  /* what was asked for last lies behind one */
    char *why, late[500];                       /* late: what is said after the start's check */
    size_t room;
    bool passing;                               /* an unknown file is as good as not there */
    char passed[NAME_ROOM];                     /* the first of those */
    bool wrong;                                 /* late says why it must not start */
};

static bool stop(script_files *f, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(f->why, f->room, fmt, ap);
    va_end(ap);
    return false;
}

static char *read_all(const char *path, size_t most, size_t *len, u32 *when)
{
    struct stat st;                             /* a file, not a pipe or a device to wait for */
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return NULL;
    FILE *in = fopen(path, "rb");
    if (!in) return NULL;
    char *text = malloc(most + 2);
    *len = text ? fread(text, 1, most + 1, in) : 0;     /* one more than allowed: too long */
    if (when) *when = (u32)st.st_mtime;
    fclose(in);
    if (!text) return NULL;
    const size_t end = *len <= most ? *len : most;
    text[end] = '\0';
    char *fits = realloc(text, end + 1);        /* it is kept, and most files are small */
    return fits ? fits : text;
}

/* --- the list --- */

/* "mod <TAB> name" begins a mod, "file <TAB> sha256 <TAB> size <TAB> path" is one of its
 * files, "end <TAB> sha256 of all before this line" ends the list. Others are for people. */
static bool read_list(script_files *f, const char *path)
{
    size_t len = 0;
    f->list = read_all(path, MOST_LIST, &len, NULL);
    if (!f->list || len > MOST_LIST)
        return stop(f, "There is no list of known scripts at %s. This version of the server comes "
                    "without one: start it without --scripts and without scripts in server.toml. "
                    "The mod's special weapons then do plain damage only", path);
    char *to = f->list;                         /* a checkout may have made the line ends longer */
    for (const char *p = f->list; p < f->list + len; p++) if (*p != '\r') *to++ = *p;
    *to = '\0';

    char hash[65], *last = strstr(f->list, "\nend\t");
    if (last) script_sha256(f->list, (size_t)(last + 1 - f->list), hash);
    if (!last || strncmp(last + 5, hash, 64) != 0 || strcmp(last + 69, "\n") != 0)
        return stop(f, "The list of known scripts %s is damaged: get it again with the server", path);
    if (!strstr(f->list, "\nhashed\t" WAY "\n"))
        return stop(f, "The list of known scripts %s is of another kind", path);
    last[1] = '\0';
    for (char *p = strstr(f->list, "\nmod\t"); p; p = strstr(p + 1, "\nmod\t")) {
        if (f->mods == MODS) return stop(f, "The list of known scripts %s has too many mods", path);
        if (f->mods) f->end[f->mods - 1] = p;
        f->mod[f->mods] = p + 1;
        f->end[f->mods++] = last;
    }
    return true;
}

static bool same_name(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return true;
}

/* 1: this mod has this very file; 0: another at this path; -1: none there */
static int in_mod(const script_files *f, int mod, const one *o)
{
    size_t n = strlen(o->path);
    int found = -1;
    for (const char *p = strstr(f->mod[mod], "\nfile\t"); p && p < f->end[mod]; p = strstr(p + 1, "\nfile\t")) {
        const char *size = p + 6 + 65, *path = strchr(size, '\t');
        if (!path || !same_name(path + 1, o->path, n) || path[1 + n] != '\n') continue;
        found = 0;                              /* more than one may be known: see the .pyc */
        if (!memcmp(p + 6, o->hash, 64) && (size_t)strtoul(size, NULL, 10) == o->len) return 1;
    }
    return found;
}

/* --- the files --- */

/* The game does not mind the case of a file's name, so nothing here does. */
static one *held(script_files *f, const char *path)
{
    size_t n = strlen(path);
    for (int i = 0; i < f->count; i++)
        if (strlen(f->file[i].path) == n && same_name(f->file[i].path, path, n)) return &f->file[i];
    return NULL;
}

/* Whether full, or a folder of it below the scripts' own, is a link. One could lead
 * anywhere on the machine. The scripts' folder itself may be one: its owner named it. */
static bool is_link(const script_files *f, char *full)
{
    for (char *p = full + strlen(f->folder) + 1; *p; ) {
        p += strcspn(p, "/");
        const char had = *p;
        bool link;
        *p = '\0';
#ifdef _WIN32
        WIN32_FIND_DATAA e;
        HANDLE it = FindFirstFileA(full, &e);
        link = it != INVALID_HANDLE_VALUE && (e.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
               (e.dwReserved0 == IO_REPARSE_TAG_SYMLINK || e.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
        if (it != INVALID_HANDLE_VALUE) FindClose(it);
#else
        struct stat st;
        link = lstat(full, &st) == 0 && S_ISLNK(st.st_mode);
#endif
        *p = had;
        if (link) return true;
        if (had) p++;
    }
    return false;
}

/* A name that Windows gives to a device whatever folder and ending it has: no script there
 * can have it, so none has it here. */
static bool is_device(const char *path)
{
    static const char *const NAME[] = { "con", "prn", "aux", "nul", "com", "lpt" };
    for (const char *p = path; ; p++) {
        size_t n = strcspn(p, "./");
        for (int i = 0; i < 6; i++)
            if (n == (i < 4 ? 3u : 4u) && same_name(p, NAME[i], 3) &&
                (n == 3 || isdigit((unsigned char)p[3]))) return true;
        p += strcspn(p, "/");
        if (!*p) return false;
    }
}

static char *read_own(script_files *f, char *full, size_t *len, u32 *when)
{
    if (is_link(f, full)) { f->link = true; return NULL; }
    return read_all(full, MOST_ONE, len, when);
}

/* Reads a file whose name may be written otherwise on the disk. at: where the part of full
 * begins that is looked for. The very name first, then the others in the order of their
 * letters, so that it is the same file each time. */
static char *read_as_named(script_files *f, char *full, size_t at, size_t *len, u32 *when)
{
    char *text = read_own(f, full, len, when);
#ifndef _WIN32                                          /* there the system does it */
    size_t n = strcspn(full + at, "/");
    const bool last = !full[at + n];
    char part[NAME_ROOM], tried[NAME_ROOM] = "", best[NAME_ROOM];
    if (text || f->link || !n || n >= sizeof(part)) return text;
    memcpy(part, full + at, n);
    part[n] = '\0';
    while (!text && !f->link) {
        full[at - 1] = '\0';
        DIR *folder = opendir(full);
        full[at - 1] = '/';
        if (!folder) break;
        best[0] = '\0';
        for (const struct dirent *e; (e = readdir(folder)) != NULL;)
            if (strlen(e->d_name) == n && same_name(e->d_name, part, n) &&
                strcmp(e->d_name, tried) > 0 && (!best[0] || strcmp(e->d_name, best) < 0))
                memcpy(best, e->d_name, n + 1);
        closedir(folder);
        if (!best[0]) break;
        memcpy(tried, best, n + 1);
        memcpy(full + at, best, n);
        text = last ? read_own(f, full, len, when)
                    : read_as_named(f, full, at + n + 1, len, when);
    }
    memcpy(full + at, part, n);
#else
    (void)at;
#endif
    return text;
}

/* False: it must not go on. Not there is fine. */
static bool take(script_files *f, const char *path)
{
    char full[600];
    if (held(f, path) || strlen(path) >= NAME_ROOM || is_device(path)) return true;
    if (++f->looks > MOST_LOOKS) return stop(f, "The scripts ask for too many files, at %s", path);
    if (f->count == MOST_FILES) return stop(f, "The scripts use more than %d files", MOST_FILES);
    one *o = &f->file[f->count];
    memset(o, 0, sizeof(*o));
    memcpy(o->path, path, strlen(path) + 1);
    snprintf(full, sizeof(full), "%s/%s", f->folder, path);
    f->link = false;
    o->text = read_as_named(f, full, strlen(f->folder) + 1, &o->len, &o->when);
    if (f->link) return stop(f, IS_LINK, path);
    if (!o->text) return true;
    f->count++;
    f->bytes += o->len;
    if (o->len > MOST_ONE || f->bytes > MOST_BYTES)
        return stop(f, "The scripts are too large, at %s", path);
    /* The game writes the time of the source into bytes 4 to 7 of a compiled file, so they
     * differ from one PC to the next. The runner never runs them. */
    bool compiled = strlen(path) > 4 && !strcmp(path + strlen(path) - 4, ".pyc") && o->len >= 8;
    char stamp[4];
    if (compiled) {
        memcpy(stamp, o->text + 4, 4);
        memset(o->text + 4, 0, 4);
    }
    script_sha256(o->text, o->len, o->hash);
    if (compiled) memcpy(o->text + 4, stamp, 4);
    return true;
}

/* The runner has these itself; the game's files of that name are never run. */
static const char *const OURS[] = { "App", "math", "nt", "string" };

/* A module's name, from inside a package or not, as the game looks for it. */
static bool take_module(script_files *f, const char *package, const char *name)
{
    char path[NAME_ROOM], file[NAME_ROOM + 16];
    int n = snprintf(path, sizeof(path), "%s%s%s", package, package[0] ? "." : "", name);
    if (n <= 0 || n >= (int)sizeof(path) - 14 || !pyi_is_name(path)) return true;
    for (size_t i = 0; i < sizeof(OURS) / sizeof(OURS[0]); i++) {
        size_t k = strlen(OURS[i]);
        if (!strncmp(path, OURS[i], k) && (!path[k] || path[k] == '.')) return true;
    }
    for (char *p = path; *p; p++) if (*p == '.') *p = '/';
    for (char *p = path; ; p++) {               /* and every package it is in */
        if (*p && *p != '/') continue;
        char had = *p;
        *p = '\0';
        static const char *const END[] = { ".pyc", ".py", "/__init__.pyc", "/__init__.py" };
        for (int i = 0; i < 4; i++) {
            snprintf(file, sizeof(file), "%s%s", path, END[i]);
            if (!take(f, file)) return false;
        }
        *p = had;
        if (!had) return true;
    }
}

/* Whether the module itself was found, not only a package it would be in. */
static bool has_module(script_files *f, const char *name)
{
    static const char *const END[] = { ".pyc", ".py", "/__init__.pyc", "/__init__.py" };
    char path[NAME_ROOM], file[NAME_ROOM + 16];
    int n = snprintf(path, sizeof(path), "%s", name);
    if (n <= 0 || n >= (int)sizeof(path)) return false;
    for (char *p = path; *p; p++) if (*p == '.') *p = '/';
    for (int i = 0; i < 4; i++) {
        snprintf(file, sizeof(file), "%s%s", path, END[i]);
        if (held(f, file)) return true;
    }
    return false;
}

/* Every name in a folder. full: the folder; at: where the part of it begins whose names may
 * be written otherwise */
typedef bool (*name_fn)(void *ctx, const char *name);
static bool each_name(char *full, size_t at, name_fn tell, void *ctx)
{
    bool good = true;
#ifdef _WIN32
    char all[620];
    WIN32_FIND_DATAA e;
    (void)at;
    snprintf(all, sizeof(all), "%s/*", full);
    HANDLE folder = FindFirstFileA(all, &e);
    if (folder == INVALID_HANDLE_VALUE) return true;
    do if (strcmp(e.cFileName, "..")) good = tell(ctx, e.cFileName);
    while (good && FindNextFileA(folder, &e));
    FindClose(folder);
#else
    const size_t n = strcspn(full + at, "/");
    if (n) {                                            /* all folders of that name */
        const char had = full[at - 1];
        char part[NAME_ROOM];
        if (n >= sizeof(part)) return true;
        memcpy(part, full + at, n);
        full[at - 1] = '\0';
        DIR *folder = opendir(full);
        full[at - 1] = had;
        if (!folder) return true;
        for (const struct dirent *e; good && (e = readdir(folder)) != NULL;) {
            if (strlen(e->d_name) != n || !same_name(e->d_name, part, n)) continue;
            memcpy(full + at, e->d_name, n);
            good = each_name(full, at + n + (full[at + n] == '/'), tell, ctx);
        }
        memcpy(full + at, part, n);
        closedir(folder);
        return good;
    }
    DIR *folder = opendir(full);
    if (!folder) return true;
    for (const struct dirent *e; good && (e = readdir(folder)) != NULL;)
        if (strcmp(e->d_name, "..")) good = tell(ctx, e->d_name);
    closedir(folder);
#endif
    return good;
}

/* The part of "scripts/Weapons/Extra" below the scripts' folder, as "Weapons/Extra", or "". */
static const char *below_scripts(const char *path, char out[NAME_ROOM])
{
    size_t n = strlen(path);
    out[0] = '\0';
    if (n < 9 || n >= NAME_ROOM || !same_name(path, "scripts", 7) || !strchr("/\\", path[7])) return out;
    memcpy(out, path + 8, n - 7);
    n -= 8;
    for (char *p = out; *p; p++) {
        if (*p == '\\') *p = '/';
        if (*p == '.' || *p == ':') out[0] = '\0';     /* no way out of it, and none has a dot */
    }
    while (n && out[n - 1] == '/') out[--n] = '\0';
    if (out[0] == '/' || strstr(out, "//")) out[0] = '\0';
    return out;
}

/* --- what is known of them --- */

static bool ends(const char *s, const char *with)
{
    size_t n = strlen(s), k = strlen(with);
    return n >= k && !strcmp(s + n - k, with);
}

/* A compiled file that was not made from the source beside it as it is: the game has not used
 * the script since the mod came in, and makes a new one when it does. */
static bool left_over(script_files *f, const one *o)
{
    char source[NAME_ROOM];
    size_t n = strlen(o->path);
    if (!ends(o->path, ".pyc") || o->len < 8) return false;
    snprintf(source, sizeof(source), "%.*s", (int)(n - 1), o->path);
    const one *s = held(f, source);
    const u8 *b = (const u8 *)o->text + 4;
    return s && f->best >= 0 && in_mod(f, f->best, s) == 1 &&
           s->when != ((u32)b[0] | (u32)b[1] << 8 | (u32)b[2] << 16 | (u32)b[3] << 24);
}
#define PLAY_ONCE "The script %s has no compiled file yet made from it as it is: the game makes it when " \
                  "it uses the script. Play once with the mod in this folder"

static bool judge(script_files *f)
{
    int best = -1, most = 0;                    /* best: the mod with the most of them */
    for (int m = 0; m < f->mods; m++) {
        int n = 0;
        for (int i = 0; i < f->count; i++) n += in_mod(f, m, &f->file[i]) == 1;
        if (n > most) { most = n; best = m; }
    }
    if (best >= 0) snprintf(f->name, sizeof(f->name), "%.*s", (int)strcspn(f->mod[best] + 4, "\t\n"), f->mod[best] + 4);

    f->best = best;

    const one *first = NULL;
    for (int i = 0; i < f->count; i++) {
        one *o = &f->file[i];
        o->known = best >= 0 && in_mod(f, best, o) == 1;
        if (o->known) continue;
        f->unknown++;
        if (!first) first = o;
    }
    if (first && !f->any && left_over(f, first)) return stop(f, PLAY_ONCE, first->path);
    if (first && !f->any)
        return stop(f, "The script %s is %s (%d of %d files are not known; the others are those of %s). "
                    PUT_BACK "run files nobody has looked at", first->path,
                    best >= 0 && in_mod(f, best, first) == 0 ? "changed" : "not a known one",
                    f->unknown, f->count, f->name[0] ? f->name : "no mod on the list");
    /* A source alone: the game makes the compiled file when it first uses it. */
    for (int i = 0; i < f->count; i++) {
        char made[NAME_ROOM + 1];
        if (!ends(f->file[i].path, ".py")) continue;
        snprintf(made, sizeof(made), "%.*sc", NAME_ROOM - 1, f->file[i].path);
        if (!held(f, made))
            return stop(f, PLAY_ONCE, f->file[i].path);
    }
    return true;
}

script_files *script_files_open(const char *folder, const char *list, const char *const *modules,
                                int count, bool any, char *why, size_t room)
{
    script_files *f = calloc(1, sizeof(*f));
    why[0] = '\0';
    if (!f) return NULL;
    f->any = any;
    f->why = why;
    f->room = room;
    snprintf(f->folder, sizeof(f->folder), "%s", folder);
    f->file = calloc(MOST_FILES, sizeof(*f->file));
    bool good = f->file && read_list(f, list);
    for (int i = 0; good && i < count; i++) {
        good = take_module(f, "", modules[i]);
        if (good && !has_module(f, modules[i])) good = stop(f, "There is no script %s in %s", modules[i], folder);
    }
    if (good && judge(f)) {
        f->why = f->late;
        f->room = sizeof(f->late);
        return f;
    }
    script_files_close(f);
    return NULL;
}

void script_files_close(script_files *f)
{
    if (!f) return;
    for (int i = 0; f->file && i < f->count; i++) free(f->file[i].text);
    free(f->file);
    for (int i = 0; i < f->folders; i++) free(f->seen[i].names);
    for (int i = 0; i < f->places; i++) free(f->place[i].names);
    free(f->list);
    free(f);
}

const char *script_files_name(const script_files *f) { return f->name; }
int script_files_count(const script_files *f) { return f->count; }
int script_files_unknown(const script_files *f) { return f->unknown; }

const char *script_unknown(const script_files *f, int i)
{
    for (int k = 0; k < f->count; k++)
        if (!f->file[k].known && !i--) return f->file[k].path;
    return "";
}

/* Why the server must not start: the first thing counts. */
static void wrong(script_files *f, const char *fmt, ...)
{
    if (f->wrong || f->any) return;
    f->wrong = true;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(f->late, sizeof(f->late), fmt, ap);
    va_end(ap);
}

static void pass(script_files *f, const char *path)
{
    if (!f->passed[0]) snprintf(f->passed, sizeof(f->passed), "%s", path);
}

/* A file a script asks for as it is imported or first called. Until the server has started it
 * is read then, and held against the list like the others. */
static const one *asked_for(script_files *f, const char *path)
{
    const int had = f->count;
    if (f->fixed || f->wrong) return NULL;
    if (!take(f, path)) { f->wrong = true; return NULL; }
    if (f->count == had) return NULL;
    one *o = &f->file[had];
    o->known = f->best >= 0 && in_mod(f, f->best, o) == 1;
    if (o->known) return o;
    if (f->passing && !f->any) {                /* whoever asks later hears of it */
        pass(f, path);
        f->bytes -= o->len;
        free(o->text);
        o->text = NULL;
        f->count = had;
        return NULL;
    }
    f->unknown++;
    if (left_over(f, o)) wrong(f, PLAY_ONCE, path);
    wrong(f, "The script %s is %s (the others are those of %s). " PUT_BACK "run files nobody has looked at",
          path, f->best >= 0 && in_mod(f, f->best, o) == 0 ? "changed" : "not a known one", f->name);
    return f->any ? o : NULL;
}

/* What was read at the start, and no more. */
static char *give(void *ctx, const char *path, size_t *len, u32 *when)
{
    script_files *f = ctx;
    const one *o = held(f, path);
    if (!o) o = asked_for(f, path);
    if (!o) return NULL;
    if (ends(path, ".py")) {
        /* Beside a known compiled file it has nothing to say: that one is what the game
         * makes of it, whatever the clock said when it was unpacked. */
        char made[NAME_ROOM + 1];
        snprintf(made, sizeof(made), "%.*sc", NAME_ROOM - 1, path);
        const one *c = held(f, made);
        if (!c) c = asked_for(f, made);
        if (!c && f->passing && !f->any) {
            pass(f, path);
            return NULL;
        }
        if (!c) wrong(f, PLAY_ONCE, path);
        if (c && c->known && o->known) return NULL;
    }
    char *text = malloc(o->len + 1);
    if (!text) return NULL;
    memcpy(text, o->text, o->len);
    text[o->len] = '\0';
    *len = o->len;
    *when = o->when;
    return text;
}

static int by_name(const void *a, const void *b)
{
    const char *x = *(const char *const *)a, *y = *(const char *const *)b;
    while (*x && toupper((unsigned char)*x) == toupper((unsigned char)*y)) x++, y++;
    return toupper((unsigned char)*x) - toupper((unsigned char)*y);
}

typedef struct { char **name; int count; size_t bytes; bool full, found; } names;

static bool add_name(void *ctx, const char *name)
{
    names *all = ctx;
    size_t n = strlen(name);
    if (!strcmp(name, ".")) return all->found = true;       /* the folder itself: it may be empty */
    if (all->count == MOST_NAMES || (all->name[all->count] = malloc(n + 1)) == NULL) return !(all->full = true);
    memcpy(all->name[all->count++], name, n + 1);
    all->bytes += n + 1;
    return true;
}

static bool has_name(const names *all, const char *name, size_t n)
{
    for (int i = 0; i < all->count; i++)
        if (strlen(all->name[i]) == n && same_name(all->name[i], name, n)) return true;
    return false;
}

/* Are those the names the mod has there? A compiled file beside its source is none of the
 * mod's: the game writes it. */
static bool known_names(const script_files *f, const char *folder, const names *all)
{
    char *text = malloc(all->bytes + 1), *to = text, hash[65];
    if (!text || f->best < 0) { free(text); return false; }
    for (int i = 0; i < all->count; i++) {
        const char *s = all->name[i];
        size_t n = strlen(s);
        if (n > 4 && same_name(s + n - 4, ".pyc", 4) && has_name(all, s, n - 1)) continue;
        while (*s) *to++ = (char)tolower((unsigned char)*s++);
        *to++ = '\n';
    }
    script_sha256(text, (size_t)(to - text), hash);
    free(text);
    size_t n = strlen(folder);
    for (const char *p = strstr(f->mod[f->best], "\nfolder\t"); p && p < f->end[f->best];
         p = strstr(p + 1, "\nfolder\t"))
        if (!memcmp(p + 8, hash, 64) && p[72] == '\t' && same_name(p + 73, folder, n) && p[73 + n] == '\n')
            return true;
    return false;
}

/* What lies in a folder, in the order a Windows disk has. Names only, as they were when a
 * script first asked, and no more of them once the server has started. */
static char *names_in(void *ctx, const char *path)
{
    script_files *f = ctx;
    char folder[NAME_ROOM], full[600];
    if (!below_scripts(path, folder)[0] || is_device(folder)) return NULL;
    int at = 0;
    while (at < f->folders && (strlen(f->seen[at].path) != strlen(folder) ||
                               !same_name(f->seen[at].path, folder, strlen(folder)))) at++;
    if (at == f->folders) {
        if (f->fixed || f->folders == MOST_FOLDERS) return NULL;
        snprintf(full, sizeof(full), "%s/%s", f->folder, folder);
        if (is_link(f, full)) {
            if (!f->wrong) stop(f, IS_LINK, folder);
            f->wrong = true;
            return NULL;
        }
        names all = { .name = calloc(MOST_NAMES, sizeof(char *)) };
        if (!all.name) return NULL;
        each_name(full, strlen(f->folder) + 1, add_name, &all);
        qsort(all.name, (size_t)all.count, sizeof(char *), by_name);
        if (!all.found) { free(all.name); return NULL; }
        char *text = !all.full ? malloc(all.bytes + 1) : NULL, *to = text;
        if (text) *text = '\0';
        const bool known = known_names(f, folder, &all), passed = !known && f->passing && !f->any;
        if (!known && !passed) wrong(f, "The folder scripts/%s has other files in it than the mod. " PUT_BACK
                             "take what is there", folder);
        for (int i = 0; i < all.count; i++) {
            if (text) to += snprintf(to, all.bytes + 1 - (size_t)(to - text), "%s\n", all.name[i]);
            free(all.name[i]);
        }
        free(all.name);
        if (passed) {
            pass(f, folder);
            free(text);
            return NULL;
        }
        if (!text) return NULL;
        memcpy(f->seen[at].path, folder, sizeof(folder));
        f->seen[at].names = text;
        f->folders++;
    }
    if (f->wrong) return NULL;
    char *copy = malloc(strlen(f->seen[at].names) + 1);
    return copy ? strcpy(copy, f->seen[at].names) : NULL;
}

/* Whether such a script lies there. No script hears of it: if it is taken, it is read and
 * checked like any other. */
static bool is_there(void *ctx, const char *path)
{
    script_files *f = ctx;
    const char *name = strrchr(path, '/');
    char folder[NAME_ROOM], full[600];
    if (!name || f->fixed || is_device(path)) return false;
    snprintf(folder, sizeof(folder), "%.*s", (int)(name++ - path), path);
    int at = 0;
    while (at < f->places && strcmp(f->place[at].path, folder)) at++;
    if (at == f->places) {
        if (f->places == MOST_PLACES) return false;
        names all = { .name = calloc(MOST_NAMES, sizeof(char *)) };
        if (!all.name) return false;
        snprintf(full, sizeof(full), "%s/%s", f->folder, folder);
        if (!is_link(f, full)) each_name(full, strlen(f->folder) + 1, add_name, &all);
        char *to = malloc(all.bytes + 2);
        f->place[at].names = to;
        if (to) *to++ = '\n', *to = '\0';
        for (int i = 0; i < all.count; i++) {
            if (to) to += snprintf(to, strlen(all.name[i]) + 2, "%s\n", all.name[i]);
            free(all.name[i]);
        }
        free(all.name);
        memcpy(f->place[at].path, folder, sizeof(folder));
        f->places++;
    }
    const size_t n = strlen(name);
    for (const char *p = f->place[at].names; p && *p; p = strchr(p + 1, '\n'))
        if (same_name(p + 1, name, n) && (same_name(p + 1 + n, ".py\n", 4) || same_name(p + 1 + n, ".pyc\n", 5))) return true;
    return false;
}

const char *script_files_fix(script_files *f)
{
    f->fixed = true;
    return f->wrong ? f->late : NULL;
}

static const char *pass_over(void *ctx, bool on)
{
    script_files *f = ctx;
    f->passing = on;
    if (on) f->passed[0] = '\0';
    return f->passed[0] ? f->passed : NULL;
}

void script_files_host(script_files *f, py_host *host)
{
    host->pass_over = pass_over;
    host->read = give;
    host->list = names_in;
    host->there = is_there;
    host->ctx = f;
}
