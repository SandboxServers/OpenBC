/* The record of how many shots a running game has been in: openbc/shot_record.h. */
#include "openbc/shot_record.h"
#include "openbc/track.h"
#include "test_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#include <windows.h>
#define make_folder(p) _mkdir(p)
#define own_number() _getpid()
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#define make_folder(p) mkdir(p, 0700)
#define own_number() getpid()
#endif

#define IP  0x0100007fu
#define IP2 0x0200007fu

/* The number a game sends that has been running this long (see shot_record.c). */
static u32 number_at(u32 running_ms)
{
    return ((running_ms * 214013u + 2531011u) >> 16) & 0x7fff;
}

/* A folder of this test's own, and every file in it gone. */
static char g_dir[64];

static void each_in(void (*fn)(const char *path, void *with), void *with)
{
    char path[400];
#ifdef _WIN32
    char pattern[80];
    snprintf(pattern, sizeof(pattern), "%s/*", g_dir);
    WIN32_FIND_DATAA found;
    HANDLE h = FindFirstFileA(pattern, &found);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (found.cFileName[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", g_dir, found.cFileName);
        fn(path, with);
    } while (FindNextFileA(h, &found));
    FindClose(h);
#else
    DIR *d = opendir(g_dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", g_dir, e->d_name);
        fn(path, with);
    }
    closedir(d);
#endif
}

static void take_away(const char *path, void *with) { (void)with; remove(path); }

static void new_folder(const char *name)
{
    snprintf(g_dir, sizeof(g_dir), "shot_record_%s_%d", name, (int)own_number());
    make_folder(g_dir);
    each_in(take_away, NULL);
}

static void found(u32 ip, u32 key, u64 at, u32 *shots, bool *told)
{
    *shots = 99;
    *told = true;
    bc_shot_record_find(ip, key, at, shots, told);
}

static u32 shots_of(u32 ip, u32 key, u64 at)
{
    u32 shots;
    bool told;
    found(ip, key, at, &shots, &told);
    return shots;
}

/* Numbers three original games sent on one server and, 3 to 4 minutes later and
 * without being closed, on the next. */
TEST(flown_numbers_are_of_one_game)
{
    ASSERT(bc_shot_record_same_game(30035, 1000, 22278, 1000 + 198314));
    ASSERT(bc_shot_record_same_game(30021, 1000, 25755, 1000 + 179310));
    ASSERT(bc_shot_record_same_game(30031, 1000, 6389, 1000 + 153311));
}

TEST(a_game_is_known_again_after_hours_and_a_restarted_one_is_not)
{
    const u64 then = 1000000;
    const u32 running = 700000;         /* when it first joined */
    const u32 first = number_at(running);
    ASSERT(bc_shot_record_same_game(first, then, number_at(running + 60000), then + 60000));
    ASSERT(bc_shot_record_same_game(first, then, number_at(running + 3600000),
                                    then + 3600000));
    ASSERT(bc_shot_record_same_game(first, then, number_at(running + 3600300),
                                    then + 3600000));       /* a clock 0.3 s out */
    /* Sent again a second later, the first lost. */
    ASSERT(bc_shot_record_same_game(first, then, number_at(running + 60000), then + 61000));
    /* Started again: of 200 numbers from games a minute after the join, few fit. */
    int fit = 0;
    for (u32 i = 0; i < 200; i++)
        fit += bc_shot_record_same_game(first, then, number_at(8000 + i * 37), then + 60000);
    ASSERT(fit < 30);
}

TEST(a_number_that_says_nothing_fits_no_other)
{
    ASSERT(!bc_shot_record_same_game(0, 1000, 0, 2000));
    ASSERT(!bc_shot_record_same_game(38, 1000, 38, 2000));
    ASSERT(!bc_shot_record_same_game(38, 1000, number_at(1000), 2000));
}

TEST(in_memory_a_game_has_its_count_back_and_a_new_one_has_none)
{
    bc_shot_record_open(NULL, NULL);
    const u64 now = bc_wall_ms();
    const u32 a = number_at(500000), later = number_at(520000);
    ASSERT_EQ_INT(0, (int)shots_of(IP, a, now));
    bc_shot_record_note(IP, a, now, 1500, true);
    u32 shots;
    bool told;
    found(IP, later, now + 20000, &shots, &told);
    ASSERT_EQ_INT(1500, (int)shots);
    ASSERT(told);
    ASSERT_EQ_INT(0, (int)shots_of(IP2, later, now + 20000));     /* another address */
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(9000), now + 20000));    /* restarted */
    /* One that says nothing is taken for the furthest at its address. */
    ASSERT_EQ_INT(1500, (int)shots_of(IP, 0, now + 20000));
}

TEST(two_games_behind_one_address_stay_apart)
{
    bc_shot_record_open(NULL, NULL);
    const u64 now = bc_wall_ms();
    bc_shot_record_note(IP, number_at(500000), now, 1500, false);
    bc_shot_record_note(IP, number_at(31000), now, 40, false);
    ASSERT_EQ_INT(1500, (int)shots_of(IP, number_at(560000), now + 60000));
    ASSERT_EQ_INT(40, (int)shots_of(IP, number_at(91000), now + 60000));
}

/* Another server is this one opened again: it has nothing but the folder. */
TEST(the_count_goes_through_a_folder_to_the_next_server)
{
    new_folder("next");
    const u64 now = bc_wall_ms();
    bc_shot_record_open(g_dir, NULL);
    bc_shot_record_note(IP, number_at(500000), now, 1500, true);
    bc_shot_record_write();
    bc_shot_record_open(g_dir, NULL);
    u32 shots;
    bool told;
    found(IP, number_at(560000), now + 60000, &shots, &told);
    ASSERT_EQ_INT(1500, (int)shots);
    ASSERT(told);
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(9000), now + 60000));
    ASSERT_EQ_INT(0, (int)shots_of(IP2, number_at(560000), now + 60000));
    bc_shot_record_close();
    each_in(take_away, NULL);
}

