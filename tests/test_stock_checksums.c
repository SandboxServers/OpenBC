/* ports: 29890-29899 */
/*
 * A stock client's own answers to the script checks, played back to our
 * manifest and to a live server.
 *
 * The other join tests answer with hashes computed by this project, so they
 * pass even when our hashing disagrees with the game. These cannot.
 */

#include "test_util.h"
#include "test_harness.h"
#include "openbc/checksum.h"
#include "openbc/handshake.h"
#include "openbc/manifest.h"
#include "openbc/opcodes.h"

#define SC_PORT      29890
#define SC_MANIFEST  "manifests/vanilla-1.1.json"
#define SC_ANSWERS   "manifests/vanilla-1.1-answers.txt"
#define SC_ROUNDS    5
#define SC_MAX       1024

typedef struct {
    u8  round;
    u8  data[SC_MAX];
    int len;
} sc_answer_t;

static sc_answer_t g_answers[SC_ROUNDS];

static bool load_answers(void)
{
    static char line[2 * SC_MAX + 16];
    FILE *fp = fopen(SC_ANSWERS, "r");
    if (!fp) return false;

    int n = 0;
    bool ok = true;
    memset(g_answers, 0, sizeof(g_answers));
    while (ok && fgets(line, sizeof(line), fp)) {
        unsigned v;
        if (line[0] == '#') continue;
        if (n >= SC_ROUNDS || sscanf(line, "%2x", &v) != 1) { ok = false; break; }
        sc_answer_t *a = &g_answers[n++];
        a->round = (u8)v;
        for (const char *h = line + 3; h[0] > ' ' && h[1] > ' '; h += 2) {
            if (a->len >= SC_MAX || sscanf(h, "%2x", &v) != 1) { ok = false; break; }
            a->data[a->len++] = (u8)v;
        }
    }
    fclose(fp);
    return ok && n == SC_ROUNDS;
}

/* --- Against the manifest --- */

TEST(manifest_accepts_a_stock_client)
{
    static bc_manifest_t m;
    static bc_checksum_resp_t resp;
    ASSERT(load_answers());
    ASSERT(bc_manifest_load(&m, SC_MANIFEST));

    for (int i = 0; i < 4; i++) {
        const sc_answer_t *a = &g_answers[i];
        ASSERT_EQ_INT(a->round, i);
        ASSERT(bc_checksum_response_parse(&resp, a->data, a->len));
        ASSERT_EQ_INT(resp.file_count, m.dirs[i].file_count);
        ASSERT_EQ_INT(resp.subdir_count, m.dirs[i].subdir_count);
        ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &m.dirs[i]), CHECKSUM_OK);
    }
}

/* The last check, of the multiplayer scripts and the folders two deep in them. */
TEST(the_multiplayer_scripts_are_judged)
{
    static bc_manifest_t m;
    char wrong[256];
    ASSERT(load_answers());
    ASSERT(bc_manifest_load(&m, SC_MANIFEST));
    ASSERT_EQ_INT(m.dir_count, BC_MANIFEST_MULTIPLAYER + 1);
    const bc_manifest_dir_t *dir = &m.dirs[BC_MANIFEST_MULTIPLAYER];
    const sc_answer_t *a = &g_answers[4];
    ASSERT_EQ_INT(bc_checksum_final_validate(a->data, a->len, dir, wrong, sizeof(wrong)),
                  CHECKSUM_OK);

    /* A changed file, at the top and two folders down: each is named. */
    int tried = 0;
    for (int s = -1; s < dir->subdir_count; s++) {
        const bc_manifest_file_t *f = s < 0 ? &dir->files[0] : &dir->subdirs[s].files[0];
        static u8 copy[SC_MAX];
        memcpy(copy, a->data, (size_t)a->len);
        for (int at = 6; at + 8 <= a->len; at++) {
            u32 name, content;
            memcpy(&name, copy + at, 4);
            memcpy(&content, copy + at + 4, 4);
            if (name != f->name_hash || content != f->content_hash) continue;
            copy[at + 4] ^= 1;
            ASSERT_EQ_INT(bc_checksum_final_validate(copy, a->len, dir, wrong,
                                                     sizeof(wrong)),
                          CHECKSUM_FILE_MISMATCH);
            ASSERT(strncmp(wrong, "scripts/Multiplayer/", 20) == 0);
            ASSERT(strstr(wrong, f->name) != NULL);
            tried++;
            break;
        }
    }
    ASSERT_EQ_INT(tried, dir->subdir_count + 1);

    /* One file more than we know of is let be; one less is not. */
    bc_manifest_dir_t *d = &m.dirs[BC_MANIFEST_MULTIPLAYER];
    d->file_count--;
    ASSERT_EQ_INT(bc_checksum_final_validate(a->data, a->len, d, wrong, sizeof(wrong)),
                  CHECKSUM_OK);
    d->file_count++;
    bc_manifest_file_t *added = &d->files[d->file_count++];
    *added = d->files[0];
    added->name_hash ^= 1;
    ASSERT_EQ_INT(bc_checksum_final_validate(a->data, a->len, d, wrong, sizeof(wrong)),
                  CHECKSUM_FILE_MISSING);
    d->file_count--;
    ASSERT_EQ_INT(bc_checksum_final_validate(a->data, a->len - 3, d, wrong,
                                             sizeof(wrong)), CHECKSUM_PARSE_ERROR);
}

