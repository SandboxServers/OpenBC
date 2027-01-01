#include "openbc/mode_toml.h"
#include "openbc/config.h"
#include "toml/toml.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODE_FILE_MAX = 64 * 1024 };

static bool fail(const char *path, const char *where, const char *message,
                 char *why, size_t room)
{
    if (why && room) snprintf(why, room, "%s: %s%s", path, where, message);
    return false;
}

static bool key_is(const char *key, int len, const char *expected)
{
    return (size_t)len == strlen(expected) && memcmp(key, expected, (size_t)len) == 0;
}

static bool read_string(const toml_table_t *table, const char *key,
                        char *dst, size_t cap)
{
    toml_value_t value = toml_table_string(table, key);
    if (!value.ok) return false;

    size_t len = (size_t)value.u.sl;
    bool valid = len < cap && !memchr(value.u.s, '\0', len);
    if (valid) memcpy(dst, value.u.s, len + 1);
    free(value.u.s);
    return valid;
}

static bool read_bool(const toml_table_t *table, const char *key, bool *out)
{
    toml_value_t value = toml_table_bool(table, key);
    if (!value.ok) return false;
    *out = value.u.b;
    return true;
}

static bool read_int(const toml_table_t *table, const char *key,
                     int min, int max, bool unlimited, int *out)
{
    toml_value_t value = toml_table_int(table, key);
    if (!value.ok || ((value.u.i < min || value.u.i > max) &&
                      !(unlimited && value.u.i == -1))) return false;
    *out = (int)value.u.i;
    return true;
}

static bool mission_path(const char *script)
{
    bool start = true;
    for (; *script; ++script) {
        unsigned char c = (unsigned char)*script;
        if (c == '.' && !start) {
            start = true;
        } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   c == '_' || (!start && c >= '0' && c <= '9')) {
            start = false;
        } else {
            return false;
        }
    }
    return !start;
}

static const char *read_mode(const toml_table_t *table, obc_mode_file_t *result)
{
    int team_count = -1;
    for (int i = 0; i < toml_table_len(table); ++i) {
        int len;
        const char *key = toml_table_key(table, i, &len);
        if (key_is(key, len, "name")) {
            if (!read_string(table, key, result->name, sizeof(result->name)))
                return "name must be a string of at most 63 bytes";
        } else if (key_is(key, len, "description")) {
            if (!read_string(table, key, result->description, sizeof(result->description)))
                return "description must be a string of at most 255 bytes";
        } else if (key_is(key, len, "script")) {
            if (!read_string(table, key, result->script, sizeof(result->script)) || !result->script[0])
                return "script must be a string of at most 63 bytes";
        } else if (key_is(key, len, "respawn_time")) {
            if (!read_int(table, key, 0, 3600, false, &result->respawn_time))
                return "invalid respawn_time";
        } else if (key_is(key, len, "overrides")) {
            const toml_table_t *t = toml_table_table(table, key);
            if (!t) return "expected [mode.overrides]";
            for (int j = 0; j < toml_table_len(t); ++j) {
                int n;
                const char *k = toml_table_key(t, j, &n);
                bool b;
                if (!read_bool(t, k, &b)) return "override must be boolean";
                if (key_is(k, n, "collision_damage")) result->collision_damage = b;
                else if (key_is(k, n, "friendly_fire")) result->friendly_fire = b;
                else return "unknown mode override";
            }
        } else if (key_is(key, len, "teams")) {
            if (!read_bool(table, key, &result->mode.teams)) return "teams must be a boolean";
        } else if (key_is(key, len, "team_count")) {
            if (!read_int(table, key, 0, 2, false, &team_count) || team_count == 1)
                return "team_count must be 0 or 2";
        } else if (key_is(key, len, "side0_faction")) {
            if (!read_string(table, key, result->mode.side0_faction,
                             sizeof(result->mode.side0_faction)) ||
                strpbrk(result->mode.side0_faction, "\"\\\r\n"))
                return "side0_faction must be a string of at most 31 bytes without quotes, backslashes or line breaks";
        } else if (key_is(key, len, "starbase")) {
            if (!read_int(table, key, 0, 255, false, &result->mode.starbase))
                return "starbase must be a species number from 0 to 255";
        } else if (key_is(key, len, "short_name")) {
            if (!read_string(table, key, result->mode.short_name,
                             sizeof(result->mode.short_name)))
                return "short_name must be a string of at most 11 bytes";
        } else if (key_is(key, len, "by_script")) {
            if (!read_bool(table, key, &result->mode.by_script)) return "by_script must be a boolean";
        } else if (key_is(key, len, "spectators")) {
            if (!read_bool(table, key, &result->mode.spectators)) return "spectators must be a boolean";
        } else if (key_is(key, len, "default_frag_limit")) {
            if (!read_int(table, key, 1, OBC_ROUND_LIMIT_MAX, true, &result->default_frag_limit))
                return "default_frag_limit must be -1 or an integer from 1 to 254";
        } else if (key_is(key, len, "default_time_limit")) {
            if (!read_int(table, key, 1, OBC_ROUND_LIMIT_MAX, true, &result->default_time_limit))
                return "default_time_limit must be -1 or an integer from 1 to 254";
        } else {
            return "unknown field";
        }
    }

    if (!result->name[0]) return "name is required and must be nonempty";
    if (result->script[0] && !mission_path(result->script)) return "script must be a mission module name";
    if (team_count >= 0 && team_count != (result->mode.teams ? 2 : 0))
        return "team_count must agree with teams";
    if (!result->mode.teams && (result->mode.starbase || result->mode.side0_faction[0]))
        return "starbase and side0_faction require teams";
    return NULL;
}

