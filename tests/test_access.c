/*
 * The ban list and the password, as the original reads them.
 */
#include "test_util.h"
#include "openbc/access.h"
#include "openbc/net.h"

#include <stdio.h>
#include <string.h>

#define BANLIST "test_access_banlist.tmp"

static u32 address(u8 a, u8 b, u8 c, u8 d)
{
    const u8 parts[4] = { a, b, c, d };
    u32 ip;
    memcpy(&ip, parts, sizeof(ip));
    return ip;
}

static void write_list(const char *text)
{
    FILE *f = fopen(BANLIST, "wb");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

static bool listed(const char *text, u32 ip)
{
    write_list(text);
    bc_ban_set_lookup(NULL);
    bc_ban_refresh(BANLIST, true);
    remove(BANLIST);
    return bc_ban_listed(ip);
}

/* Stands in for the name server: nothing is found, and what was asked is counted. */
static int  g_asked;
static char g_names[512];

static bool nothing_found(const char *name, u8 part[4])
{
    (void)part;
    g_asked++;
    strncat(g_names, name, sizeof(g_names) - strlen(g_names) - 2);
    strcat(g_names, ";");
    return false;
}

static void start_counting(void)
{
    g_asked = 0;
    g_names[0] = '\0';
    bc_ban_set_lookup(nothing_found);
}

TEST(a_listed_address_is_banned)
{
    ASSERT(listed("10.0.0.7\r\n127.0.0.2\r\n", address(127, 0, 0, 2)));
    ASSERT(listed("127.0.0.2", address(127, 0, 0, 2)));
    ASSERT(listed("  127.0.0.2 \r\n", address(127, 0, 0, 2)));
    ASSERT(!listed("127.0.0.2\r\n", address(127, 0, 0, 3)));
}

TEST(a_part_of_255_stands_for_any)
{
    ASSERT(listed("127.0.0.255\n", address(127, 0, 0, 9)));
    ASSERT(listed("10.255.255.255\n", address(10, 4, 5, 6)));
    ASSERT(!listed("10.255.255.255\n", address(11, 4, 5, 6)));
}

TEST(a_host_name_bans_its_address)
{
    ASSERT(listed("localhost\r\n", address(127, 0, 0, 1)));
    ASSERT(!listed("localhost\r\n", address(127, 0, 0, 2)));
}

TEST(only_what_can_be_a_name_is_looked_up)
{
    start_counting();
    write_list("\r\n# caught cheating\r\ncaught cheating\r\n#a.invalid\r\n"
               "b.invalid\r\n127.0.0.2\r\n");
    bc_ban_refresh(BANLIST, true);
    remove(BANLIST);
    ASSERT_EQ_INT(g_asked, 1);
    ASSERT(strcmp(g_names, "b.invalid;") == 0);
    ASSERT(bc_ban_listed(address(127, 0, 0, 2)));
}

TEST(a_connect_waits_for_no_name)
{
    start_counting();
    write_list("a.invalid\r\nb.invalid\r\n");
    bc_ban_refresh(BANLIST, true);          /* the start */
    ASSERT_EQ_INT(g_asked, 2);
    for (int i = 0; i < 100; i++) {         /* connects, the file as it was */
        bc_ban_refresh(BANLIST, true);
        ASSERT(!bc_ban_listed(address(127, 0, 0, 1)));
    }
    ASSERT_EQ_INT(g_asked, 2);

    write_list("a.invalid\r\nc.invalid\r\n10.0.0.1\r\n");
    bc_ban_refresh(BANLIST, false);         /* changed, with players in */
    ASSERT_EQ_INT(g_asked, 2);
    ASSERT(bc_ban_listed(address(10, 0, 0, 1)));
    bc_ban_refresh(BANLIST, true);          /* and nobody in any more */
    ASSERT_EQ_INT(g_asked, 4);
    remove(BANLIST);
}

TEST(a_long_list_is_read_whole)
{
    FILE *f = fopen(BANLIST, "wb");
    ASSERT(f != NULL);
    for (int i = 0; i < 1000; i++) fprintf(f, "10.0.%d.%d\n", i / 250, i % 250 + 1);
    fclose(f);
    bc_ban_set_lookup(NULL);
    bc_ban_refresh(BANLIST, true);
    bc_ban_refresh(BANLIST, false);         /* and read again over itself */
    remove(BANLIST);
    ASSERT(bc_ban_listed(address(10, 0, 0, 1)));
    ASSERT(bc_ban_listed(address(10, 0, 3, 250)));
    ASSERT(!bc_ban_listed(address(10, 0, 4, 1)));
}

TEST(a_file_that_cannot_be_read_keeps_the_list)
{
    ASSERT(listed("127.0.0.2\n", address(127, 0, 0, 2)));
    bc_ban_refresh("no_such_file.tmp", true);
    ASSERT(bc_ban_listed(address(127, 0, 0, 2)));
}

TEST(an_empty_file_bans_nobody)
{
    ASSERT(listed("127.0.0.2\n", address(127, 0, 0, 2)));
    write_list("");
    bc_ban_refresh(BANLIST, true);
    remove(BANLIST);
    ASSERT(!bc_ban_listed(address(127, 0, 0, 2)));
}

/* A name server that works for a while. */
static bool g_answers;

static bool found_sometimes(const char *name, u8 part[4])
{
    static const u8 there[4] = { 10, 0, 0, 9 };
    (void)name;
    if (g_answers) memcpy(part, there, sizeof(there));
    return g_answers;
}

TEST(a_name_that_is_not_found_again_keeps_its_address)
{
    bc_ban_set_lookup(found_sometimes);
    g_answers = true;
    write_list("a.invalid\n");
    bc_ban_refresh(BANLIST, true);
    ASSERT(bc_ban_listed(address(10, 0, 0, 9)));
    g_answers = false;
    write_list("a.invalid\n10.0.0.1\n");
    bc_ban_refresh(BANLIST, true);
    remove(BANLIST);
    ASSERT(bc_ban_listed(address(10, 0, 0, 9)));
    ASSERT(bc_ban_listed(address(10, 0, 0, 1)));
}

TEST(a_name_that_was_not_found_is_looked_up_again)
{
    bc_ban_set_lookup(found_sometimes);
    g_answers = false;
    write_list("a.invalid\n");
    bc_ban_refresh(BANLIST, true);
    g_answers = true;
    bc_ban_refresh(BANLIST, true);          /* too soon */
    ASSERT(!bc_ban_listed(address(10, 0, 0, 9)));
    bc_ban_set_retry(0);
    bc_ban_refresh(BANLIST, false);         /* somebody would be held up */
    ASSERT(!bc_ban_listed(address(10, 0, 0, 9)));
    bc_ban_refresh(BANLIST, true);
    bc_ban_set_retry(BC_BAN_RETRY_MS);
    remove(BANLIST);
    ASSERT(bc_ban_listed(address(10, 0, 0, 9)));
}

TEST(a_list_put_back_bans_its_names_again)
{
    start_counting();
    write_list("a.invalid\n");
    bc_ban_refresh(BANLIST, true);
    write_list("");
    bc_ban_refresh(BANLIST, false);         /* emptied with players in */
    write_list("a.invalid\n");
    bc_ban_refresh(BANLIST, false);
    ASSERT_EQ_INT(g_asked, 1);
    bc_ban_refresh(BANLIST, true);
    remove(BANLIST);
    ASSERT_EQ_INT(g_asked, 2);
}

/* "Secret" as a connect request carries it */
static const u8 SECRET[] = { 'S', 0, 'e', 0, 'c', 0, 'r', 0, 'e', 0, 't', 0, 0, 0 };

TEST(the_password_is_compared_without_regard_to_case)
{
    ASSERT(bc_password_matches("Secret", SECRET, sizeof(SECRET)));
    ASSERT(bc_password_matches("sECRET", SECRET, sizeof(SECRET)));
    ASSERT(!bc_password_matches("Secre", SECRET, sizeof(SECRET)));
    ASSERT(!bc_password_matches("Secrets", SECRET, sizeof(SECRET)));
    ASSERT(!bc_password_matches("Secret", SECRET, 0));
}

TEST(a_password_is_compared_as_wide_characters)
{
    /* "\xC3\xA9" is e with an acute in a file of UTF-8, "\xE9" on a Windows command line */
    static const u8 E_ACUTE[] = { 0xE9, 0, 0, 0 };
    static const u8 BEYOND[] = { 0x3D, 0xD8, 0x00, 0xDE, 0, 0 };    /* U+1F600 */
    ASSERT(bc_password_matches("\xC3\xA9", E_ACUTE, sizeof(E_ACUTE)));
    ASSERT(bc_password_matches("\xE9", E_ACUTE, sizeof(E_ACUTE)));
    ASSERT(bc_password_matches("\xF0\x9F\x98\x80", BEYOND, sizeof(BEYOND)));
    ASSERT(!bc_password_matches("e", E_ACUTE, sizeof(E_ACUTE)));
    ASSERT(!bc_password_matches("\xC3\x89", E_ACUTE, sizeof(E_ACUTE)));   /* the capital */
}

TEST(no_password_takes_anything)
{
    ASSERT(bc_password_matches("", SECRET, sizeof(SECRET)));
    ASSERT(bc_password_matches(NULL, NULL, 0));
}

TEST_MAIN_BEGIN()
    bc_net_init();
    RUN(a_listed_address_is_banned);
    RUN(a_part_of_255_stands_for_any);
    RUN(a_host_name_bans_its_address);
    RUN(only_what_can_be_a_name_is_looked_up);
    RUN(a_connect_waits_for_no_name);
    RUN(a_long_list_is_read_whole);
    RUN(a_file_that_cannot_be_read_keeps_the_list);
    RUN(an_empty_file_bans_nobody);
    RUN(a_name_that_is_not_found_again_keeps_its_address);
    RUN(a_name_that_was_not_found_is_looked_up_again);
    RUN(a_list_put_back_bans_its_names_again);
    RUN(the_password_is_compared_without_regard_to_case);
    RUN(a_password_is_compared_as_wide_characters);
    RUN(no_password_takes_anything);
TEST_MAIN_END()
