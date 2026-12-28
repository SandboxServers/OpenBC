/* What the log of packets shows, and what it must not. */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/transport.h"

#define LOG_PATH "test_log_tmp.log"

/* Traces one message and gives back what the log file holds then. */
static const char *traced(u8 type, u8 *payload, int len)
{
    static char text[4096];
    static bc_packet_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.msg_count = 1;
    pkt.msgs[0].type = type;
    pkt.msgs[0].payload = payload;
    pkt.msgs[0].payload_len = len;

    bc_log_init(LOG_TRACE, LOG_PATH);
    bc_log_packet_trace(&pkt, 1, "RECV");
    bc_log_shutdown();

    FILE *f = fopen(LOG_PATH, "rb");
    size_t n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    if (f) fclose(f);
    remove(LOG_PATH);
    text[n] = '\0';
    return text;
}

/* flags, number, address, key, then "Se" */
static u8 g_connect[] = { 0x80, 0, 0, 127, 0, 0, 1, 0xA1, 0xA2, 0xA3, 0xA4,
                          'S', 0, 'e', 0 };

TEST(a_password_is_not_logged)
{
    const char *text = traced(BC_TRANSPORT_CONNECT, g_connect, (int)sizeof(g_connect));
    ASSERT(strstr(text, "A1 A2 A3 A4 password]") != NULL);
    ASSERT(strstr(text, "len=15") != NULL);
    ASSERT(strstr(text, "53 00") == NULL);
}

TEST(everything_else_is_logged_whole)
{
    const char *text = traced(BC_TRANSPORT_CONNECT, g_connect, BC_CONNECT_PASSWORD_AT);
    ASSERT(strstr(text, "A1 A2 A3 A4]") != NULL);
    text = traced(BC_TRANSPORT_KEEPALIVE, g_connect, (int)sizeof(g_connect));
    ASSERT(strstr(text, "A3 A4 53 00 65 00]") != NULL);
}

TEST_MAIN_BEGIN()
    RUN(a_password_is_not_logged);
    RUN(everything_else_is_logged_whole);
TEST_MAIN_END()