TEST(folder_hash_covers_the_whole_path)
{
    static const char *const paths[SC_ROUNDS] = {
        "scripts", "scripts", "scripts/ships", "scripts/mainmenu",
        "Scripts/Multiplayer"
    };
    static bc_checksum_resp_t resp;
    ASSERT(load_answers());
    for (int i = 0; i < SC_ROUNDS; i++) {
        ASSERT(bc_checksum_response_parse(&resp, g_answers[i].data,
                                          g_answers[i].len));
        ASSERT_EQ(resp.dir_hash, string_hash(paths[i]));
    }
}

/* --- Our own client, hashing files --- */

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p)   _mkdir(p)
#define REMOVE_DIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MAKE_DIR(p)   mkdir(p, 0755)
#define REMOVE_DIR(p) rmdir(p)
#endif

/* The shape of the multiplayer scripts, under the lower case name installs have. */
#define TREE "obc-check-tree/"
static const char *const g_folders[] = {
    "", "scripts", "scripts/Multiplayer", "scripts/Multiplayer/Episode",
    "scripts/Multiplayer/Episode/Mission1", "scripts/Multiplayer/Episode/Mission2",
    "scripts/Multiplayer/Episode/Mission2/A", "scripts/Multiplayer/Episode/Mission2/A/B",
    "scripts/Multiplayer/Episode/Mission2/A/B/C",
};
static const char *const g_files[] = {   /* "", "", then one in each folder further down */
    "scripts/Multiplayer/Species.pyc", "scripts/Multiplayer/Menus.pyc",
    "scripts/Multiplayer/Episode/Episode.pyc",
    "scripts/Multiplayer/Episode/Mission1/Mission1.pyc",
    "scripts/Multiplayer/Episode/Mission2/Mission2.pyc",
    "scripts/Multiplayer/Episode/Mission2/A/A.pyc",
    "scripts/Multiplayer/Episode/Mission2/A/B/B.pyc",
    "scripts/Multiplayer/Episode/Mission2/A/B/C/C.pyc",     /* five folders down */
};

static bool write_tree_file(const char *name, int content)
{
    char path[256];
    snprintf(path, sizeof(path), "%s%s", TREE, name);
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "stamped.contents %d of %s", content, name);
    return fclose(f) == 0;
}

static bool expect_file(bc_manifest_file_t *out, const char *name)
{
    char path[256];
    bool ok;
    snprintf(path, sizeof(path), "%s%s", TREE, name);
    snprintf(out->name, sizeof(out->name), "%s", strrchr(name, '/') + 1);
    out->name_hash = string_hash(out->name);
    out->content_hash = file_hash_from_path(path, &ok);
    return ok;
}

