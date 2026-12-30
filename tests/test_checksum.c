#include "test_util.h"
#include "openbc/checksum.h"
#include "openbc/manifest.h"

/* === StringHash tests === */

TEST(string_hash_empty)
{
    ASSERT_EQ(string_hash(""), 0x00000000);
}

TEST(string_hash_version_60)
{
    /* The critical known value from RE work */
    ASSERT_EQ(string_hash("60"), 0x7E0CE243);
}

TEST(string_hash_known_filenames)
{
    /* Verified via Python reference implementation using extracted tables */
    ASSERT_EQ(string_hash("App.pyc"), 0x373EB677);
    ASSERT_EQ(string_hash("scripts"), 0x4DAFCB2F);
    ASSERT_EQ(string_hash("Autoexec.pyc"), 0x8501E6A1);
}

TEST(string_hash_single_char)
{
    /* Single character: h0 = TABLE_0[c], h1 = TABLE_1[c], etc. */
    u32 h = string_hash("A");
    ASSERT(h != 0);  /* 'A' = 0x41, should produce non-zero result */
}

TEST(string_hash_deterministic)
{
    /* Same input always produces same output */
    u32 h1 = string_hash("ships");
    u32 h2 = string_hash("ships");
    ASSERT_EQ(h1, h2);
}

TEST(string_hash_different_inputs)
{
    /* Different inputs produce different outputs */
    u32 h1 = string_hash("ships");
    u32 h2 = string_hash("Ships");
    ASSERT(h1 != h2);  /* Case-sensitive */
}

/* === FileHash tests === */

TEST(file_hash_empty)
{
    /* Empty data produces 0 */
    ASSERT_EQ(file_hash(NULL, 0), 0x00000000);
}

TEST(file_hash_small_file)
{
    /* File smaller than 4 bytes: all bytes go through remainder path */
    u8 data[] = { 0x41, 0x42, 0x43 };
    u32 h = file_hash(data, 3);
    ASSERT(h != 0);
}

TEST(file_hash_exactly_4_bytes)
{
    /* 1 DWORD, index 0 -- NOT skipped */
    u8 data[] = { 0x01, 0x00, 0x00, 0x00 };
    u32 h = file_hash(data, 4);
    /* hash = 0 ^ 0x00000001 = 1, ROL 1 = 2 */
    ASSERT_EQ(h, 0x00000002);
}

TEST(file_hash_skip_dword1)
{
    /* 2 DWORDs: index 0 processed, index 1 SKIPPED */
    u8 data[] = {
        0x01, 0x00, 0x00, 0x00,  /* DWORD 0: 0x00000001 (processed) */
        0xFF, 0xFF, 0xFF, 0xFF,  /* DWORD 1: 0xFFFFFFFF (SKIPPED) */
    };
    u32 h = file_hash(data, 8);
    /* Only DWORD 0 matters: hash = 0 ^ 1 = 1, ROL 1 = 2 */
    ASSERT_EQ(h, 0x00000002);
}

TEST(file_hash_pyc_timestamp_insensitive)
{
    /* Changing bytes 4-7 should NOT change the hash */
    u8 data1[] = {
        0xAA, 0xBB, 0xCC, 0xDD,  /* DWORD 0: magic */
        0x00, 0x00, 0x00, 0x00,  /* DWORD 1: timestamp A (skipped) */
        0x11, 0x22, 0x33, 0x44,  /* DWORD 2: bytecode */
    };
    u8 data2[] = {
        0xAA, 0xBB, 0xCC, 0xDD,  /* DWORD 0: same magic */
        0xFF, 0xEE, 0xDD, 0xCC,  /* DWORD 1: timestamp B (skipped) */
        0x11, 0x22, 0x33, 0x44,  /* DWORD 2: same bytecode */
    };
    ASSERT_EQ(file_hash(data1, 12), file_hash(data2, 12));
}

TEST(file_hash_remainder_sign_extension)
{
    /* Byte 0x80 = -128 as signed, sign-extends to 0xFFFFFF80 */
    u8 data[] = { 0x80 };
    u32 h = file_hash(data, 1);
    /* hash = 0 ^ 0xFFFFFF80 = 0xFFFFFF80, ROL 1 = 0xFFFFFF01 */
    ASSERT_EQ(h, 0xFFFFFF01);
}

TEST(file_hash_remainder_is_its_first_byte)
{
    /* As the original: it does not advance over the tail, so three bytes 1, 2, 3
     * hash as 1, 1, 1: rol(0^1)=2, rol(2^1)=6, rol(6^1)=14 */
    u8 data[] = { 0x01, 0x02, 0x03 };
    ASSERT_EQ(file_hash(data, 3), 14);
}

