/* ports: 29836 */
/*
 * test_security_recv.c — an empty datagram never cuts a receive pass short.
 *
 * recvfrom reports a zero-length UDP datagram as 0 bytes, the same value the server's
 * drain loop (while (bc_socket_recv(...) > 0)) reads as "the socket is empty". One
 * empty datagram would therefore end the pass with real packets still queued, and an
 * unauthenticated sender could interleave empty datagrams to throttle the server.
 * bc_socket_recv() now drops empty datagrams and reads on, so a 0 return means only
 * that the socket is empty.
 *
 * Each case runs its socket work in a helper that closes its sockets and balances
 * bc_net_init() with bc_net_shutdown() on every path, so a failed check cannot leave a
 * socket bound and fail the next case at bind().
 */

#include "test_util.h"
#include "openbc/net.h"
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <windows.h>
#  define MSLEEP(ms) Sleep(ms)
#else
#  include <arpa/inet.h>
#  include <unistd.h>
#  define MSLEEP(ms) usleep((unsigned)(ms) * 1000u)
#endif

#define RECV_PORT 29836

/* A failed check records the failure and jumps to the function's cleanup. */
#define CHECK(c) do { \
    if (!(c)) { printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #c); fail++; goto done; } \
} while (0)

static bc_addr_t loopback(u16 port)
{
    bc_addr_t a;
    a.ip = htonl(0x7F000001);
    a.port = htons(port);
    return a;
}

/* Drain whatever is already queued, so each case starts clean. */
static void drain(bc_socket_t *s)
{
    u8 buf[2048];
    bc_addr_t from;
    for (int i = 0; i < 10000; i++)
        if (bc_socket_recv(s, &from, buf, sizeof(buf)) <= 0) break;
}

/* An empty datagram in front of a real one must not hide the real one: a single recv
 * after both are delivered returns the real datagram, not 0. */
static int empty_does_not_end_the_drain(void)
{
    int fail = 0;
    bool net = false, rxo = false, txo = false;
    bc_socket_t rx, tx;
    memset(&rx, 0, sizeof(rx));
    memset(&tx, 0, sizeof(tx));

    CHECK(bc_net_init());            net = true;
    CHECK(bc_socket_open(&rx, RECV_PORT)); rxo = true;
    CHECK(bc_socket_open(&tx, 0));   txo = true;
    {
        bc_addr_t to = loopback(RECV_PORT);
        bc_socket_send(&tx, &to, (const u8 *)"", 0);        /* empty datagram first */
        bc_socket_send(&tx, &to, (const u8 *)"HELLO", 5);   /* then a real one */
        MSLEEP(30);                                          /* let both arrive */

        u8 buf[2048];
        bc_addr_t from;
        int n = bc_socket_recv(&rx, &from, buf, sizeof(buf));
        CHECK(n == 5);                                       /* not 0 (the empty one) */
        CHECK(memcmp(buf, "HELLO", 5) == 0);
    }
done:
    if (txo) bc_socket_close(&tx);
    if (rxo) bc_socket_close(&rx);
    if (net) bc_net_shutdown();
    return fail;
}

/* A lone empty datagram leaves the socket reading as empty (0), and a real datagram
 * sent afterward still comes through. */
static int lone_empty_reads_as_empty(void)
{
    int fail = 0;
    bool net = false, rxo = false, txo = false;
    bc_socket_t rx, tx;
    memset(&rx, 0, sizeof(rx));
    memset(&tx, 0, sizeof(tx));

    CHECK(bc_net_init());            net = true;
    CHECK(bc_socket_open(&rx, RECV_PORT)); rxo = true;
    CHECK(bc_socket_open(&tx, 0));   txo = true;
    {
        bc_addr_t to = loopback(RECV_PORT);
        drain(&rx);

        bc_socket_send(&tx, &to, (const u8 *)"", 0);
        MSLEEP(30);
        u8 buf[2048];
        bc_addr_t from;
        CHECK(bc_socket_recv(&rx, &from, buf, sizeof(buf)) == 0);  /* nothing to report */

        bc_socket_send(&tx, &to, (const u8 *)"AB", 2);
        MSLEEP(30);
        int n = bc_socket_recv(&rx, &from, buf, sizeof(buf));
        CHECK(n == 2 && memcmp(buf, "AB", 2) == 0);
    }
done:
    if (txo) bc_socket_close(&tx);
    if (rxo) bc_socket_close(&rx);
    if (net) bc_net_shutdown();
    return fail;
}

TEST(an_empty_datagram_does_not_end_the_drain)
{
    ASSERT(empty_does_not_end_the_drain() == 0);
}

TEST(a_lone_empty_datagram_reads_as_empty)
{
    ASSERT(lone_empty_reads_as_empty() == 0);
}

TEST_MAIN_BEGIN()
    RUN(an_empty_datagram_does_not_end_the_drain);
    RUN(a_lone_empty_datagram_reads_as_empty);
TEST_MAIN_END()