static int answer_tree(u8 *buf, int size)
{
    static bc_client_dir_scan_t scan;
    if (!bc_client_scan_tree(TREE, "Scripts/Multiplayer", "*.pyc", &scan)) return -1;
    return bc_client_build_checksum_resp_recursive(
        buf, size, 0xFF, 0, scan.dir_hash, scan.files, scan.file_count,
        scan.subdirs, scan.subdir_count);
}

TEST(our_client_answers_for_folders_inside_folders)
{
    static bc_manifest_dir_t dir;
    char path[256], wrong[256];
    u8 answer[1024];

    for (int i = 0; i < 9; i++) {
        snprintf(path, sizeof(path), "%s%s", TREE, g_folders[i]);
        MAKE_DIR(path);
    }
    for (int i = 0; i < 8; i++) ASSERT(write_tree_file(g_files[i], 0));

    memset(&dir, 0, sizeof(dir));
    snprintf(dir.path, sizeof(dir.path), "scripts/Multiplayer");
    dir.dir_name_hash = string_hash("Scripts/Multiplayer");
    ASSERT(expect_file(&dir.files[0], g_files[0]));
    ASSERT(expect_file(&dir.files[1], g_files[1]));
    dir.file_count = 2;
    static const char *const names[] = {
        "Episode", "Episode/Mission1", "Episode/Mission2", "Episode/Mission2/A",
        "Episode/Mission2/A/B", "Episode/Mission2/A/B/C" };
    static const char *const last[] = { "Episode", "Mission1", "Mission2", "A", "B", "C" };
    static bc_manifest_file_t in_folder[6];
    for (int s = 0; s < 6; s++) {
        dir.subdirs[s].files = &in_folder[s];
        snprintf(dir.subdirs[s].name, sizeof(dir.subdirs[s].name), "%s", names[s]);
        dir.subdirs[s].name_hash = string_hash(last[s]);
        ASSERT(expect_file(&dir.subdirs[s].files[0], g_files[2 + s]));
        dir.subdirs[s].file_count = 1;
    }
    dir.subdir_count = 6;

    int len = answer_tree(answer, sizeof(answer));
    ASSERT(len > 0);
    ASSERT_EQ_INT(bc_checksum_final_validate(answer, len, &dir, wrong, sizeof(wrong)),
                  CHECKSUM_OK);

    ASSERT(write_tree_file(g_files[7], 1));
    len = answer_tree(answer, sizeof(answer));
    ASSERT_EQ_INT(bc_checksum_final_validate(answer, len, &dir, wrong, sizeof(wrong)),
                  CHECKSUM_FILE_MISMATCH);
    ASSERT(strcmp(wrong, "scripts/Multiplayer/Episode/Mission2/A/B/C/C.pyc") == 0);

    /* More folders than an answer holds: no answer at all, not a short one */
    for (int i = 0; i < BC_CLIENT_MAX_FOLDERS + 1; i++) {
        char name[64];
        snprintf(name, sizeof(name), "scripts/Multiplayer/x%d", i);
        snprintf(path, sizeof(path), "%s%s", TREE, name);
        MAKE_DIR(path);
        snprintf(path, sizeof(path), "%s/x.pyc", name);
        ASSERT(write_tree_file(path, i));
    }
    static bc_client_dir_scan_t scan;       /* the scan says so, not the answer's size */
    ASSERT(!bc_client_scan_tree(TREE, "Scripts/Multiplayer", "*.pyc", &scan));
    ASSERT_EQ_INT(answer_tree(answer, sizeof(answer)), -1);
    for (int i = 0; i < BC_CLIENT_MAX_FOLDERS + 1; i++) {
        snprintf(path, sizeof(path), "%sscripts/Multiplayer/x%d/x.pyc", TREE, i);
        remove(path);
        snprintf(path, sizeof(path), "%sscripts/Multiplayer/x%d", TREE, i);
        REMOVE_DIR(path);
    }

    for (int i = 0; i < 8; i++) {
        snprintf(path, sizeof(path), "%s%s", TREE, g_files[i]);
        remove(path);
    }
    for (int i = 8; i >= 0; i--) {
        snprintf(path, sizeof(path), "%s%s", TREE, g_folders[i]);
        REMOVE_DIR(path);
    }
}

