/* Plays the clients of a recorded game to a host, each message at the time it was
 * sent, and records what the host says. Input and output are what
 * tools/read_trace.py writes, so the two can be compared:
 *
 *   seconds <tab> C>S or S>C <tab> client <tab> r(eliable) or u <tab> message in hex
 *
 * The clients join by themselves. They answer the file checks as they did then, or as
 * the file says that --answers names. An original host takes one client from an address:
 * with --from 127.0.0.2 the first uses that one, and the others count up from it. With
 * --ready file a client says "ready" (0x2A) when the input says so, not by itself. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#endif

#include "bot_client.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"

#define MAX_CLIENTS   8
#define MAX_LINE      8192

typedef struct {
    bot_client_t  net;
    bot_answers_t answers;
    bool          open;
    int           late;      /* messages that had to wait for a place to go */
    int           index;
} player_t;

typedef struct {
    double when;
    int    client;
    bool   reliable;
    int    len;
    u8    *data;
} said_t;

static player_t g_players[MAX_CLIENTS];
static said_t  *g_said;
static int      g_said_count;
static double   g_first = -1.0;
static double   g_now;
static FILE    *g_out;
static bot_answers_t g_answers;     /* for all, if any were given */
static u8       g_from[4];
static u32 g_key;               /* the connect key of --key, 0 = one for each client */
static bool     g_ready_from_file;

