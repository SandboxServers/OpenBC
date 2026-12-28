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

static bool listed(const char *text, u32 ip)
{
    FILE *f = fopen(BANLIST, "wb");
    if (!f) return false;
    fputs(text, f);
    fclose(f);
    bool banned = bc_ban_listed(BANLIST, ip);
    remove(BANLIST);
    return banned;
}

TEST(a_listed_address_is_banned)
{
    ASSERT(listed("10.0.0.7\r\n127.0.0.2\r\n", address(127, 0, 0, 2)));
    ASSERT(listed("127.0.0.2", address(127, 0, 0, 2)));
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

TEST(other_lines_ban_nobody)
{
    ASSERT(!listed("\r\nno-such-host.invalid\r\n127.0.0.2x\r\n", address(127, 0, 0, 2)));
    ASSERT(!bc_ban_listed("no_such_file.tmp", address(127, 0, 0, 2)));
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

TEST(no_password_takes_anything)
{
    ASSERT(bc_password_matches("", SECRET, sizeof(SECRET)));
    ASSERT(bc_password_matches(NULL, NULL, 0));
}

TEST_MAIN_BEGIN()
    bc_net_init();
    RUN(a_listed_address_is_banned);
    RUN(a_host_name_bans_its_address);
    RUN(a_part_of_255_stands_for_any);
    RUN(other_lines_ban_nobody);
    RUN(the_password_is_compared_without_regard_to_case);
    RUN(no_password_takes_anything);
TEST_MAIN_END()