/* --- Against a live server --- */

typedef struct {
    int  asked;      /* Last round the server asked for, -1 for none */
    int  refused;    /* 0x22 or 0x23, -1 for none */
    char why[64];    /* the file or version it names */
    bool settings;
    bool game_init;
} sc_seen_t;

static void on_message(void *ctx, const u8 *p, int len)
{
    sc_seen_t *s = (sc_seen_t *)ctx;
    if (len < 1) return;
    if (p[0] == BC_OP_CHECKSUM_REQ && len > 1) s->asked = p[1];
    if ((p[0] == 0x22 || p[0] == 0x23) && len >= 3 && len - 3 == (p[1] | (p[2] << 8))) {
        s->refused = p[0];
        snprintf(s->why, sizeof(s->why), "%.*s", len - 3, (const char *)p + 3);
    }
    if (p[0] == BC_OP_SETTINGS) s->settings = true;
    if (p[0] == BC_OP_GAME_INIT) s->game_init = true;
}

/* Send one message cut the way the stock client cut it: 405 bytes in the first
 * fragment, 406 in the next ones, all sharing one counter. */
static void send_answer(bc_test_client_t *c, const u8 *data, int len)
{
    bool split = len > 480;
    int parts = 1;
    for (int left = len - 405; split && left > 0; left -= 406) parts++;

    int from = 0;
    for (int part = 0; part < parts; part++) {
        u8 pkt[512];
        int n = 7, count = len - from;
        int most = part == 0 ? 405 : 406;
        if (split) {
            if (count > most) count = most;
            pkt[n++] = (u8)part;
            if (part == 0) pkt[n++] = (u8)parts;
        }
        memcpy(pkt + n, data + from, (size_t)count);
        n += count;
        from += count;

        u16 flags_len = (u16)(0x8000 | (split ? 0x2000 : 0) | (n - 2));
        pkt[0] = (u8)(BC_DIR_CLIENT + c->slot);
        pkt[1] = 1;
        pkt[2] = BC_TRANSPORT_RELIABLE;
        pkt[3] = (u8)(flags_len & 0xFF);
        pkt[4] = (u8)(flags_len >> 8);
        pkt[5] = (u8)(c->seq_out & 0xFF);
        pkt[6] = (u8)(c->seq_out >> 8);
        tc_send_raw(c, pkt, n);
    }
    c->seq_out++;
}

/* Join as the stock client did. With spoil >= 0, that answer is changed first:
 * cut > 0 shortens it by that many bytes, WRONG_VERSION changes the version's hash,
 * otherwise its last hash byte flips. */
#define WRONG_VERSION -1
static sc_seen_t join(u16 port, int spoil, int cut)
{
    sc_seen_t seen = { -1, -1, "", false, false };
    bc_test_client_t c;
    memset(&c, 0, sizeof(c));
    c.on_msg = on_message;
    c.on_msg_ctx = &seen;
    snprintf(c.name, sizeof(c.name), "Stock");
    c.server_addr.ip = htonl(0x7F000001);
    c.server_addr.port = htons(port);
    if (!bc_socket_open(&c.sock, 0)) return seen;

    u8 pkt[256];
    int n = bc_client_build_connect(pkt, sizeof(pkt), htonl(0x7F000001));
    if (n > 0) tc_send_raw(&c, pkt, n);

    int answered = 0, len;
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < 5000) {
        (void)test_client_recv_msg(&c, &len, 50);
        if (seen.refused >= 0 || (seen.settings && seen.game_init)) break;
        if (answered >= SC_ROUNDS || seen.asked != g_answers[answered].round)
            continue;

        static u8 data[SC_MAX];
        const sc_answer_t *a = &g_answers[answered];
        int size = a->len;
        memcpy(data, a->data, (size_t)size);
        if (answered == spoil) {
            if (cut > 0) size -= cut;
            else if (cut == WRONG_VERSION) data[2] ^= 0x01;
            else data[size - 2] ^= 0x01;   /* the last byte counts subfolders */
        }
        if (answered == 0) {
            n = bc_client_build_keepalive_name(pkt, sizeof(pkt), c.slot,
                                               htonl(0x7F000001), c.name);
            if (n > 0) tc_send_raw(&c, pkt, n);
        }
        send_answer(&c, data, size);
        answered++;
    }
    bc_socket_close(&c.sock);
    return seen;
}