TEST(file_hash_remainder_positive_byte)
{
    /* Byte 0x7F = +127 as signed, sign-extends to 0x0000007F */
    u8 data[] = { 0x7F };
    u32 h = file_hash(data, 1);
    /* hash = 0 ^ 0x7F = 0x7F, ROL 1 = 0xFE */
    ASSERT_EQ(h, 0x000000FE);
}

TEST(file_hash_deterministic)
{
    u8 data[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                  0x09, 0x0A, 0x0B, 0x0C };
    u32 h1 = file_hash(data, 12);
    u32 h2 = file_hash(data, 12);
    ASSERT_EQ(h1, h2);
}

/* === Manifest tests === */

TEST(manifest_load_vanilla)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    ASSERT_EQ_INT(m.dir_count, 5);
    ASSERT_EQ(m.version_hash, 0x7E0CE243);
}

/* A manifest of five folders, each with these subfolders. */
static bool load_folders(bc_manifest_t *m, const char *subdirs)
{
    const char *path = "test_manifest_folders.json";
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "{\"version_string\": \"60\", \"directories\": [");
    for (int i = 0; i < 5; i++)
        fprintf(f, "%s{\"path\": \"d\", \"files\": [], \"subdirs\": %s}",
                i ? ", " : "", subdirs);
    fprintf(f, "]}");
    fclose(f);
    bool ok = bc_manifest_load(m, path);
    remove(path);
    return ok;
}

/* The four rounds' answers keep one level of folders, so a folder inside one is not
 * asked for there; the last round's are all named by their path. */
TEST(manifest_folders_in_folders_are_the_last_rounds)
{
    static bc_manifest_t m;
    ASSERT(load_folders(&m, "[{\"name\": \"a\", \"subdirs\": [{\"name\": \"b\"}]}]"));
    for (int i = 0; i < BC_MANIFEST_MULTIPLAYER; i++)
        ASSERT_EQ_INT(m.dirs[i].subdir_count, 1);
    ASSERT_EQ_INT(m.dirs[BC_MANIFEST_MULTIPLAYER].subdir_count, 2);
    ASSERT(strcmp(m.dirs[BC_MANIFEST_MULTIPLAYER].subdirs[1].name, "a/b") == 0);
}

/* A mod may have ten times the original's ships and seven times its missions. */
static bool load_many(bc_manifest_t *m, int files, int in_folder, int folders)
{
    const char *path = "test_manifest_many.json";
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "{\"version_string\": \"60\", \"directories\": [{\"path\": \"d\", \"files\": [");
    for (int i = 0; i < files; i++)
        fprintf(f, "%s{\"filename\": \"f%d\", \"name_hash\": \"0x%08X\", \"content_hash\": "
                   "\"0x%08X\"}", i ? "," : "", i, (unsigned)i + 1, (unsigned)i + 7);
    fprintf(f, "], \"subdirs\": [");
    for (int s = 0; s < folders; s++) {
        fprintf(f, "%s{\"name\": \"s%d\", \"name_hash\": \"0x%08X\", \"files\": [",
                s ? "," : "", s, (unsigned)s + 0x100u);
        for (int i = 0; i < in_folder; i++)
            fprintf(f, "%s{\"filename\": \"g%d\", \"name_hash\": \"0x%08X\", "
                       "\"content_hash\": \"0x%08X\"}", i ? "," : "", i, (unsigned)i + 1,
                    (unsigned)(s * 1000 + i));
        fprintf(f, "]}");
    }
    fprintf(f, "]}]}");
    fclose(f);
    bool ok = bc_manifest_load(m, path);
    remove(path);
    return ok;
}

TEST(manifest_has_room_for_a_large_mod)
{
    static bc_manifest_t m;
    ASSERT(load_many(&m, 451, 444, 1));
    ASSERT_EQ_INT(m.dirs[0].file_count, 451);
    ASSERT_EQ_INT(m.dirs[0].subdirs[0].file_count, 444);
    ASSERT_EQ(m.dirs[0].files[450].name_hash, 451);
    ASSERT_EQ(m.dirs[0].subdirs[0].files[443].name_hash, 444);
    ASSERT(load_many(&m, 0, 9, 28));
    ASSERT_EQ(m.dirs[0].subdirs[27].files[8].content_hash, 27008);
    ASSERT(!load_many(&m, BC_MANIFEST_MAX_FILES + 1, 0, 0));
    ASSERT(!load_many(&m, 0, BC_MANIFEST_MAX_SUB_FILES + 1, 1));
    ASSERT(!load_many(&m, 0, 1, BC_MANIFEST_MAX_SUBDIRS + 1));
    bc_manifest_free(&m);
    ASSERT_EQ_INT(m.dir_count, 0);
}

