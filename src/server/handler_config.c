#include "openbc/handler_config.h"
#include "toml/toml.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HANDLER_FILE_MAX (1024UL * 1024UL)

static bool has_key(const toml_table_t *table, const char *key)
{
    size_t size = strlen(key);
    for (int i = 0; i < toml_table_len(table); i++) {
        int len;
        const char *name = toml_table_key(table, i, &len);
        if ((size_t)len == size && memcmp(name, key, size) == 0)
            return true;
    }
    return false;
}

static bool read_name(const toml_table_t *table, const char *key,
                      char *dst, size_t room)
{
    toml_value_t value = toml_table_string(table, key);
    if (!value.ok)
        return false;

    size_t len = (size_t)value.u.sl;
    bool valid = len > 0 && len < room && !memchr(value.u.s, '\0', len);
    if (valid)
        memcpy(dst, value.u.s, len + 1);
    free(value.u.s);
    return valid;
}

static const char *read_binding(const toml_table_t *table, obc_binding_t *item)
{
    if (!table || table->readonly)
        return "expected a [[handlers]] table";

    if (!read_name(table, "event", item->event, sizeof(item->event)))
        return "invalid event name";
    if (!read_name(table, "module", item->module, sizeof(item->module)))
        return "invalid module name";
    if (!read_name(table, "handler", item->handler, sizeof(item->handler)))
        return "invalid handler name";

    int known = 3;
    item->priority = 50;
    item->optional = false;
    if (has_key(table, "priority")) {
        toml_value_t priority = toml_table_int(table, "priority");
        /* toml-c's integer conversion also accepts a bare sign as zero. */
        for (int i = 0; i < table->nkval; i++) {
            const toml_keyval_t *field = table->kval[i];
            if (strcmp(field->key, "priority") == 0 &&
                (strcmp(field->val, "+") == 0 || strcmp(field->val, "-") == 0))
                priority.ok = false;
        }
        if (!priority.ok || priority.u.i < 0 || priority.u.i > 255)
            return "priority must be an integer from 0 to 255";
        item->priority = (int)priority.u.i;
        known++;
    }
    if (has_key(table, "optional")) {
        toml_value_t optional = toml_table_bool(table, "optional");
        if (!optional.ok)
            return "optional must be a boolean";
        item->optional = optional.u.b;
        known++;
    }
    return toml_table_len(table) == known ? NULL : "unknown binding field";
}

static toml_table_t *read_document(const char *path, char error[256])
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        snprintf(error, 256, "cannot open TOML file");
        return NULL;
    }

    toml_table_t *root = NULL;
    char *text = malloc(HANDLER_FILE_MAX + 1);
    if (!text) {
        snprintf(error, 256, "out of memory");
    } else {
        size_t len = fread(text, 1, HANDLER_FILE_MAX + 1, fp);
        if (ferror(fp)) {
            snprintf(error, 256, "cannot read TOML file");
        } else if (len > HANDLER_FILE_MAX) {
            snprintf(error, 256, "TOML file exceeds 1 MiB");
        } else if (memchr(text, '\0', len)) {
            snprintf(error, 256, "TOML file contains a NUL byte");
        } else {
            text[len] = '\0';
            root = toml_parse(text, error, 256);
        }
        free(text);
    }
    fclose(fp);
    return root;
}

bool obc_handlers_read(const char *path, obc_handlers_t *out,
                       char *why, size_t room)
{
    char parse_error[256] = "invalid TOML";
    const char *error = NULL;
    int index = 0;
    toml_table_t *root = NULL;

    if (why && room)
        why[0] = '\0';
    if (out)
        out->count = 0;
    if (!out || !path || !*path) {
        error = "path and output are required";
        goto done;
    }

    root = read_document(path, parse_error);
    if (!root) {
        error = parse_error;
        goto done;
    }
    if (!has_key(root, "handlers"))
        goto done;

    const toml_array_t *array = toml_table_array(root, "handlers");
    if (!array || (array->kind != 't' && toml_array_len(array) != 0)) {
        error = "handlers must be an array of tables";
        goto done;
    }

    int count = toml_array_len(array);
    if (count > OBC_HANDLERS_MAX) {
        error = "handlers exceeds 64 bindings";
        goto done;
    }

    for (int i = 0; i < count; i++) {
        index = i + 1;
        obc_binding_t *item = &out->items[i];
        error = read_binding(toml_array_table(array, i), item);
        if (error)
            goto done;

        for (int j = 0; j < i; j++) {
            const obc_binding_t *prev = &out->items[j];
            if (strcmp(prev->event, item->event) == 0 &&
                strcmp(prev->module, item->module) == 0 &&
                strcmp(prev->handler, item->handler) == 0) {
                error = "duplicate event/module/handler binding";
                goto done;
            }
        }
    }
    out->count = count;

done:
    if (root)
        toml_free(root);
    if (error && why && room) {
        if (index)
            snprintf(why, room, "handlers[%d]: %s", index, error);
        else
            snprintf(why, room, "%s", error);
    }
    return error == NULL;
}