/* Each case gets its own server: one address may not reconnect within 2 s. */
static bool run_case(int index, int spoil, int cut, sc_seen_t *out)
{
    bc_test_server_t srv;
    u16 port = (u16)(SC_PORT + index);
    if (!load_answers() || !bc_net_init()) return false;
    bool up = test_server_start(&srv, port, SC_MANIFEST);
    if (up) {
        *out = join(port, spoil, cut);
        test_server_stop(&srv);
    }
    bc_net_shutdown();
    return up;
}

TEST(server_admits_a_stock_client)
{
    sc_seen_t s;
    ASSERT(run_case(0, -1, 0, &s));
    ASSERT_EQ_INT(s.refused, -1);
    ASSERT_EQ_INT(s.asked, 0xFF);
    ASSERT(s.settings);
    ASSERT(s.game_init);
}

/* A refused player used to be dropped without a word, leaving the game stuck
 * on its "checksumming" screen. */
TEST(refused_player_is_told_wrong_file)
{
    sc_seen_t s;
    ASSERT(run_case(1, 0, 0, &s));
    ASSERT_EQ_INT(s.refused, 0x22);
    ASSERT(strcmp(s.why, "scripts/App.pyc") == 0);
    ASSERT(!s.settings);
}

TEST(refused_player_is_told_wrong_file_in_fragments)
{
    sc_seen_t s;
    ASSERT(run_case(2, 2, 0, &s));
    ASSERT_EQ_INT(s.asked, 2);
    ASSERT_EQ_INT(s.refused, 0x22);
    ASSERT(strncmp(s.why, "scripts/ships/", 14) == 0);
    ASSERT(strstr(s.why, ".pyc") != NULL);
}

TEST(refused_player_is_told_unreadable_answer)
{
    sc_seen_t s;
    ASSERT(run_case(3, 1, 6, &s));
    ASSERT_EQ_INT(s.refused, 0x22);
    ASSERT(strcmp(s.why, "scripts") == 0);
}

/* A changed multiplayer script: the last byte but one is in the last file's hash. */
TEST(refused_player_is_told_wrong_multiplayer_script)
{
    sc_seen_t s;
    ASSERT(run_case(6, 4, 0, &s));
    ASSERT_EQ_INT(s.asked, 0xFF);
    ASSERT_EQ_INT(s.refused, 0x22);
    ASSERT(strncmp(s.why, "scripts/Multiplayer/", 20) == 0);
    ASSERT(!s.settings);
}

TEST(refused_player_is_told_our_version)
{
    sc_seen_t s;
    ASSERT(run_case(5, 0, WRONG_VERSION, &s));
    ASSERT_EQ_INT(s.refused, 0x23);
    ASSERT(strcmp(s.why, "60") == 0);
    ASSERT(!s.settings);
}

TEST(refused_player_is_told_unreadable_last_answer)
{
    sc_seen_t s;
    ASSERT(run_case(4, 4, 6, &s));
    ASSERT_EQ_INT(s.asked, 0xFF);
    ASSERT_EQ_INT(s.refused, 0x22);
    ASSERT(!s.settings);
}

TEST_MAIN_BEGIN()
    RUN(manifest_accepts_a_stock_client);
    RUN(the_multiplayer_scripts_are_judged);
    RUN(refused_player_is_told_wrong_multiplayer_script);
    RUN(folder_hash_covers_the_whole_path);
    RUN(our_client_answers_for_folders_inside_folders);
    RUN(server_admits_a_stock_client);
    RUN(refused_player_is_told_wrong_file);
    RUN(refused_player_is_told_wrong_file_in_fragments);
    RUN(refused_player_is_told_unreadable_answer);
    RUN(refused_player_is_told_unreadable_last_answer);
    RUN(refused_player_is_told_our_version);
TEST_MAIN_END()
