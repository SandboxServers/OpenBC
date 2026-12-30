/* Remote administration: only who has the secret is obeyed, nothing said can be said
 * again, and whoever stalls or sends rubbish holds nobody up. */
#include "test_util.h"

#ifdef _WIN32
#  include <winsock2.h>
#  include <windows.h>
typedef SOCKET sock_t;
#  define NO_SOCK INVALID_SOCKET
#  define SHUT(s) closesocket(s)
#  define NAP()   Sleep(1)
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netinet/in.h>
#  include <sys/select.h>
#  include <sys/socket.h>
#  include <unistd.h>
typedef int sock_t;
#  define NO_SOCK (-1)
#  define SHUT(s) close(s)
#  define NAP()   usleep(1000)
#endif

#include "openbc/log.h"
#include "openbc/net.h"
#include "openbc/server_state.h"
#include "server_admin.h"
#include "server_rcon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PORT 30411

static const u8 SECRET[] = "a secret of the test, 32 bytes.";
#define SECRET_LEN ((int)sizeof(SECRET) - 1)

static u32 g_now;                       /* the server's clock is the test's */
static int g_ran;                       /* commands obeyed */
static char g_last[BC_RCON_LINE];

static bool run(const char *line, bc_admin_out_fn out, void *ctx)
{
    g_ran++;
    snprintf(g_last, sizeof(g_last), "%s", line);
    out(ctx, "one");
    out(ctx, "two");
    return strcmp(line, "refuse") != 0;
}

static bool begin(void)
{
    const bc_rcon_cfg_t cfg = { htonl(INADDR_LOOPBACK), PORT, false,
                                SECRET, SECRET_LEN, run };
    g_ran = 0;
    g_now = 1000;
    const char *wrong = bc_rcon_start(&cfg);
    if (wrong) printf("\n    HARNESS: port %u: %s\n    ", PORT, wrong);
    return !wrong;
}

static void ticks(int n)
{
    for (int i = 0; i < n; i++) {
        bc_rcon_tick(g_now);
        NAP();
    }
}

/* What there is to read, waiting a moment for it: 0 closed, -1 nothing. */
static int take(sock_t s, char *buf, int size)
{
    for (int i = 0; i < 100; i++) {
        bc_rcon_tick(g_now);
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        struct timeval wait = { 0, 2000 };
        if (select((int)s + 1, &set, NULL, NULL, &wait) > 0) {
            const int n = (int)recv(s, buf, size - 1, 0);
            buf[n > 0 ? n : 0] = '\0';
            return n > 0 ? n : 0;
        }
    }
    return -1;
}

static bool closed(sock_t s)
{
    char buf[64];
    return take(s, buf, sizeof(buf)) == 0;
}

static bool nonce_of(const char *digits, u8 out[32])
{
    for (int i = 0; i < 32; i++) {
        unsigned v;
        if (sscanf(digits + 2 * i, "%2x", &v) != 1) return false;
        out[i] = (u8)v;
    }
    return true;
}

typedef struct {
    sock_t s;
    u8     nonce[32];
    char   line[BC_RCON_LINE + 1];      /* the last one said */
    int    len;
} client_t;

static bool come(client_t *c)
{
    struct sockaddr_in at;
    memset(&at, 0, sizeof(at));
    at.sin_family = AF_INET;
    at.sin_port = htons(PORT);
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    c->s = socket(AF_INET, SOCK_STREAM, 0);
    if (c->s == NO_SOCK || connect(c->s, (struct sockaddr *)&at, sizeof(at)) != 0) return false;
    char hello[128];
    if (take(c->s, hello, sizeof(hello)) != 14 + 64 + 1) return false;
    return memcmp(hello, "openbc-rcon/1 ", 14) == 0 && nonce_of(hello + 14, c->nonce);
}

