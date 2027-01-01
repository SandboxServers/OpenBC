#include "server_admin.h"

#include "openbc/access.h"
#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_door.h"
#include "openbc/server_handshake.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "server_captains.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <arpa/inet.h>
#endif

#define WIDTH       512
#define SAY_MAX     200                 /* a chat line the game can show */
#define TICK_SPAN   60000u
#define SHUTDOWN_MAX 3600               /* seconds */

typedef struct {
    bc_admin_out_fn out;
    void           *ctx;
} to_t;

static void say(const to_t *to, const char *fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    to->out(to->ctx, line);
}

/* --- Tick times: the gaps between ticks in this minute and the one before --- */

static struct { u32 count, sum, longest; } g_ticks[2];
static u32 g_tick_last, g_span_began;
static u64 g_up_ms;                          /* since the first tick: not the match clock */
static bool g_ticked;
static const char *g_build = "unknown";

void bc_admin_set_build(const char *build) { g_build = build; }

static void note_tick(u32 now_ms)
{
    if (!g_ticked) {
        g_ticked = true;
        g_tick_last = g_span_began = now_ms;
        return;
    }
    if (now_ms - g_span_began >= TICK_SPAN) {
        g_ticks[1] = g_ticks[0];
        memset(&g_ticks[0], 0, sizeof(g_ticks[0]));
        g_span_began = now_ms;
    }
    const u32 gap = now_ms - g_tick_last;
    g_tick_last = now_ms;
    g_up_ms += gap;
    g_ticks[0].count++;
    g_ticks[0].sum += gap;
    if (gap > g_ticks[0].longest) g_ticks[0].longest = gap;
}

/* --- Announced shutdown --- */

static struct {
    bool on;
    u32  at;                            /* when, on the server's clock */
    int  told;                          /* seconds left at the last announcement */
    char why[SAY_MAX];
} g_down;

/* Seconds before the end at which the players are reminded, besides at the start. */
static const int MARKS[] = { 1800, 600, 300, 120, 60, 30, 10, 5, 4, 3, 2, 1 };

static void announce(const char *fmt, ...)
{
    char text[SAY_MAX + 1];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    bc_server_say(0, text);
    bc_log_say("admin", "%s", text);
}

static void announce_left(int seconds)
{
    const bool minutes = seconds >= 120 && seconds % 60 == 0;
    announce("shutting down in %d %s%s%s", minutes ? seconds / 60 : seconds,
             minutes ? "minutes" : seconds == 1 ? "second" : "seconds",
             g_down.why[0] ? ": " : "", g_down.why);
    g_down.told = seconds;
}

static void count_down(u32 now_ms)
{
    if (!g_down.on) return;
    const i32 left_ms = (i32)(g_down.at - now_ms);
    if (left_ms <= 0) {
        g_down.on = false;
        bc_log_say("admin", "shutting down, as announced");
        g_running = false;
        return;
    }
    const int left = (left_ms + 999) / 1000;
    int due = 0;                        /* the last mark that has been reached */
    for (size_t i = 0; i < sizeof(MARKS) / sizeof(MARKS[0]); i++)
        if (left <= MARKS[i]) due = MARKS[i];
    if (due && due < g_down.told) announce_left(due);
}

void bc_admin_tick(u32 now_ms)
{
    note_tick(now_ms);
    count_down(now_ms);
}

/* --- Who --- */

static bool seated(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    return p->state >= PEER_WAITING && p->state != PEER_REFUSED;
}

static void shown_name(const bc_peer_t *peer, char *shown, size_t cap)
{
    size_t k = 0;                       /* as it can be typed back */
    for (; peer->name[k] && k + 1 < cap; k++) {
        const unsigned char ch = (unsigned char)peer->name[k];
        shown[k] = (ch < 0x20 || ch > 0x7e) ? '?' : ch == ' ' ? '_' : (char)ch;
    }
    shown[k] = '\0';
}

static int seat_named(const to_t *to, const char *name)
{
    const int seat = bc_seat_by_name(name);
    if (seat < 0) say(to, "%s may be any of several players", name);
    if (seat == 0) say(to, "no one player is called %s", name);
    return seat > 0 ? seat : 0;
}

/* --- The commands --- */

static bool cmd_players(const to_t *to, char *args)
{
    (void)args;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *peer = &g_peers.peers[i];
        if (peer->state < PEER_WAITING) continue;
        char shown[sizeof(peer->name)];
        shown_name(peer, shown, sizeof(shown));
        say(to, "%s %s", peer->captain ? "captain" : peer->other_game ? "other" : "player",
            shown);
    }
    return true;
}

