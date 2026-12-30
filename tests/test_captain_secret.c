/* Who the server takes for one of its own captains. */

#include "test_util.h"
#include "server_captains.h"

#include <stdlib.h>
#include <string.h>

static u32 address(u8 a, u8 b, u8 c, u8 d)
{
    const u8 bytes[4] = { a, b, c, d };
    u32 ip;
    memcpy(&ip, bytes, sizeof(ip));
    return ip;
}

/* The password field of a connect: two bytes a letter, ended with a zero. */
static int field(u8 *out, const char *word)
{
    int n = 0;
    for (; *word; word++) { out[n++] = (u8)*word; out[n++] = 0; }
    out[n++] = 0;
    out[n++] = 0;
    return n;
}

TEST(only_the_secret_from_this_computer_is_a_captain)
{
    const u32 here = address(127, 0, 0, 1), lan = address(192, 168, 7, 3);
    u8 said[160], other[160];
    char secret[64];

    ASSERT(bc_captains_prepare(0));
    ASSERT(!bc_captains_knows((const u8 *)"", 0, here, 0));

    ASSERT(bc_captains_prepare(3));
    ASSERT_EQ_INT(3, bc_captains_seats());
    const char *set = getenv("OPENBC_CAPTAIN_SECRET");
    ASSERT(set != NULL && strlen(set) == 32);
    snprintf(secret, sizeof(secret), "%s", set);
    const int n = field(said, secret);
    ASSERT(bc_captains_knows(said, n, here, 0));
    ASSERT(!bc_captains_knows(said, n, lan, 0));              /* from elsewhere */
    ASSERT(bc_captains_knows(said, n, lan, lan));             /* the one address there is */
    ASSERT(!bc_captains_knows(NULL, 0, here, 0));             /* a name alone, or nothing */
    secret[31] = secret[31] == '0' ? '1' : '0';
    ASSERT(!bc_captains_knows(other, field(other, secret), here, 0));
    secret[31] = '\0';
    ASSERT(!bc_captains_knows(other, field(other, secret), here, 0));

    /* A new one at each start */
    ASSERT(bc_captains_prepare(3));
    ASSERT(!bc_captains_knows(said, n, here, 0));
}

TEST_MAIN_BEGIN()
    RUN(only_the_secret_from_this_computer_is_a_captain);
TEST_MAIN_END()