TEST(manifest_refuses_a_path_too_long_to_keep)
{
    static bc_manifest_t m;
    ASSERT(!load_folders(&m,
        "[{\"name\": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\", \"subdirs\": "
        "[{\"name\": \"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}]}]"));
}

TEST(manifest_dir_hashes)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* Round 0: scripts/ */
    ASSERT_EQ(m.dirs[0].dir_name_hash, 0x4DAFCB2F);
    /* Round 2: scripts/ships/ */
    ASSERT_EQ(m.dirs[2].dir_name_hash, 0xC017D1C4);
    /* Round 3: scripts/mainmenu/ */
    ASSERT_EQ(m.dirs[3].dir_name_hash, 0x3409475D);
}

TEST(manifest_file_count)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* Round 0: 1 file (App.pyc) */
    ASSERT_EQ_INT(m.dirs[0].file_count, 1);
    /* Round 1: 1 file (Autoexec.pyc) */
    ASSERT_EQ_INT(m.dirs[1].file_count, 1);
    /* Round 3: 4 files */
    ASSERT_EQ_INT(m.dirs[3].file_count, 4);
}

TEST(manifest_known_hashes)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* App.pyc in round 0 */
    ASSERT_EQ(m.dirs[0].files[0].name_hash, 0x373EB677);
    ASSERT_EQ(m.dirs[0].files[0].content_hash, 0xF8A0A768);
    /* Autoexec.pyc in round 1 */
    ASSERT_EQ(m.dirs[1].files[0].name_hash, 0x8501E6A1);
    ASSERT_EQ(m.dirs[1].files[0].content_hash, 0x17930049);
}

TEST(manifest_subdirs)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* Round 2 has 1 subdir: Hardpoints */
    ASSERT_EQ_INT(m.dirs[2].subdir_count, 1);
    ASSERT_EQ(m.dirs[2].subdirs[0].name_hash, 0xCAAFFDD4);
    ASSERT(m.dirs[2].subdirs[0].file_count > 0);
}

TEST(manifest_find_file)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* Find App.pyc by hash */
    const bc_manifest_file_t *f = bc_manifest_find_file(&m.dirs[0], 0x373EB677);
    ASSERT(f != NULL);
    ASSERT_EQ(f->content_hash, 0xF8A0A768);
    /* Non-existent file */
    ASSERT(bc_manifest_find_file(&m.dirs[0], 0xDEADBEEF) == NULL);
}

TEST(manifest_find_subdir)
{
    static bc_manifest_t m;
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    /* Find Hardpoints subdir */
    const bc_manifest_subdir_t *sd = bc_manifest_find_subdir(&m.dirs[2], 0xCAAFFDD4);
    ASSERT(sd != NULL);
    ASSERT(sd->file_count > 0);
    /* Non-existent subdir */
    ASSERT(bc_manifest_find_subdir(&m.dirs[2], 0xDEADBEEF) == NULL);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    /* StringHash */
    RUN(string_hash_empty);
    RUN(string_hash_version_60);
    RUN(string_hash_known_filenames);
    RUN(string_hash_single_char);
    RUN(string_hash_deterministic);
    RUN(string_hash_different_inputs);

    /* FileHash */
    RUN(file_hash_empty);
    RUN(file_hash_small_file);
    RUN(file_hash_exactly_4_bytes);
    RUN(file_hash_skip_dword1);
    RUN(file_hash_pyc_timestamp_insensitive);
    RUN(file_hash_remainder_sign_extension);
    RUN(file_hash_remainder_is_its_first_byte);
    RUN(file_hash_remainder_positive_byte);
    RUN(file_hash_deterministic);

    /* Manifest */
    RUN(manifest_load_vanilla);
    RUN(manifest_folders_in_folders_are_the_last_rounds);
    RUN(manifest_has_room_for_a_large_mod);
    RUN(manifest_refuses_a_path_too_long_to_keep);
    RUN(manifest_dir_hashes);
    RUN(manifest_file_count);
    RUN(manifest_known_hashes);
    RUN(manifest_subdirs);
    RUN(manifest_find_file);
    RUN(manifest_find_subdir);
TEST_MAIN_END()