static bool cmd_status(const to_t *to, char *args)
{
    (void)args;
    int people = 0, captains = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (!seated(i)) continue;
        if (g_peers.peers[i].captain) captains++; else people++;
    }
    const u32 up = (u32)(g_up_ms / 1000u);
    say(to, "version %s", g_build);
    if (g_down.on)
        say(to, "shutting down in %d s", (int)((i32)(g_down.at - bc_ms_now()) + 999) / 1000);
    say(to, "uptime %u s", (unsigned)up);
    say(to, "map %s, system %d", g_map_name ? g_map_name : "?", g_system_index);
    say(to, "players %d of %d places, captains %d", people,
        g_max_players > 1 ? g_max_players - 1 : 1, captains);
    if (g_game_ended) say(to, "round ended");
    else if (g_time_limit > 0)
        say(to, "round running, %d s of %d left",
            (int)(g_round_end_time - g_game_time), g_time_limit * 60);
    else say(to, "round running, no time limit");
    if (g_frag_limit > 0) say(to, "frag limit %d", g_frag_limit);
    const u32 count = g_ticks[0].count + g_ticks[1].count;
    const u32 longest = g_ticks[0].longest > g_ticks[1].longest ? g_ticks[0].longest
                                                                : g_ticks[1].longest;
    if (count)
        say(to, "ticks, last minute or two: every %.1f ms, longest %u ms",
            (double)(g_ticks[0].sum + g_ticks[1].sum) / count, (unsigned)longest);
    return true;
}

bool bc_server_say(int seat, const char *text)
{
    if (!*text) return false;
    char line[SAY_MAX + 16];
    snprintf(line, sizeof(line), "SERVER: %.*s", SAY_MAX, text);
    u8 msg[sizeof(line) + 16];
    const int len = bc_build_chat(msg, (int)sizeof(msg),
                                  bc_player_id_of(&g_player_ids, 0), false, line);
    if (len <= 0) return false;
    if (seat) return bc_queue_reliable(seat, msg, len);
    bool queued = true;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME)
            queued = bc_queue_reliable(i, msg, len) && queued;
    return queued;
}

static bool cmd_say(const to_t *to, char *args)
{
    if (!bc_server_say(0, args)) return false;
    say(to, "said");
    return true;
}

static bool cmd_tell(const to_t *to, char *args)
{
    char *text = strchr(args, ' ');
    /* "tell Beta Two hello" with a Beta and a Beta Two: not sent to a guess. */
    for (char *end = text ? strchr(text + 1, ' ') : NULL; end; end = strchr(end + 1, ' ')) {
        *end = '\0';
        const bool longer = bc_seat_by_name(args) > 0;
        if (longer) say(to, "that may be for %s: type a name's spaces as _", args);
        *end = ' ';
        if (longer) return false;
    }
    if (text) {
        *text++ = '\0';
        while (*text == ' ') text++;
    }
    const int seat = seat_named(to, args);
    if (!seat) return false;
    if (!text || !bc_server_say(seat, text)) {
        say(to, "nothing to tell");
        return false;
    }
    say(to, "told %s", args);
    return true;
}

static bool cmd_kick(const to_t *to, char *args)
{
    if (!bc_boot_by_name(args)) {
        say(to, "kicked nobody: no one player is called %s", args);
        return false;
    }
    say(to, "kicked %s", args);
    return true;
}

/* --- The ban list, a file the door reads again at every connect --- */

/* An address as the ban list's reader takes it, written one way. */
static bool dotted(const char *s, char *out, size_t cap)
{
    u8 part[4];
    if (!bc_ban_address(s, part)) return false;
    snprintf(out, cap, "%u.%u.%u.%u", part[0], part[1], part[2], part[3]);
    return true;
}

static bool ban_line_add(const char *address)
{
    FILE *f = fopen(g_banlist_path, "rb");
    int last = '\n';
    if (f) {
        if (fseek(f, -1, SEEK_END) == 0) last = fgetc(f);
        fclose(f);
    }
    f = fopen(g_banlist_path, "ab");
    if (!f) return false;
    const bool ok = fprintf(f, "%s%s\n", last == '\n' ? "" : "\n", address) > 0;
    return (fclose(f) == 0) && ok;
}

