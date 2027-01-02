#include "openbc/manifest.h"
#include "openbc/telemetry.h"
#include "openbc/json_parse.h"
#include "openbc/log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Convert a hex string like "0x7E0CE243" to u32. */
static u32 hex_to_u32(const char *s)
{
    if (!s) return 0;
    return (u32)strtoul(s, NULL, 16);
}

/* Copy a text, cut to fit; empty if there is none. */
static void copy_text(char *out, size_t size, const char *text)
{
    snprintf(out, size, "%s", text ? text : "");
}

/* Parse a JSON file array into manifest file entries.
 * Returns number of files parsed, or -1 on error. */
static int parse_files(const json_value_t *arr,
                       bc_manifest_file_t *out, int max_files)
{
    size_t count = json_array_len(arr);
    if ((int)count > max_files) {
        LOG_ERROR("manifest", "too many files (%d, max %d)",
                  (int)count, max_files);
        return -1;
    }

    for (size_t i = 0; i < count; i++) {
        const json_value_t *f = json_array_get(arr, i);
        copy_text(out[i].name, sizeof(out[i].name), json_string(json_get(f, "filename")));
        out[i].name_hash    = hex_to_u32(json_string(json_get(f, "name_hash")));
        out[i].content_hash = hex_to_u32(json_string(json_get(f, "content_hash")));
    }
    return (int)count;
}

/* Parse a JSON subdirs array into one list after the `used` entries there are. With
 * `deep`, those inside them too, named by their path; `parent` is the path so far.
 * Only the last file check is judged so: the four rounds keep one level of folders.
 * Returns the new count, or -1. */
static int parse_subdirs(const json_value_t *arr, const char *parent, bool deep,
                         bc_manifest_subdir_t *out, int used, int max_subdirs)
{
    size_t count = json_array_len(arr);

    for (size_t i = 0; i < count; i++) {
        if (used >= max_subdirs) {
            LOG_ERROR("manifest", "too many subdirs (max %d)", max_subdirs);
            return -1;
        }
        const json_value_t *sd = json_array_get(arr, i);
        bc_manifest_subdir_t *s = &out[used++];
        const char *name = json_string(json_get(sd, "name"));
        int n = snprintf(s->name, sizeof(s->name), "%s%s%s", parent, *parent ? "/" : "",
                         name ? name : "");
        /* A path cut short would be taken for another folder's. */
        if (n < 0 || n >= (int)sizeof(s->name)) {
            LOG_ERROR("manifest", "folder path too long: %s/%s", parent, name ? name : "");
            return -1;
        }
        s->name_hash = hex_to_u32(json_string(json_get(sd, "name_hash")));

        const json_value_t *files = json_get(sd, "files");
        size_t room = json_array_len(files);
        if (room > 0 && room <= BC_MANIFEST_MAX_SUB_FILES) {
            s->files = calloc(room, sizeof(*s->files));
            if (!s->files) return -1;
        }
        int fc = parse_files(files, s->files, BC_MANIFEST_MAX_SUB_FILES);
        if (fc < 0) return -1;
        s->file_count = fc;

        if (!deep) continue;
        used = parse_subdirs(json_get(sd, "subdirs"), s->name, deep, out, used,
                             max_subdirs);
        if (used < 0) return -1;
    }
    return used;
}

void bc_manifest_free(bc_manifest_t *manifest)
{
    for (int i = 0; i < BC_MANIFEST_MAX_DIRS; i++)
        for (int s = 0; s < BC_MANIFEST_MAX_SUBDIRS; s++)
            free(manifest->dirs[i].subdirs[s].files);
    memset(manifest, 0, sizeof(*manifest));
}

