/* Two scripted guests and what they heard, for the tests that run one session twice. */
#ifndef OPENBC_WIRE_GUESTS_H
#define OPENBC_WIRE_GUESTS_H

#include "openbc/cipher.h"
#include "openbc/client_transport.h"
#include "openbc/net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <windows.h>
#  include <tlhelp32.h>
#else
#  include <arpa/inet.h>
#  include <unistd.h>
#endif

typedef struct {
    bc_socket_t sock;
    u8 dir;
} guest_t;

/* Everything both guests were sent, in order: [guest][length:2][bytes] */
typedef struct {
    u8  data[256 * 1024];
    int len, packets;
} heard_t;

__attribute__((unused)) static int threads(void)
{
#ifdef _WIN32
    /* Only threads that began in this program's own code: Windows starts workers of its
     * own when it likes, and those are none of telemetry's. */
    typedef LONG (WINAPI *query_t)(HANDLE, int, void *, ULONG, ULONG *);
    query_t query;
    FARPROC found = GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
    memcpy(&query, &found, sizeof(query));
    void *program = (void *)GetModuleHandleA(NULL);
    int n = 0;
    THREADENTRY32 e;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    e.dwSize = sizeof(e);
    for (BOOL more = Thread32First(snap, &e); more; more = Thread32Next(snap, &e))
    {
        if (e.th32OwnerProcessID != GetCurrentProcessId()) continue;
        HANDLE t = OpenThread(THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID);
        void *start = NULL;
        MEMORY_BASIC_INFORMATION at;
        /* 9: ThreadQuerySetWin32StartAddress */
        if (t && query && query(t, 9, &start, sizeof(start), NULL) == 0 &&
            VirtualQuery(start, &at, sizeof(at)) && at.AllocationBase == program)
            n++;
        if (t) CloseHandle(t);
    }
    CloseHandle(snap);
    return n;
#elif defined(__linux__)
    int n = 0;
    char line[128];
    FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(line, sizeof(line), f))
        if (sscanf(line, "Threads: %d", &n) == 1) break;
    if (f) fclose(f);
    return n;
#else
    return 0;       /* not counted here; the two other systems do */
#endif
}

static void say(const guest_t *g, u16 port, const u8 *msgs, int len, int count)
{
    const bc_addr_t server = { htonl(0x7F000001), htons(port) };
    u8 pkt[BC_MAX_PACKET_SIZE];
    pkt[0] = g->dir;
    pkt[1] = (u8)count;
    memcpy(pkt + 2, msgs, (size_t)len);
    alby_cipher_encrypt(pkt, (size_t)len + 2);
    bc_socket_send((bc_socket_t *)&g->sock, &server, pkt, len + 2);
}

/* One reliable game message from a guest. */
static void tell(const guest_t *g, u16 port, u16 seq, const u8 *payload, int len)
{
    /* [0x32][length of the whole message][reliable][number, 0][payload] */
    u8 msg[256] = { 0x32, 0, 0x80, (u8)seq, 0 };
    if (len <= 0 || len > 250) return;
    msg[1] = (u8)(len + 5);
    memcpy(msg + 5, payload, (size_t)len);
    say(g, port, msg, len + 5, 1);
}

static void hear(heard_t *heard, int who, const u8 *buf, int len)
{
    if (heard->len + len + 3 > (int)sizeof(heard->data)) return;
    heard->data[heard->len++] = (u8)who;
    heard->data[heard->len++] = (u8)len;
    heard->data[heard->len++] = (u8)(len >> 8);
    memcpy(heard->data + heard->len, buf, (size_t)len);
    heard->len += len;
    heard->packets++;
}

static const char *g_self;

/* The bytes of a file, -1 if there is none. */
static long contents(const char *path, u8 *into, long size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    const long n = (long)fread(into, 1, (size_t)size, f);
    fclose(f);
    return n;
}

static int in_a_process(const char *way, const char *out)
{
    char command[1024];
#ifdef _WIN32
    snprintf(command, sizeof(command), "\"\"%s\" %s %s\"", g_self, way, out);
#else
    snprintf(command, sizeof(command), "\"%s\" %s %s", g_self, way, out);
#endif
    fflush(stdout);
    return system(command);
}

/* The packet of a heard_t's bytes that holds byte `at`, said in full. */
static void say_packet(const char *name, const u8 *d, long n, long at)
{
    long i = 0;
    for (int number = 0; i + 3 <= n; number++) {
        const long len = d[i + 1] | (long)d[i + 2] << 8;
        if (at < i + 3 + len) {
            printf("    %s: packet %d, guest %d, %ld bytes, the difference %ld bytes in:",
                   name, number, d[i], len, at - i - 3);
            for (long k = i + 3; k < i + 3 + len && k < n; k++) printf(" %02X", d[k]);
            printf("\n");
            return;
        }
        i += 3 + len;
    }
}

/* The two files, byte for byte: true if the same, the first difference said if not. */
static bool same_bytes(const u8 *off, long n_off, const u8 *on, long n_on)
{
    for (long i = 0; i < n_off && i < n_on; i++)
        if (off[i] != on[i]) {
            printf("    first difference at byte %ld: %02X against %02X\n", i, off[i], on[i]);
            say_packet("first", off, n_off, i);
            say_packet("second", on, n_on, i);
            return false;
        }
    if (n_off != n_on) printf("    %ld bytes against %ld\n", n_off, n_on);
    return n_off == n_on;
}

#endif /* OPENBC_WIRE_GUESTS_H */