/* The list without the lines that are this address; how many went, -1 if it cannot. */
static int ban_line_remove(const char *address)
{
    char tmp[600], line[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_banlist_path);
    FILE *in = fopen(g_banlist_path, "rb");
    if (!in) return -1;
    FILE *out = fopen(tmp, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    int gone = 0;
    bool ok = true;
    while (ok && fgets(line, sizeof(line), in)) {
        char entry[sizeof(line)], same[20];
        snprintf(entry, sizeof(entry), "%s", line + strspn(line, " \t"));
        size_t n = strlen(entry);
        while (n && strchr(" \t\r\n", entry[n - 1])) entry[--n] = '\0';
        if (dotted(entry, same, sizeof(same)) && strcmp(same, address) == 0) gone++;
        else ok = fputs(line, out) >= 0;
    }
    if (ferror(in)) ok = false;         /* half a list must not replace the whole */
    fclose(in);
    ok = (fclose(out) == 0) && ok;
#ifdef _WIN32
    if (ok && gone) ok = MoveFileExA(tmp, g_banlist_path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    if (ok && gone) ok = rename(tmp, g_banlist_path) == 0;
#endif
    if (!ok || !gone) remove(tmp);
    return ok ? gone : -1;
}

/* Everybody now on the list leaves. */
static int throw_out_listed(const to_t *to)
{
    int out = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (!seated(i) || p->captain ||
            !(bc_ban_listed(p->addr.ip) || (p->said_ip && bc_ban_listed(p->said_ip))))
            continue;
        char shown[sizeof(p->name)];
        shown_name(p, shown, sizeof(shown));
        say(to, "thrown out: %s", shown);
        bc_throw_out(i);
        out++;
    }
    return out;
}

static bool cmd_ban(const to_t *to, char *args)
{
    char address[20];
    if (!dotted(args, address, sizeof(address))) {
        const int seat = seat_named(to, args);
        if (!seat) return false;
        if (g_peers.peers[seat].captain) {
            say(to, "%s is a captain of the server's own: kick it instead", args);
            return false;
        }
        struct in_addr in;
        memcpy(&in, &g_peers.peers[seat].addr.ip, sizeof(in));
        snprintf(address, sizeof(address), "%s", inet_ntoa(in));
    }
    if (!ban_line_add(address)) {
        say(to, "cannot write the ban list %s", g_banlist_path);
        return false;
    }
    if (!bc_ban_refresh(g_banlist_path, false)) {
        say(to, "%s is written to %s, but the list cannot be read: not in force yet",
            address, g_banlist_path);
        return false;
    }
    say(to, "banned %s", address);
    throw_out_listed(to);
    return true;
}

static bool cmd_unban(const to_t *to, char *args)
{
    char address[20];
    if (!dotted(args, address, sizeof(address))) {
        say(to, "unban wants an address like 192.0.2.7, as in %s", g_banlist_path);
        return false;
    }
    const int gone = ban_line_remove(address);
    if (gone <= 0) {
        say(to, gone ? "cannot rewrite the ban list %s" : "not a line of the ban list %s",
            g_banlist_path);
        return false;
    }
    if (!bc_ban_refresh(g_banlist_path, false)) {
        say(to, "%s is taken out of %s, but the list cannot be read: not in force yet",
            address, g_banlist_path);
        return false;
    }
    say(to, "unbanned %s", address);
    return true;
}

static bool cmd_end(const to_t *to, char *args)
{
    (void)args;
    if (g_game_ended) {
        say(to, "the round has ended already");
        return false;
    }
    bc_end_round(BC_END_REASON_OVER, "the owner");
    say(to, "round ended");
    return true;
}

static bool cmd_restart(const to_t *to, char *args)
{
    (void)args;
    if (bc_restart_round("the owner"))
        say(to, "the new round waits: a ship is in warp. It starts when nobody is; "
                "after 90 s whoever warps on when asked not to is removed");
    else
        say(to, "new round");
    return true;
}

static bool cmd_shutdown(const to_t *to, char *args)
{
    if (strcmp(args, "cancel") == 0) {
        if (!g_down.on) {
            say(to, "no shutdown was announced");
            return false;
        }
        g_down.on = false;
        announce("the shutdown is called off");
        say(to, "called off");
        return true;
    }
    char *end;
    const long seconds = strtol(args, &end, 10);
    if (end == args || (*end && *end != ' ') || seconds < 0 || seconds > SHUTDOWN_MAX) {
        say(to, "shutdown wants the seconds until then, 0 to %d, or cancel", SHUTDOWN_MAX);
        return false;
    }
    while (*end == ' ') end++;
    g_down.on = true;
    g_down.at = bc_ms_now() + (u32)seconds * 1000u;
    snprintf(g_down.why, sizeof(g_down.why), "%s", end);
    say(to, "shutting down in %ld s", seconds);
    if (seconds) announce_left((int)seconds);
    return true;
}

static bool cmd_captains(const to_t *to, char *args)
{
    if (!*args) {
        say(to, "captains %d", bc_captains_seats());
        return true;
    }
    const int people = g_max_players > 1 ? g_max_players - 1 : 1;
    const int most = BC_CLIENT_SEATS - people;
    char *end;
    const long n = strtol(args, &end, 10);
    if (end == args || *end || n < 0 || n > most) {
        say(to, "captains wants a number from 0 to %d: the game holds %d, %d are for players",
            most > 0 ? most : 0, BC_CLIENT_SEATS, people);
        return false;
    }
    const bool started = bc_captains_change((int)n);
    for (int i = 1; i < BC_MAX_PLAYERS; i++)        /* those of before leave */
        if (g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].captain)
            bc_handle_peer_disconnect(i, false);
    if (!started) {
        say(to, "the captains cannot be started");
        return false;
    }
    say(to, "captains %ld", n);
    return true;
}

