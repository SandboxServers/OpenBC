#ifndef OPENBC_NET_H
#define OPENBC_NET_H

#include "openbc/types.h"

/*
 * UDP socket abstraction for BC protocol.
 *
 * Single non-blocking UDP socket shared between GameSpy queries and
 * game protocol. First-byte demultiplexing: '\' prefix = GameSpy
 * (plaintext), otherwise = TGNetwork packet (AlbyRules encrypted).
 *
 * Uses Winsock2 on Windows (cross-compiled via mingw).
 */

/* Network address (IPv4) */
typedef struct {
    u32 ip;     /* Network byte order */
    u16 port;   /* Network byte order */
} bc_addr_t;

/* UDP socket */
typedef struct {
    int fd;     /* SOCKET handle (cast from SOCKET type) */
} bc_socket_t;

/* Initialize networking subsystem (calls WSAStartup on Windows) */
bool bc_net_init(void);

/* Shutdown networking subsystem (calls WSACleanup on Windows) */
void bc_net_shutdown(void);

/* Create and bind a non-blocking UDP socket */
bool bc_socket_open(bc_socket_t *sock, u16 port);

/* The same on one of this computer's addresses, in network byte order. */
bool bc_socket_open_at(bc_socket_t *sock, u32 ip, u16 port);

/* The same, for the port a server is found at: nobody else gets it, on any address.
 * Windows would otherwise let a socket on every address open beside another program's on
 * one address, which then takes what is sent there; Linux and macOS refuse that anyway. */
bool bc_socket_open_server(bc_socket_t *sock, u32 ip, u16 port);

/* Close a socket */
void bc_socket_close(bc_socket_t *sock);

/* Send data to an address. Returns bytes sent, or -1 on error. */
int bc_socket_send(bc_socket_t *sock, const bc_addr_t *to,
                   const u8 *data, int len);

/* Receive data. Returns bytes read, 0 if nothing available, -1 on error.
 * Fills 'from' with sender address. Empty datagrams are dropped internally so 0
 * means only that the socket is empty. */
int bc_socket_recv(bc_socket_t *sock, bc_addr_t *from,
                   u8 *buf, int buf_size);

/* As bc_socket_recv, but every datagram read -- empty or real -- costs one from *budget,
 * so the empty-skip loop shares the caller's receive-pass budget instead of a fresh one.
 * Returns the real datagram's length (>0), or 0 when the socket is empty, a read failed,
 * or *budget reached zero; *budget is left at what remains. */
int bc_socket_recv_counted(bc_socket_t *sock, bc_addr_t *from,
                           u8 *buf, int buf_size, int *budget);

/* The most datagrams a receive loop drains in one main-loop pass before it yields to
 * the tick; the rest waits in the socket for the next pass, so nothing is dropped. Set
 * far above the busiest measured legitimate load -- about 170 inbound datagrams in a
 * 33 ms interval at 64 captains, roughly double at 120 -- so it never bites a real
 * game, while still bounding a flood: the server keeps ticking instead of draining an
 * unbounded burst in one pass. At ~1000 passes a second this still clears ~1M
 * datagrams a second, far above any real rate. */
#define BC_RECV_PASS_CAP 1024

/* Address utilities */
bool bc_addr_equal(const bc_addr_t *a, const bc_addr_t *b);
void bc_addr_to_string(const bc_addr_t *addr, char *buf, int buf_size);

#endif /* OPENBC_NET_H */
