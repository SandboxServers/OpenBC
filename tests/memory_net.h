/*
 * The network for a test that compares a game byte for byte: datagrams handed from socket
 * to socket in this process's memory, there the moment they are sent. A real loopback does
 * not promise that (macOS delivers a step late now and then), and the server then gathers
 * the same messages into other packets. The test's build renames net.c's own six functions
 * (see the Makefile), so the server and the guests both come here.
 */
#ifndef OPENBC_MEMORY_NET_H
#define OPENBC_MEMORY_NET_H

#include "openbc/net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <winsock2.h>
#else
#  include <arpa/inet.h>
#endif

#define MEM_SOCKETS 8
#define MEM_WAITING 512
#define MEM_BYTES   2048

typedef struct {
    u16 port;           /* host order; 0 is a slot not in use */
    int first, count;
    struct { u16 from; int len; u8 data[MEM_BYTES]; } waiting[MEM_WAITING];
} mem_socket_t;

static mem_socket_t g_mem[MEM_SOCKETS];

bool bc_socket_open_at(bc_socket_t *sock, u32 ip, u16 port)
{
    (void)ip;
    for (int i = 0; i < MEM_SOCKETS; i++) {
        if (port && g_mem[i].port == port) return false;
    }
    for (int i = 0; i < MEM_SOCKETS; i++) {
        if (g_mem[i].port) continue;
        g_mem[i].port = port ? port : (u16)(50000 + i);
        g_mem[i].first = g_mem[i].count = 0;
        sock->fd = i + 1;
        return true;
    }
    return false;
}

bool bc_socket_open(bc_socket_t *sock, u16 port) { return bc_socket_open_at(sock, 0, port); }

bool bc_socket_open_server(bc_socket_t *sock, u32 ip, u16 port)
{
    return bc_socket_open_at(sock, ip, port);
}

void bc_socket_close(bc_socket_t *sock)
{
    if (sock->fd >= 1 && sock->fd <= MEM_SOCKETS) g_mem[sock->fd - 1].port = 0;
    sock->fd = -1;
}

/* What no socket here listens for is gone, as with UDP; what does not fit ends the test. */
int bc_socket_send(bc_socket_t *sock, const bc_addr_t *to, const u8 *data, int len)
{
    if (sock->fd < 1 || sock->fd > MEM_SOCKETS || len < 0) return -1;
    for (int i = 0; i < MEM_SOCKETS; i++) {
        mem_socket_t *m = &g_mem[i];
        if (!m->port || m->port != ntohs(to->port)) continue;
        if (len > MEM_BYTES || m->count == MEM_WAITING) {
            printf("memory net: port %u cannot take %d bytes more\n", m->port, len);
            exit(7);
        }
        const int at = (m->first + m->count++) % MEM_WAITING;
        m->waiting[at].from = g_mem[sock->fd - 1].port;
        m->waiting[at].len = len;
        memcpy(m->waiting[at].data, data, (size_t)len);
    }
    return len;
}

int bc_socket_recv(bc_socket_t *sock, bc_addr_t *from, u8 *buf, int buf_size)
{
    if (sock->fd < 1 || sock->fd > MEM_SOCKETS) return -1;
    mem_socket_t *m = &g_mem[sock->fd - 1];
    if (!m->count) return 0;
    const int len = m->waiting[m->first].len < buf_size ? m->waiting[m->first].len : buf_size;
    memcpy(buf, m->waiting[m->first].data, (size_t)len);
    from->ip = htonl(0x7F000001);
    from->port = htons(m->waiting[m->first].from);
    m->first = (m->first + 1) % MEM_WAITING;
    m->count--;
    return len;
}

/* As net.c's: each datagram taken costs one of the budget, empty ones are passed over. */
int bc_socket_recv_counted(bc_socket_t *sock, bc_addr_t *from, u8 *buf, int buf_size,
                           int *budget)
{
    while (*budget > 0) {
        const bool waits = sock->fd >= 1 && sock->fd <= MEM_SOCKETS && g_mem[sock->fd - 1].count;
        const int len = bc_socket_recv(sock, from, buf, buf_size);
        if (!waits) return len;
        (*budget)--;
        if (len != 0) return len;
    }
    return 0;
}

#endif /* OPENBC_MEMORY_NET_H */