static bool read_document(const toml_table_t *root, obc_mode_file_t *result,
                          const char *path, char *why, size_t room)
{
    const toml_table_t *mode = toml_table_table(root, "mode");
    const toml_array_t *handlers = toml_table_array(root, "handlers");
    if (!mode) return fail(path, "", "[mode] table is required", why, room);

    for (int i = 0; i < toml_table_len(root); ++i) {
        int len;
        const char *key = toml_table_key(root, i, &len);
        if (key_is(key, len, "mode")) continue;
        if (!key_is(key, len, "handlers"))
            return fail(path, "", "unknown top-level field", why, room);
        if (!handlers || (handlers->nitem && handlers->kind != 't'))
            return fail(path, "", "handlers must be an array of tables", why, room);
    }

    const char *wrong = read_mode(mode, result);
    return wrong ? fail(path, "[mode].", wrong, why, room) : true;
}

bool obc_mode_read(const char *path, obc_mode_file_t *out, char *why, size_t room)
{
    if (why && room) why[0] = '\0';
    if (!path || !*path || !out)
        return fail("mode TOML", "", "path and output are required", why, room);

    char *text = malloc(MODE_FILE_MAX + 1u);
    if (!text) return fail(path, "", "out of memory", why, room);

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        int error = errno;
        free(text);
        return fail(path, "cannot open: ", strerror(error), why, room);
    }
    size_t len = fread(text, 1, MODE_FILE_MAX + 1u, fp);
    bool unreadable = ferror(fp) != 0;
    if (fclose(fp) != 0) unreadable = true;
    if (unreadable || len > MODE_FILE_MAX || memchr(text, '\0', len)) {
        const char *message = unreadable ? "cannot read file" :
            len > MODE_FILE_MAX ? "file exceeds 64 KiB" : "file contains a NUL byte";
        free(text);
        return fail(path, "", message, why, room);
    }

    text[len] = '\0';
    char error[256] = "invalid TOML";
    toml_table_t *root = toml_parse(text, error, sizeof(error));
    free(text);
    if (!root) return fail(path, "", error, why, room);

    obc_mode_file_t result = { .default_frag_limit = -1, .default_time_limit = -1,
                               .collision_damage = -1, .friendly_fire = -1, .respawn_time = -1 };
    bool ok = read_document(root, &result, path, why, room);
    toml_free(root);
    if (ok) *out = result;
    return ok;
}