static void sign(client_t *c, const u8 *secret, const char *command)
{
    u8 body[32 + BC_RCON_LINE], mac[32];
    const size_t n = strlen(command);
    memcpy(body, c->nonce, 32);
    memcpy(body + 32, command, n);
    bc_rcon_mac(secret, SECRET_LEN, 'c', body, 32 + n, mac);
    c->len = 0;
    for (int i = 0; i < 32; i++) c->len += snprintf(c->line + c->len, 3, "%02x", mac[i]);
    c->len += snprintf(c->line + c->len, sizeof(c->line) - (size_t)c->len, " %s\n", command);
}

static void say_line(client_t *c, const char *bytes, int len)
{
    send(c->s, bytes, len, 0);
}

/* The answer, checked against the secret: its verdict and text. */
static bool answer(client_t *c, char verdict[3], char *text, int size)
{
    static char got[BC_RCON_ANSWER + 256];
    int at = 0, head = 0, length = -1;
    char mac[65], next[65];
    while (length < 0 || at - head < length) {
        const int n = take(c->s, got + at, (int)sizeof(got) - at);
        if (n <= 0) return false;
        at += n;
        const char *end = memchr(got, '\n', (size_t)at);
        if (length < 0 && end) {
            head = (int)(end - got) + 1;
            if (sscanf(got, "%2s %d %64s %64s", verdict, &length, mac, next) != 4) return false;
        }
    }
    if (length >= size) return false;
    memcpy(text, got + head, (size_t)length);
    text[length] = '\0';
    static u8 body[64 + 4 + BC_RCON_ANSWER];
    u8 right[32], nonce[32];
    if (!nonce_of(next, nonce)) return false;
    memcpy(body, c->nonce, 32);
    memcpy(body + 32, nonce, 32);
    memcpy(body + 64, verdict, 2);
    body[66] = '\n';
    memcpy(body + 67, text, (size_t)length);
    bc_rcon_mac(SECRET, SECRET_LEN, 's', body, 67 + (size_t)length, right);
    char digits[65];
    for (int i = 0; i < 32; i++) snprintf(digits + 2 * i, 3, "%02x", right[i]);
    memcpy(c->nonce, nonce, 32);
    return strcmp(digits, mac) == 0;
}

/* HMAC-SHA256, the second case of RFC 4231 with the tag in front of its text. */
TEST(the_mac_is_hmac_sha256)
{
    u8 mac[32];
    bc_rcon_mac((const u8 *)"Jefe", 4, 'c', "", 0, mac);
    /* python: hmac.new(b"Jefe", b"openbc-rcon/1 c", "sha256").hexdigest() */
    static const char want[] = "383daff8cad5e11f70e904eb29583a3779eb590728783759c058730db4e5dd24";
    char got[65];
    for (int i = 0; i < 32; i++) snprintf(got + 2 * i, 3, "%02x", mac[i]);
    ASSERT(strcmp(got, want) == 0);
}

TEST(only_this_machine_is_listened_to_unless_told)
{
    bc_rcon_cfg_t cfg = { 0, PORT, false, SECRET, SECRET_LEN, run };
    ASSERT(bc_rcon_start(&cfg) != NULL);            /* every address */
    cfg.bind_ip = htonl(0x7F000002);
    ASSERT(bc_rcon_start(&cfg) != NULL);
    cfg.bind_ip = htonl(INADDR_LOOPBACK);
    cfg.secret_len = BC_RCON_SECRET_MIN - 1;
    ASSERT(bc_rcon_start(&cfg) != NULL);
    cfg.secret_len = 0;
    ASSERT(bc_rcon_start(&cfg) != NULL);
}

