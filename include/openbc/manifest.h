#ifndef OPENBC_MANIFEST_H
#define OPENBC_MANIFEST_H

#include "openbc/types.h"

/*
 * Hash manifest -- in-memory representation of a vanilla-1.1.json manifest.
 *
 * The manifest stores expected StringHash/FileHash values for all files
 * checked during the 4-round checksum exchange. The server loads this at
 * startup and validates client checksum responses against it.
 *
 * Structure mirrors the JSON: 4 checksum directories, each with files
 * and optional subdirectories (e.g. scripts/ships/Hardpoints/).
 */

/* The four rounds and, fifth, the multiplayer scripts, checked after them (0xFF). A
 * manifest with only four leaves that last check unjudged. */
#define BC_MANIFEST_MAX_DIRS       5
#define BC_MANIFEST_MULTIPLAYER    4
/* The original has 51 ship files. A large mod has several hundred, and dozens of missions. */
#define BC_MANIFEST_MAX_FILES    512
#define BC_MANIFEST_MAX_SUBDIRS   64
#define BC_MANIFEST_MAX_SUB_FILES 512

#define BC_MANIFEST_MAX_NAME      64

/* A single file entry: name hash + content hash */
typedef struct {
    char name[BC_MANIFEST_MAX_NAME];   /* to tell a refused player */
    u32 name_hash;
    u32 content_hash;
} bc_manifest_file_t;

/* A subdirectory within a checksum directory. One inside another is listed beside it,
 * named by its path from the directory ("Episode/Mission1"). */
typedef struct {
    char                name[BC_MANIFEST_MAX_NAME];
    u32                 name_hash;
    bc_manifest_file_t *files;          /* file_count of them, allocated */
    int                 file_count;
} bc_manifest_subdir_t;

/* A top-level checksum directory (one per round) */
typedef struct {
    char                  path[BC_MANIFEST_MAX_NAME];
    u32                   dir_name_hash;
    bool                  recursive;
    bc_manifest_file_t    files[BC_MANIFEST_MAX_FILES];
    int                   file_count;
    bc_manifest_subdir_t  subdirs[BC_MANIFEST_MAX_SUBDIRS];
    int                   subdir_count;
} bc_manifest_dir_t;

/* Complete manifest */
typedef struct {
    char              version[16];
    u32               version_hash;
    bc_manifest_dir_t dirs[BC_MANIFEST_MAX_DIRS];
    int               dir_count;
} bc_manifest_t;

/* Give back what a manifest holds. Loading does so first, so a manifest has to be all
 * zero or loaded before it is loaded into. */
void bc_manifest_free(bc_manifest_t *manifest);

/* Load a manifest from a JSON file on disk.
 * Returns true on success, fills 'manifest'.
 * On failure, returns false and prints error to stderr. */
bool bc_manifest_load(bc_manifest_t *manifest, const char *path);

/* The folders of the game that players are asked about and that it lists nothing for, so
 * that their files go unchecked: written to out as "a, b", and counted. Lists made by our
 * tool until the end of 2026 lack scripts/Multiplayer. */
int bc_manifest_unlisted(const bc_manifest_t *manifest, char *out, size_t size);

/* Print a summary of the loaded manifest (for startup diagnostics). */
void bc_manifest_print_summary(const bc_manifest_t *manifest);

/* Look up a file by name_hash within a manifest directory.
 * Returns pointer to the file entry, or NULL if not found. */
const bc_manifest_file_t *bc_manifest_find_file(
    const bc_manifest_dir_t *dir, u32 name_hash);

/* Look up a file by name_hash within a manifest subdirectory.
 * Returns pointer to the file entry, or NULL if not found. */
const bc_manifest_file_t *bc_manifest_find_subdir_file(
    const bc_manifest_subdir_t *subdir, u32 name_hash);

/* Look up a subdirectory by name_hash within a manifest directory.
 * Returns pointer to the subdir entry, or NULL if not found. */
const bc_manifest_subdir_t *bc_manifest_find_subdir(
    const bc_manifest_dir_t *dir, u32 name_hash);

#endif /* OPENBC_MANIFEST_H */