static void sleep_ms(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int read_hex(const char *s, u8 *out, int size)
{
    int n = 0;
    while (n < size && hex_digit(s[0]) >= 0 && hex_digit(s[1]) >= 0) {
        out[n++] = (u8)(hex_digit(s[0]) * 16 + hex_digit(s[1]));
        s += 2;
    }
    return n;
}

static bool load(const char *path)
{
    static char line[MAX_LINE];
    static u8 data[MAX_LINE / 2];
    int room = 0;
    FILE *f = fopen(path, "r");
    if (!f) return false;
    while (fgets(line, (int)sizeof(line), f)) {
        double when;
        int client, at = 0;
        char way[4], kind;
        if (sscanf(line, "%lf %3s %d %c %n", &when, way, &client, &kind, &at) < 4 ||
            at == 0 || strcmp(way, "C>S") != 0 || client < 0 || client >= MAX_CLIENTS)
            continue;
        int len = read_hex(line + at, data, (int)sizeof(data));
        if (len < 1) continue;
        if (g_first < 0.0) g_first = when;

        bot_answers_t *a = &g_players[client].answers;
        if (data[0] == BC_OP_CHECKSUM_RESP && len >= 2 && len <= BOT_ANSWER_SIZE &&
            a->count < BOT_MAX_ANSWERS) {
            a->list[a->count].round = data[1];
            a->list[a->count].len = len;
            memcpy(a->list[a->count].data, data, (size_t)len);
            a->count++;
        }
        if (g_said_count == room) {
            room = room ? room * 2 : 4096;
            said_t *more = realloc(g_said, (size_t)room * sizeof(*more));
            if (!more) { fclose(f); return false; }
            g_said = more;
        }
        said_t *s = &g_said[g_said_count];
        s->data = malloc((size_t)len);
        if (!s->data) { fclose(f); return false; }
        memcpy(s->data, data, (size_t)len);
        s->when = when;
        s->client = client;
        s->reliable = kind == 'r';
        s->len = len;
        g_said_count++;
    }
    fclose(f);
    return g_said_count > 0;
}

static void on_message(void *ctx, const u8 *payload, int len)
{
    const player_t *p = (const player_t *)ctx;
    fprintf(g_out, "%.3f\tS>C\t%d\t%c\t", g_now, p->index,
            p->net.came_reliably ? 'r' : '-');
    for (int i = 0; i < len; i++) fprintf(g_out, "%02x", payload[i]);
    fputc('\n', g_out);
}

static bool joins_by_itself(const said_t *s)
{
    return s->data[0] == BC_OP_CHECKSUM_RESP ||
           (s->data[0] == BC_OP_NEW_PLAYER_IN_GAME && !g_ready_from_file);
}

int main(int argc, char **argv)
{
    const char *join = NULL, *in = NULL, *out = NULL;
    double until = 1e12;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--join") == 0) join = argv[i + 1];
        else if (strcmp(argv[i], "--in") == 0) in = argv[i + 1];
        else if (strcmp(argv[i], "--out") == 0) out = argv[i + 1];
        else if (strcmp(argv[i], "--seconds") == 0) until = atof(argv[i + 1]);
        else if (strcmp(argv[i], "--key") == 0) g_key = (u32)strtoul(argv[i + 1], NULL, 10);
        else if (strcmp(argv[i], "--answers") == 0) {
            if (!bot_answers_load(&g_answers, argv[i + 1])) {
                fprintf(stderr, "cannot load %s\n", argv[i + 1]);
                return 1;
            }
        } else if (strcmp(argv[i], "--ready") == 0) {
            g_ready_from_file = strcmp(argv[i + 1], "file") == 0;
        } else if (strcmp(argv[i], "--from") == 0) {
            unsigned a, b, c, d;
            if (sscanf(argv[i + 1], "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || a < 1 ||
                a > 255 || b > 255 || c > 255 || d > 255 - MAX_CLIENTS) {
                fprintf(stderr, "%s is not an address to count up from\n", argv[i + 1]);
                return 2;
            }
            g_from[0] = (u8)a; g_from[1] = (u8)b; g_from[2] = (u8)c; g_from[3] = (u8)d;
        } else join = NULL, i = argc;
    }
    if (!join || !in || !out) {
        fprintf(stderr, "openbc-replay --join HOST:PORT --in MESSAGES --out MESSAGES "
                        "[--seconds N] [--from ADDRESS] [--answers FILE] "
                        "[--ready file] [--key NUMBER]\n");
        return 2;
    }
    bc_addr_t host;
    if (!bc_net_init() || !bot_resolve(join, &host)) {
        fprintf(stderr, "cannot reach %s\n", join);
        return 1;
    }
    if (!load(in)) { fprintf(stderr, "nothing to play in %s\n", in); return 1; }
    g_out = fopen(out, "w");
    if (!g_out) { fprintf(stderr, "cannot write %s\n", out); return 1; }

    u32 started = bc_ms_now();
    int next = 0, failed = 0;
    bool over = false;
    double sent_at = 0.0;              /* when a line last went */
    while (!over) {
        u32 now = bc_ms_now();
        double played = (double)(now - started) / 1000.0;
        g_now = g_first + played;

        /* In the order they were said; one that cannot go yet holds up the rest. */
        while (next < g_said_count && g_said[next].when <= g_now) {
            const said_t *s = &g_said[next];
            player_t *p = &g_players[s->client];
            if (!p->open) {
                p->index = s->client;
                snprintf(p->net.name, sizeof(p->net.name), "Player%d", s->client + 1);
                p->net.answers = g_answers.count ? &g_answers : &p->answers;
                if (g_from[0]) {
                    u8 own[4] = { g_from[0], g_from[1], g_from[2],
                                  (u8)(g_from[3] + s->client) };
                    memcpy(&p->net.from_ip, own, 4);
                }
                p->net.on_message = on_message;
                p->net.ctx = p;
                p->net.hold_ready = g_ready_from_file;
                p->net.say_key = g_key;
                p->open = true;
                if (!bot_client_open(&p->net, &host)) p->net.state = BOT_CLOSED;
            }
            if (!joins_by_itself(s) && p->net.state != BOT_CLOSED) {
                /* "Ready" is what gets a client into the game. */
                bool may = p->net.state == BOT_IN_GAME ||
                           (s->data[0] == BC_OP_NEW_PLAYER_IN_GAME && p->net.set_up);
                if (!may ||
                    !bot_client_send(&p->net, s->data, s->len, s->reliable)) {
                    p->late++;
                    break;
                }
            }
            next++;
            sent_at = g_now;
        }
        for (int i = 0; i < MAX_CLIENTS; i++) {
            player_t *p = &g_players[i];
            if (!p->open || p->net.state == BOT_CLOSED) continue;
            bot_client_update(&p->net, now);
            if (p->net.state == BOT_CLOSED) {
                fprintf(stderr, "client %d at %.1f s: %s\n", i, played, p->net.reason);
                failed++;
            }
        }
        /* Five seconds for the answers, from when the last line went: a host that
         * keeps a client waiting holds the lines up too. */
        over = played > until || (next == g_said_count && g_now > sent_at + 5.0 &&
                                  g_now > g_said[g_said_count - 1].when + 5.0);
        sleep_ms(2);
    }
    printf("%d of %d messages sent", next, g_said_count);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!g_players[i].open) continue;
        printf(", client %d waited %d times", i, g_players[i].late);
        bot_client_leave(&g_players[i].net);
    }
    printf("\n");
    for (int i = 0; i < g_said_count; i++) free(g_said[i].data);
    free(g_said);
    fclose(g_out);
    bc_net_shutdown();
    return failed ? 1 : 0;
}