TEST(a_secret_file_is_read_without_its_line_end)
{
    static const char *const file = "test_rcon_secret.tmp";
    u8 got[BC_RCON_SECRET_MAX + 2];
    int len = 0;
    FILE *f = fopen(file, "wb");
    ASSERT(f != NULL);
    fputs("0123456789abcdef\r\n", f);
    fclose(f);
    const bool good = !bc_rcon_secret(file, got, &len) && len == 16;
    f = fopen(file, "wb");
    fputs("short\n", f);
    fclose(f);
    const bool too_short = bc_rcon_secret(file, got, &len) != NULL && len == 0;
    f = fopen(file, "wb");
    fclose(f);
    const bool empty = bc_rcon_secret(file, got, &len) != NULL && len == 0;
    f = fopen(file, "wb");                  /* the longest there is, and a byte more */
    for (int i = 0; i < BC_RCON_SECRET_MAX; i++) fputc('s', f);
    fputs("\r\nX", f);
    fclose(f);
    const bool more = bc_rcon_secret(file, got, &len) != NULL && len == 0;
    remove(file);
    const bool missing = bc_rcon_secret(file, got, &len) != NULL;
    ASSERT(good && too_short && empty && more && missing);
}

TEST(a_right_command_is_done_and_the_next_one_too)
{
    client_t c;
    char verdict[3], text[256];
    ASSERT(begin());
    ASSERT(come(&c));
    sign(&c, SECRET, "say hello there");
    say_line(&c, c.line, c.len);
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    ASSERT(strcmp(verdict, "ok") == 0 && strcmp(text, "one\ntwo\n") == 0);
    ASSERT(strcmp(g_last, "say hello there") == 0);
    sign(&c, SECRET, "refuse");
    say_line(&c, c.line, c.len);
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    ASSERT(strcmp(verdict, "no") == 0 && g_ran == 2);
    sign(&c, SECRET, "a\x1b[2J");                    /* signed, and still not passed on */
    say_line(&c, c.line, c.len);
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    ASSERT(strcmp(verdict, "no") == 0 && g_ran == 2);
    SHUT(c.s);
    bc_rcon_stop();
}

TEST(a_wrong_secret_closes_and_holds_off_longer_each_time)
{
    static const u8 other[] = "not the secret of this test.....";
    client_t c, beside, again;
    ASSERT(begin());
    ASSERT(come(&beside));
    ASSERT(come(&c));
    sign(&c, other, "players");
    say_line(&c, c.line, c.len);
    ASSERT(closed(c.s) && closed(beside.s) && g_ran == 0);
    SHUT(c.s);
    SHUT(beside.s);
    ASSERT(!come(&again));                           /* not even greeted */
    SHUT(again.s);
    g_now += BC_RCON_WAIT_MS;
    ASSERT(come(&c));
    sign(&c, other, "players");
    say_line(&c, c.line, c.len);
    ASSERT(closed(c.s));
    SHUT(c.s);
    g_now += BC_RCON_WAIT_MS;                        /* now twice that */
    ASSERT(!come(&again));
    SHUT(again.s);
    g_now += BC_RCON_WAIT_MS;
    ASSERT(come(&c));
    SHUT(c.s);
    ASSERT(g_ran == 0);
    bc_rcon_stop();
}

TEST(nothing_can_be_said_again)
{
    client_t c, d;
    char verdict[3], text[256], kept[BC_RCON_LINE + 1];
    ASSERT(begin());
    ASSERT(come(&c));
    sign(&c, SECRET, "restart");
    say_line(&c, c.line, c.len);
    const int len = c.len;
    memcpy(kept, c.line, (size_t)len);
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    say_line(&c, kept, len);                         /* on the same connection */
    ASSERT(closed(c.s) && g_ran == 1);
    SHUT(c.s);
    g_now += BC_RCON_WAIT_MS;
    ASSERT(come(&d));
    say_line(&d, kept, len);                         /* and on another */
    ASSERT(closed(d.s) && g_ran == 1);
    SHUT(d.s);
    bc_rcon_stop();
}