static bool load(bc_manifest_t *manifest, const char *path)
{
    bc_manifest_free(manifest);

    /* Read entire file into memory */
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        LOG_ERROR("manifest", "cannot open '%s'", path);
        return false;
    }

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (size <= 0 || size > 1024 * 1024) {
        LOG_ERROR("manifest", "invalid file size (%ld)", size);
        fclose(fp);
        return false;
    }

    char *text = malloc((size_t)size + 1);
    if (!text) {
        fclose(fp);
        return false;
    }

    size_t nread = fread(text, 1, (size_t)size, fp);
    fclose(fp);
    if (nread != (size_t)size) {
        LOG_ERROR("manifest", "partial read of '%s' (%zu/%ld bytes)", path, nread, size);
        free(text);
        return false;
    }
    text[nread] = '\0';

    /* Parse JSON */
    json_value_t *root = json_parse(text);
    free(text);

    if (!root) {
        LOG_ERROR("manifest", "JSON parse error in '%s'", path);
        return false;
    }

    /* Extract version hash */
    const char *vh = json_string(json_get(root, "version_string_hash"));
    manifest->version_hash = hex_to_u32(vh);
    copy_text(manifest->version, sizeof(manifest->version),
              json_string(json_get(root, "version_string")));

    /* Parse directories array */
    const json_value_t *dirs = json_get(root, "directories");
    size_t dir_count = json_array_len(dirs);
    if ((int)dir_count > BC_MANIFEST_MAX_DIRS) {
        LOG_ERROR("manifest", "too many directories (%d)", (int)dir_count);
        json_free(root);
        return false;
    }
    manifest->dir_count = (int)dir_count;

    for (size_t i = 0; i < dir_count; i++) {
        const json_value_t *d = json_array_get(dirs, i);
        bc_manifest_dir_t *md = &manifest->dirs[i];

        copy_text(md->path, sizeof(md->path), json_string(json_get(d, "path")));
        md->dir_name_hash = hex_to_u32(json_string(json_get(d, "dir_name_hash")));
        md->recursive = json_bool(json_get(d, "recursive"));

        /* Parse files */
        const json_value_t *files = json_get(d, "files");
        int fc = parse_files(files, md->files, BC_MANIFEST_MAX_FILES);
        if (fc < 0) { json_free(root); return false; }
        md->file_count = fc;

        /* Parse subdirs */
        const json_value_t *subdirs = json_get(d, "subdirs");
        int sc = parse_subdirs(subdirs, "", i == BC_MANIFEST_MULTIPLAYER,
                               md->subdirs, 0, BC_MANIFEST_MAX_SUBDIRS);
        if (sc < 0) { json_free(root); return false; }
        md->subdir_count = sc;
    }

    json_free(root);
    return true;
}

/* Not the path: it may name whose computer this is. */
bool bc_manifest_load(bc_manifest_t *manifest, const char *path)
{
    const bool ok = load(manifest, path);
    if (bc_tel_on) {
        int files = 0, subdirs = 0;
        for (int i = 0; ok && i < manifest->dir_count; i++) {
            files += manifest->dirs[i].file_count;
            subdirs += manifest->dirs[i].subdir_count;
        }
        TEL("manifest.load", -1, TEL_N("ok", ok), TEL_N("dirs", ok ? manifest->dir_count : 0),
            TEL_N("files", files), TEL_N("subdirs", subdirs),
            TEL_N("version_hash", ok ? manifest->version_hash : 0),
            TEL_DATA("version", ok ? manifest->version : ""));
    }
    return ok;
}

int bc_manifest_unlisted(const bc_manifest_t *manifest, char *out, size_t size)
{
    static const char *const asked[BC_MANIFEST_MAX_DIRS] = {
        "scripts/App.pyc", "scripts/Autoexec.pyc", "scripts/ships",
        "scripts/mainmenu", "scripts/Multiplayer",
    };
    int count = 0;
    size_t used = 0;
    if (size) out[0] = '\0';
    for (int i = 0; i < BC_MANIFEST_MAX_DIRS; i++) {
        const bc_manifest_dir_t *d = &manifest->dirs[i];
        if (i < manifest->dir_count && (d->file_count > 0 || d->subdir_count > 0))
            continue;
        if (used < size) {
            int n = snprintf(out + used, size - used, "%s%s", count ? ", " : "", asked[i]);
            if (n > 0) used += (size_t)n;
        }
        count++;
    }
    return count;
}

void bc_manifest_print_summary(const bc_manifest_t *manifest)
{
    int total_files = 0;
    LOG_INFO("manifest", "version_hash=0x%08X, %d directories",
             manifest->version_hash, manifest->dir_count);

    for (int i = 0; i < manifest->dir_count; i++) {
        const bc_manifest_dir_t *d = &manifest->dirs[i];
        int dir_total = d->file_count;
        for (int s = 0; s < d->subdir_count; s++) {
            dir_total += d->subdirs[s].file_count;
        }
        LOG_INFO("manifest", "  Round %d: dir_hash=0x%08X, %d files, %d subdirs%s",
                 i, d->dir_name_hash, d->file_count, d->subdir_count,
                 d->recursive ? " (recursive)" : "");
        total_files += dir_total;
    }
    LOG_INFO("manifest", "  Total: %d files tracked", total_files);
}

const bc_manifest_file_t *bc_manifest_find_file(
    const bc_manifest_dir_t *dir, u32 name_hash)
{
    for (int i = 0; i < dir->file_count; i++) {
        if (dir->files[i].name_hash == name_hash)
            return &dir->files[i];
    }
    return NULL;
}

const bc_manifest_file_t *bc_manifest_find_subdir_file(
    const bc_manifest_subdir_t *subdir, u32 name_hash)
{
    for (int i = 0; i < subdir->file_count; i++) {
        if (subdir->files[i].name_hash == name_hash)
            return &subdir->files[i];
    }
    return NULL;
}

const bc_manifest_subdir_t *bc_manifest_find_subdir(
    const bc_manifest_dir_t *dir, u32 name_hash)
{
    for (int i = 0; i < dir->subdir_count; i++) {
        if (dir->subdirs[i].name_hash == name_hash)
            return &dir->subdirs[i];
    }
    return NULL;
}