static bool cmd_password(const to_t *to, char *args)
{
    static char password[64];
    if (!*args) {
        say(to, g_password[0] ? "a password is set" : "no password");
        return true;
    }
    const bool none = strcmp(args, "none") == 0;
    size_t n = 0;
    while (args[n] >= 0x20 && args[n] <= 0x7e) n++;
    if (args[n] || n >= sizeof(password)) {
        say(to, "a password is at most 63 plain characters");
        return false;
    }
    snprintf(password, sizeof(password), "%s", none ? "" : args);
    g_password = password;                  /* asked of who comes from now on */
    g_info.password = !none;                /* and the browser says so */
    say(to, none ? "password taken off" : "password set");
    return true;
}

void bc_admin_logged(const char *line, char *out, size_t cap)
{
    const char *at = line;
    while (*at == ' ') at++;
    /* Anything after the word: a tab, taken out of the log, leaves no space there. */
    const bool secret = strncmp(at, "password", 8) == 0 && at[8] != '\0';
    snprintf(out, cap, "%s", secret ? "password ..." : line);
}

static const struct {
    const char *name, *args;
    bool (*run)(const to_t *, char *);
} COMMANDS[] = {
    { "status",  "",               cmd_status },
    { "players", "",               cmd_players },
    { "say",     " TEXT",          cmd_say },
    { "tell",    " NAME TEXT",     cmd_tell },
    { "kick",    " NAME",          cmd_kick },
    { "ban",     " NAME|ADDRESS",  cmd_ban },
    { "unban",   " ADDRESS",       cmd_unban },
    { "end",     "",               cmd_end },
    { "restart", "",               cmd_restart },
    { "shutdown", " SECONDS [TEXT] | cancel", cmd_shutdown },
    { "password", " [TEXT|none]",  cmd_password },
    { "captains", " [NUMBER]",     cmd_captains },
};
#define COMMAND_COUNT (sizeof(COMMANDS) / sizeof(COMMANDS[0]))

bool bc_admin_do(const char *line, bc_admin_out_fn out, void *ctx)
{
    const to_t to = { out, ctx };
    char words[WIDTH];
    while (*line == ' ') line++;
    if (strlen(line) >= sizeof(words)) {    /* cut short it could mean something else */
        say(&to, "command too long");
        return false;
    }
    snprintf(words, sizeof(words), "%s", line);
    size_t n = strlen(words);
    while (n && (words[n - 1] == ' ' || words[n - 1] == '\r')) words[--n] = '\0';
    if (!n) return true;
    const size_t verb = strcspn(words, " ");
    char *args = words + verb;
    while (*args == ' ') args++;
    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (verb != strlen(COMMANDS[i].name) || memcmp(words, COMMANDS[i].name, verb) != 0)
            continue;
        bool done = false;
        if ((COMMANDS[i].args[0] && COMMANDS[i].args[1] == '[') ||
            !COMMANDS[i].args[0] == !*args) {
            /* Before it runs, which may take the words apart. A password is never told;
             * the rest may name players, so it is hashed unless personal. */
            const bool secret = COMMANDS[i].run == cmd_password;
            char said[WIDTH];
            snprintf(said, sizeof(said), "%s", secret ? "" : args);
            done = COMMANDS[i].run(&to, args);
            TEL("admin.command", -1, TEL_S("verb", COMMANDS[i].name), TEL_N("done", done),
                TEL_WHO("args", said));
        } else {
            say(&to, "usage: %s%s", COMMANDS[i].name, COMMANDS[i].args);
            TEL("admin.command", -1, TEL_S("verb", COMMANDS[i].name), TEL_N("done", 0));
        }
        return done;
    }
    TEL("admin.command", -1, TEL_S("verb", "?"), TEL_N("done", 0));
    say(&to, "commands: status players say tell kick ban unban end restart shutdown password captains");
    return verb == 4 && memcmp(words, "help", 4) == 0;
}
