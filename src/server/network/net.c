#include "openbc/net.h"
#include "openbc/log.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  ifndef SIO_UDP_CONNRESET
#    define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#  endif
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <unistd.h>
#  include <errno.h>
#endif

bool bc_net_init(void)
{
#ifdef _WIN32
    WSADATA wsa;
    int err = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (err != 0) {
        LOG_ERROR("net", "WSAStartup failed: %d", err);
        return false;
    }
#endif
    return true;
}

void bc_net_shutdown(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

bool bc_socket_open(bc_socket_t *sock, u16 port)
{
    return bc_socket_open_at(sock, 0, port);
}

static bool open_udp(bc_socket_t *sock, u32 ip, u16 port, bool alone)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = ip;      /* 0 = every address */

#ifdef _WIN32
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        LOG_ERROR("net", "socket() failed: %d", WSAGetLastError());
        return false;
    }

    const BOOL exclusive = TRUE;
    if (alone && setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&exclusive,
                            sizeof(exclusive)) == SOCKET_ERROR)
        LOG_WARN("net", "The port cannot be kept to this server alone: %d", WSAGetLastError());

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        LOG_ERROR("net", "bind() failed on port %u: %d", port, WSAGetLastError());
        closesocket(s);
        return false;
    }

    /* Set non-blocking */
    u_long mode = 1;
    if (ioctlsocket(s, FIONBIO, &mode) == SOCKET_ERROR) {
        LOG_ERROR("net", "ioctlsocket() failed: %d", WSAGetLastError());
        closesocket(s);
        return false;
    }

    /* Windows otherwise answers a later read with "connection reset" for each packet
     * sent where nobody listens, one read per packet, and whoever reads until nothing is
     * there stops at the first of them with packets still waiting. Refused (Wine), the
     * reads take the reset as before. */
    BOOL report = FALSE;
    DWORD got = 0;
    (void)WSAIoctl(s, SIO_UDP_CONNRESET, &report, sizeof(report), NULL, 0, &got, NULL, NULL);

    sock->fd = (int)s;
#else
    (void)alone;                /* a port held on one address is refused without asking */
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == -1) {
        LOG_ERROR("net", "socket() failed: %d", errno);
        return false;
    }

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        LOG_ERROR("net", "bind() failed on port %u: %d", port, errno);
        close(s);
        return false;
    }

    /* Set non-blocking */
    int flags = fcntl(s, F_GETFL, 0);
    if (fcntl(s, F_SETFL, flags | O_NONBLOCK) == -1) {
        LOG_ERROR("net", "fcntl(O_NONBLOCK) failed: %d", errno);
        close(s);
        return false;
    }

    sock->fd = s;
#endif
    return true;
}

bool bc_socket_open_at(bc_socket_t *sock, u32 ip, u16 port)
{
    return open_udp(sock, ip, port, false);
}

bool bc_socket_open_server(bc_socket_t *sock, u32 ip, u16 port)
{
    return open_udp(sock, ip, port, true);
}

void bc_socket_close(bc_socket_t *sock)
{
#ifdef _WIN32
    if (sock->fd != (int)INVALID_SOCKET) {
        closesocket((SOCKET)sock->fd);
        sock->fd = (int)INVALID_SOCKET;
    }
#else
    if (sock->fd != -1) {
        close(sock->fd);
        sock->fd = -1;
    }
#endif
}

int bc_socket_send(bc_socket_t *sock, const bc_addr_t *to,
                   const u8 *data, int len)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = to->port;
    addr.sin_addr.s_addr = to->ip;

#ifdef _WIN32
    int sent = sendto((SOCKET)sock->fd, (const char *)data, len, 0,
                      (struct sockaddr *)&addr, sizeof(addr));
    if (sent == SOCKET_ERROR) {
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK) return 0;
        LOG_ERROR("net", "sendto() failed: err=%d, fd=%d, to=%u.%u.%u.%u:%u, len=%d",
                  err, sock->fd,
                  to->ip & 0xFF, (to->ip >> 8) & 0xFF,
                  (to->ip >> 16) & 0xFF, (to->ip >> 24) & 0xFF,
                  ntohs(to->port), len);
        return -1;
    }
