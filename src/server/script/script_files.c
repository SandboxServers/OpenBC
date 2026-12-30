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
#else
#  include <dirent.h>
#endif

#define MOST_FILES 1000
#define MOST_ONE   (512 * 1024)                 /* bytes in one file */
#define MOST_BYTES (24 * 1024 * 1024)           /* in all of them */
#define MOST_LIST  (4 * 1024 * 1024)
#define MOST_LOOKS 40000                        /* files asked for, there or not */
#define MODS       32                           /* on the list */
#define NAME_ROOM  224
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
    int called;                                 /* the first so many: those the server calls */
    size_t bytes;
    char *list;                                 /* the text of it */
    const char *mod[MODS], *end[MODS];          /* where each mod's lines are in it */
    int mods;
    bool any;
    char *why;
    size_t room;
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
    if (text) text[*len <= most ? *len : most] = '\0';
    return text;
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
                    "Nothing is lost by that, as no script is run yet", path);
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

/* Reads a file whose name may be written otherwise on the disk. at: where the part of full
 * begins that is looked for. The very name first, then the others in the order of their
 * letters, so that it is the same file each time. */
static char *read_as_named(char *full, size_t at, size_t *len, u32 *when)
{
    char *text = read_all(full, MOST_ONE, len, when);
#ifndef _WIN32                                          /* there the system does it */
    size_t n = strcspn(full + at, "/");
    const bool last = !full[at + n];
    char part[NAME_ROOM], tried[NAME_ROOM] = "", best[NAME_ROOM];
    if (text || !n || n >= sizeof(part)) return text;
    memcpy(part, full + at, n);
    part[n] = '\0';
    while (!text) {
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
        text = last ? read_all(full, MOST_ONE, len, when)
                    : read_as_named(full, at + n + 1, len, when);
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
    if (held(f, path) || strlen(path) >= NAME_ROOM) return true;
    if (++f->looks > MOST_LOOKS) return stop(f, "The scripts ask for too many files, at %s", path);
    if (f->count == MOST_FILES) return stop(f, "The scripts use more than %d files", MOST_FILES);
    one *o = &f->file[f->count];
    memset(o, 0, sizeof(*o));
    memcpy(o->path, path, strlen(path) + 1);
    snprintf(full, sizeof(full), "%s/%s", f->folder, path);
    o->text = read_as_named(full, strlen(f->folder) + 1, &o->len, &o->when);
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

/* Every script that lies in a folder itself. */
static bool take_file_of(script_files *f, const char *package, const char *name)
{
    char module[NAME_ROOM];
    size_t n = strlen(name), end = n > 3 && same_name(name + n - 3, ".py", 3) ? 3
                                 : n > 4 && same_name(name + n - 4, ".pyc", 4) ? 4 : 0;
    if (!end || n >= sizeof(module)) return true;
    snprintf(module, sizeof(module), "%.*s", (int)(n - end), name);
    return !!strchr(module, '.') || take_module(f, package, module);
}

/* full: the folder; at: where the part of it begins whose names may be written otherwise */
static bool take_all_in(script_files *f, char *full, size_t at, const char *package)
{
    bool good = true;
#ifdef _WIN32
    char all[620];
    WIN32_FIND_DATAA e;
    (void)at;
    snprintf(all, sizeof(all), "%s/*", full);
    HANDLE folder = FindFirstFileA(all, &e);
    if (folder == INVALID_HANDLE_VALUE) return true;
    do good = take_file_of(f, package, e.cFileName);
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
            good = take_all_in(f, full, at + n + (full[at + n] == '/'), package);
        }
        memcpy(full + at, part, n);
        closedir(folder);
        return good;
    }
    DIR *folder = opendir(full);
    if (!folder) return true;
    for (const struct dirent *e; good && (e = readdir(folder)) != NULL;)
        good = take_file_of(f, package, e->d_name);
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

/* A script can also look into a folder and import what lies there, as Orion Delta does with
 * the effects of its weapons. Where a script the server calls names a folder of scripts, all
 * in it are taken. One that is only imported names many it does not look into by itself, the
 * ships' and the menus': it finds no such folder. */
static bool take_folder(script_files *f, const char *named)
{
    char path[NAME_ROOM], full[600];
    if (!below_scripts(named, path)[0]) return true;
    if (++f->looks > MOST_LOOKS) return stop(f, "The scripts ask for too many files, at %s", path);
    snprintf(full, sizeof(full), "%s/%s", f->folder, path);
    for (char *p = path; *p; p++) if (*p == '/') *p = '.';
    return !pyi_is_name(path) || take_all_in(f, full, strlen(f->folder) + 1, path);
}

/* All that a piece of code can import by name. */
static bool take_imports(script_files *f, const py_code *c, const char *package, bool called)
{
    enum { WITH_ARG = 90, IMPORT_NAME = 107, IMPORT_FROM = 108 };
    const u8 *b = (const u8 *)c->code->s;
    const char *from = "";
    for (u32 i = 0; i < c->code->len; i += b[i] >= WITH_ARG ? 3 : 1) {
        if ((b[i] != IMPORT_NAME && b[i] != IMPORT_FROM) || i + 2 >= c->code->len) continue;
        int which = b[i + 1] | b[i + 2] << 8;
        if (which >= c->names->n) continue;
        const char *name = py_text(c->names->v[which]);
        char whole[NAME_ROOM];
        if (b[i] == IMPORT_NAME) from = name;
        snprintf(whole, sizeof(whole), "%.100s%s%.100s", b[i] == IMPORT_NAME ? "" : from,
                 b[i] == IMPORT_NAME ? "" : ".", name);
        if (!take_module(f, "", whole) || (package[0] && !take_module(f, package, whole))) return false;
    }
    for (int i = 0; i < c->consts->n; i++) {
        const py_val v = c->consts->v[i];
        if (v.kind == PY_CODE && !take_imports(f, (const py_code *)v.u.o, package, called)) return false;
        if (called && v.kind == PY_STR && !take_folder(f, py_text(v))) return false;
    }
    return true;
}

/* Read what a compiled file imports. It is not run, and one that cannot be read has none.
 * One that is on no list is not even read, unless unknown ones are wanted: the start fails
 * for it later, when it can be said how many there are. */
static bool follow(script_files *f, int i)
{
    const char *path = f->file[i].path;
    size_t n = strlen(path);
    bool known = f->any;
    if (n < 4 || strcmp(path + n - 4, ".pyc")) return true;
    for (int m = 0; !known && m < f->mods; m++) known = in_mod(f, m, &f->file[i]) == 1;
    if (!known) return true;
    char package[NAME_ROOM];
    snprintf(package, sizeof(package), "%s", path);
    char *cut = strrchr(package, '/');
    if (cut) *cut = '\0'; else package[0] = '\0';
    for (char *p = package; *p; p++) if (*p == '/') *p = '.';

    py_host none = { .memory = 32 * 1024 * 1024 };
    py_vm *vm = py_new(&none);
    if (!vm) return stop(f, "There is not enough memory for the scripts");
    volatile bool good = true;
    if (!setjmp(vm->out)) {
        vm->inside = true;
        const py_code *c = pyi_unmarshal(vm, f->file[i].text, f->file[i].len);
        vm->inside = false;
        if (c) good = take_imports(f, c, package, i < f->called);
    }
    py_free(vm);
    return good;
}

/* --- what is known of them --- */

static bool ends(const char *s, const char *with)
{
    size_t n = strlen(s), k = strlen(with);
    return n >= k && !strcmp(s + n - k, with);
}

static bool judge(script_files *f)
{
    int best = -1, most = 0;
    for (int m = 0; m < f->mods; m++) {
        int n = 0;
        for (int i = 0; i < f->count; i++) n += in_mod(f, m, &f->file[i]) == 1;
        if (n > most) { most = n; best = m; }
    }
    if (best >= 0) snprintf(f->name, sizeof(f->name), "%.*s", (int)strcspn(f->mod[best] + 4, "\t\n"), f->mod[best] + 4);

    const one *first = NULL;
    for (int i = 0; i < f->count; i++) {
        one *o = &f->file[i];
        o->known = best >= 0 && in_mod(f, best, o) == 1;
        if (o->known) continue;
        f->unknown++;
        if (!first) first = o;
    }
    if (first && !f->any)
        return stop(f, "The script %s is %s (%d of %d files are not known; the others are those of %s). "
                    "Put the mod's own files back, or start with --allow-unknown-scripts to run "
                    "files nobody has looked at", first->path,
                    best >= 0 && in_mod(f, best, first) == 0 ? "changed" : "not a known one",
                    f->unknown, f->count, f->name[0] ? f->name : "no mod on the list");
    /* A source alone: the game makes the compiled file when it first uses it. */
    for (int i = 0; i < f->count; i++) {
        char made[NAME_ROOM + 1];
        if (!ends(f->file[i].path, ".py")) continue;
        snprintf(made, sizeof(made), "%.*sc", NAME_ROOM - 1, f->file[i].path);
        if (!held(f, made))
            return stop(f, "The script %s has no compiled file yet: the game makes it when it uses "
                        "the script. Play once with the mod in this folder", f->file[i].path);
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
    f->called = f->count;
    for (int i = 0; good && i < f->count; i++) good = follow(f, i);
    if (good && judge(f)) return f;
    script_files_close(f);
    return NULL;
}

void script_files_close(script_files *f)
{
    if (!f) return;
    for (int i = 0; f->file && i < f->count; i++) free(f->file[i].text);
    free(f->file);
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

/* What was read at the start, and no more. */
static char *give(void *ctx, const char *path, size_t *len, u32 *when)
{
    script_files *f = ctx;
    const one *o = held(f, path);
    if (!o) return NULL;
    if (ends(path, ".py")) {
        /* Beside a known compiled file it has nothing to say: that one is what the game
         * makes of it, whatever the clock said when it was unpacked. */
        char made[NAME_ROOM + 1];
        snprintf(made, sizeof(made), "%.*sc", NAME_ROOM - 1, path);
        const one *c = held(f, made);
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
    while (*x && tolower((unsigned char)*x) == tolower((unsigned char)*y)) x++, y++;
    return tolower((unsigned char)*x) - tolower((unsigned char)*y);
}

/* The names in a folder, of the files read at the start; in the order a Windows disk has. */
static char *names_in(void *ctx, const char *path)
{
    const script_files *f = ctx;
    char folder[NAME_ROOM];
    size_t n = strlen(below_scripts(path, folder)), room = 1;
    if (!n) return NULL;
    const char **name = calloc((size_t)f->count + 1, sizeof(*name));
    int count = 0;
    for (int i = 0; name && i < f->count; i++) {
        const char *p = f->file[i].path;
        if (strlen(p) <= n + 1 || !same_name(p, folder, n) || p[n] != '/' || strchr(p + n + 1, '/')) continue;
        name[count++] = p + n + 1;
        room += strlen(p + n + 1) + 1;
    }
    char *text = count ? malloc(room) : NULL, *to = text;
    if (text) {
        qsort(name, (size_t)count, sizeof(*name), by_name);
        for (int i = 0; i < count; i++) to += snprintf(to, room - (size_t)(to - text), "%s\n", name[i]);
    }
    free(name);
    return text;
}

void script_files_host(script_files *f, py_host *host)
{
    host->read = give;
    host->list = names_in;
    host->ctx = f;
}