TEST(rubbish_is_not_obeyed)
{
    static char much[3 * BC_RCON_LINE];
    memset(much, 'a', sizeof(much));
    const char *const lines[] = { "\n", "players\n", "zz zz\n", "\x00\xff\x13\n",
        "0000000000000000000000000000000000000000000000000000000000000000 players\n" };
    const int lens[] = { 1, 8, 6, 4, 73 };
    client_t c;
    ASSERT(begin());
    for (int i = 0; i < 5; i++) {
        g_now += BC_RCON_WAIT_MAX_MS;
        ASSERT(come(&c));
        say_line(&c, lines[i], lens[i]);
        ASSERT(closed(c.s));
        SHUT(c.s);
    }
    g_now += BC_RCON_WAIT_MAX_MS;
    ASSERT(come(&c));
    say_line(&c, much, (int)sizeof(much));           /* a line without an end */
    char rest[64];
    ASSERT(take(c.s, rest, sizeof(rest)) == 0 && g_ran == 0);   /* closed, or reset */
    SHUT(c.s);
    bc_rcon_stop();
}

TEST(who_stalls_holds_nobody_up)
{
    client_t half, mute, fifth[BC_RCON_CONNS], c;
    char verdict[3], text[256];
    ASSERT(begin());
    ASSERT(come(&half));
    say_line(&half, "0123", 4);
    ASSERT(come(&mute));
    ASSERT(come(&c));                                /* served beside them */
    sign(&c, SECRET, "status");
    say_line(&c, c.line, c.len);
    const u64 began = bc_us_now();
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    for (int i = 0; i < 1000; i++) bc_rcon_tick(g_now);
    ASSERT(bc_us_now() - began < 3000000);
    ASSERT(come(&fifth[0]));                         /* the fourth place */
    ASSERT(!come(&fifth[1]));                        /* there is no fifth */
    SHUT(fifth[1].s);
    g_now += BC_RCON_HELLO_MS + 1;
    ticks(3);
    ASSERT(closed(half.s) && closed(mute.s) && closed(fifth[0].s));
    sign(&c, SECRET, "status");                      /* who is known may be idle longer */
    say_line(&c, c.line, c.len);
    ASSERT(answer(&c, verdict, text, sizeof(text)));
    g_now += BC_RCON_IDLE_MS + 1;
    ticks(3);
    ASSERT(closed(c.s));
    SHUT(half.s);
    SHUT(mute.s);
    SHUT(fifth[0].s);
    SHUT(c.s);
    bc_rcon_stop();
}

static void unheard(void *ctx, const char *line)
{
    (void)ctx;
    (void)line;
}

TEST(a_password_is_not_logged_and_a_long_command_is_not_cut)
{
    char out[64];
    bc_admin_logged("passwordPUBLIC_SAMPLE", out, sizeof(out));    /* a tab was taken out */
    ASSERT(strcmp(out, "password ...") == 0);
    bc_admin_logged("password", out, sizeof(out));
    ASSERT(strcmp(out, "password") == 0);
    char line[600];
    memset(line, ' ', sizeof(line));
    memcpy(line, "restart", 7);
    line[sizeof(line) - 2] = 'x';
    line[sizeof(line) - 1] = '\0';
    ASSERT(!bc_admin_do(line, unheard, NULL));
}

TEST_MAIN_BEGIN()
    bc_log_init(LOG_ERROR, NULL);
    if (!bc_net_init()) return 1;
    RUN(the_mac_is_hmac_sha256);
    RUN(only_this_machine_is_listened_to_unless_told);
    RUN(a_secret_file_is_read_without_its_line_end);
    RUN(a_right_command_is_done_and_the_next_one_too);
    RUN(a_wrong_secret_closes_and_holds_off_longer_each_time);
    RUN(nothing_can_be_said_again);
    RUN(rubbish_is_not_obeyed);
    RUN(who_stalls_holds_nobody_up);
    RUN(a_password_is_not_logged_and_a_long_command_is_not_cut);
TEST_MAIN_END()