#else
    int sent = (int)sendto(sock->fd, (const void *)data, (size_t)len, 0,
                           (struct sockaddr *)&addr, sizeof(addr));
    if (sent == -1) {
        if (errno == EWOULDBLOCK) return 0;
        LOG_ERROR("net", "sendto() failed: err=%d, fd=%d, to=%u.%u.%u.%u:%u, len=%d",
                  errno, sock->fd,
                  to->ip & 0xFF, (to->ip >> 8) & 0xFF,
                  (to->ip >> 16) & 0xFF, (to->ip >> 24) & 0xFF,
                  ntohs(to->port), len);
        return -1;
    }
#endif
    return sent;
}

/* A zero-length UDP datagram is a real datagram: recvfrom hands it back as 0 bytes,
 * the same value every caller's "while (recv() > 0)" drain loop reads as "nothing
 * left". One such datagram would therefore cut a receive pass short and leave real
 * packets queued until the next pass -- an unauthenticated sender could interleave
 * empty datagrams to throttle the server to about one real packet a pass. We drop
 * empty datagrams here and read on, so the ambiguous 0 only ever means an empty
 * socket. The count is bounded so a flood of empty datagrams still yields to the
 * tick (and the per-pass receive cap bounds the rest). */
#define BC_RECV_EMPTY_SKIP 4096

/* Reads one real datagram, skipping empty ones, but never consuming more than *budget
 * datagrams in all: each datagram read -- empty or not -- costs one from *budget, so the
 * caller's receive pass bounds the empty-skip loop too. An attacker interleaving empty
 * datagrams can no longer make this do more reads than the pass allows. Returns the real
 * datagram's length (>0), or 0 when the socket is empty (would-block), a read failed, or
 * the budget ran out on empty datagrams -- *budget is left at what remains. */
int bc_socket_recv_counted(bc_socket_t *sock, bc_addr_t *from,
                           u8 *buf, int buf_size, int *budget)
{
    struct sockaddr_in addr;

    while (*budget > 0) {
#ifdef _WIN32
        int addr_len = sizeof(addr);
        int received = recvfrom((SOCKET)sock->fd, (char *)buf, buf_size, 0,
                                (struct sockaddr *)&addr, &addr_len);
        if (received == SOCKET_ERROR) {
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK || err == WSAECONNRESET) return 0;
            return -1;
        }
#else
        socklen_t addr_len = sizeof(addr);
        int received = (int)recvfrom(sock->fd, (void *)buf, (size_t)buf_size, 0,
                                     (struct sockaddr *)&addr, &addr_len);
        if (received == -1) {
            if (errno == EWOULDBLOCK || errno == ECONNRESET) return 0;
            return -1;
        }
#endif
        (*budget)--;                    /* a datagram was consumed, empty or not */
        if (received == 0) continue;    /* empty datagram: dropped, read the next */

        /* Without a source address or port there is nobody to answer: as an empty one. */
        if (addr.sin_addr.s_addr == 0 || addr.sin_port == 0) continue;

        if (from) {
            from->ip = addr.sin_addr.s_addr;
            from->port = addr.sin_port;
        }
        return received;
    }
    return 0;   /* budget spent on empty datagrams; yield, the socket is still hot */
}

/* The plain receive: skip empty datagrams and return the next real one, with a budget of
 * its own so a caller that is not draining a whole pass still cannot be spun forever. The
 * server's main loop uses bc_socket_recv_counted directly, sharing one budget across the
 * pass. */
int bc_socket_recv(bc_socket_t *sock, bc_addr_t *from, u8 *buf, int buf_size)
{
    int budget = BC_RECV_EMPTY_SKIP;
    return bc_socket_recv_counted(sock, from, buf, buf_size, &budget);
}

bool bc_addr_equal(const bc_addr_t *a, const bc_addr_t *b)
{
    return a->ip == b->ip && a->port == b->port;
}

void bc_addr_to_string(const bc_addr_t *addr, char *buf, int buf_size)
{
    u32 ip = addr->ip;
    u16 port = ntohs(addr->port);
    snprintf(buf, (size_t)buf_size, "%u.%u.%u.%u:%u",
             ip & 0xFF, (ip >> 8) & 0xFF,
             (ip >> 16) & 0xFF, (ip >> 24) & 0xFF, port);
}