static void holds_no_address(const char *path, void *with)
{
    static u8 data[20000];
    FILE *f = fopen(path, "rb");
    if (!f) return;
    const size_t n = fread(data, 1, sizeof(data), f);
    fclose(f);
    const u8 plain[4] = { 203, 0, 113, 77 };
    for (size_t i = 0; i + 4 <= n; i++)
        if (memcmp(data + i, plain, 4) == 0 ||
            (i + 12 <= n && memcmp(data + i, "203.0.113.77", 12) == 0))
            *(bool *)with = false;
}

TEST(no_address_is_written_in_the_clear)
{
    new_folder("clear");
    const u8 plain[4] = { 203, 0, 113, 77 };
    u32 ip;
    memcpy(&ip, plain, 4);
    bc_shot_record_open(g_dir, NULL);
    bc_shot_record_note(ip, number_at(500000), bc_wall_ms(), 1500, false);
    bc_shot_record_write();
    bool none = true;
    each_in(holds_no_address, &none);
    ASSERT(none);
    bc_shot_record_close();
    each_in(take_away, NULL);
}

static void ruin(const char *path, void *with)
{
    const char *how = with;
    if (!strstr(path, ".rec")) return;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(how, 1, strlen(how), f);
    fclose(f);
}

static void write_key(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    ASSERT(f != NULL);
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

static void holds_no_key(const char *path, void *with)
{
    if (strstr(path, "shots.key")) *(bool *)with = false;
}

TEST(a_named_key_file_is_the_key_and_none_is_made_in_the_folder)
{
    new_folder("secret");
    char key[80], other[80], small[80];
    snprintf(key, sizeof(key), "%s.key", g_dir);
    snprintf(other, sizeof(other), "%s.other", g_dir);
    snprintf(small, sizeof(small), "%s.small", g_dir);
    write_key(key, "a secret of the test's own\n");
    write_key(other, "another secret of the test\n");
    write_key(small, "too short\n");
    const u64 now = bc_wall_ms();
    bc_shot_record_open(g_dir, key);
    bc_shot_record_note(IP, number_at(500000), now, 1500, false);
    bc_shot_record_write();
    bool none = true;
    each_in(holds_no_key, &none);
    ASSERT(none);
    bc_shot_record_open(g_dir, key);
    ASSERT_EQ_INT(1500, (int)shots_of(IP, number_at(560000), now + 60000));
    bc_shot_record_open(g_dir, other);
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(560000), now + 60000));
    /* A key that cannot be used keeps the server out of the folder, and its own
     * count goes on. */
    bc_shot_record_open(g_dir, small);
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(560000), now + 60000));
    bc_shot_record_note(IP, number_at(560000), now, 7, false);
    ASSERT_EQ_INT(7, (int)shots_of(IP, number_at(560000), now));
    bc_shot_record_open(g_dir, "no/such/file");
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(560000), now + 60000));
    bc_shot_record_close();
    each_in(take_away, NULL);
    remove(key);
    remove(other);
    remove(small);
}

TEST(a_broken_or_missing_folder_counts_from_nothing)
{
    new_folder("broken");
    const u64 now = bc_wall_ms();
    bc_shot_record_open(g_dir, NULL);
    bc_shot_record_note(IP, number_at(500000), now, 1500, false);
    bc_shot_record_write();
    const char *const ways[] = { "", "nonsense", "BCSR", "BCSR\1\0\0\0\xff\xff\xff\xff" };
    for (int i = 0; i < 4; i++) {
        each_in(ruin, (void *)ways[i]);
        bc_shot_record_open(g_dir, NULL);
        ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(560000), now + 60000));
    }
    bc_shot_record_open("no/such/folder", NULL);
    ASSERT_EQ_INT(0, (int)shots_of(IP, number_at(560000), now + 60000));
    bc_shot_record_note(IP, number_at(560000), now, 7, false);
    bc_shot_record_write();
    ASSERT_EQ_INT(7, (int)shots_of(IP, number_at(560000), now));   /* its own it keeps */
    bc_shot_record_close();
    each_in(take_away, NULL);
}

TEST(one_address_cannot_fill_the_record)
{
    bc_shot_record_open(NULL, NULL);
    const u64 now = bc_wall_ms();
    bc_shot_record_note(IP2, number_at(500000), now, 900, false);
    for (u32 i = 0; i < 1000; i++)
        bc_shot_record_note(IP, number_at(1000 + i), now + i, 1 + i, false);
    ASSERT_EQ_INT(900, (int)shots_of(IP2, number_at(560000), now + 60000));
}

TEST_MAIN_BEGIN()
    RUN(flown_numbers_are_of_one_game);
    RUN(a_game_is_known_again_after_hours_and_a_restarted_one_is_not);
    RUN(a_number_that_says_nothing_fits_no_other);
    RUN(in_memory_a_game_has_its_count_back_and_a_new_one_has_none);
    RUN(two_games_behind_one_address_stay_apart);
    RUN(the_count_goes_through_a_folder_to_the_next_server);
    RUN(no_address_is_written_in_the_clear);
    RUN(a_named_key_file_is_the_key_and_none_is_made_in_the_folder);
    RUN(a_broken_or_missing_folder_counts_from_nothing);
    RUN(one_address_cannot_fill_the_record);
TEST_MAIN_END()
