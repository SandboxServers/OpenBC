#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <math.h>

#include "openbc/client_fix.h"
#include "openbc/server_state.h"
#include "server_captains.h"
#include "openbc/access.h"
#include "openbc/server_send.h"
#include "openbc/server_handshake.h"
#include "openbc/shot_record.h"
#include "openbc/server_door.h"
#include "openbc/handshake.h"   /* BC_BOOT_TIMED_OUT */
#include "openbc/server_dispatch.h"
#include "openbc/server_dock.h"
#include "openbc/server_mode.h"
#include "server_script_mission.h"
#include "server_ships.h"
#include "server_rotation.h"
#include "server_admin.h"
#include "server_console.h"
#include "server_rcon.h"
#include "server_lab.h"
#include "openbc/tick.h"
#include "openbc/server_stats.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/gamespy.h"
#include "openbc/manifest.h"
#include "openbc/server_scripts.h"
#include "openbc/reliable.h"
#include "openbc/master.h"
#include "build_export.h"
#include "build_id.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"
#include "openbc/combat.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/game_builders.h"
#include "openbc/buffer.h"
#include "openbc/config.h"
#include "openbc/log.h"
#include "openbc/writer.h"
#include "openbc/track.h"
#include "server_track.h"
#include "server_updates.h"
#include "openbc/module_loader.h"
#include "openbc/nearest.h"
#include "openbc/event_bus.h"
#include "server_tel.h"

#ifdef _WIN32
#  include <windows.h>  /* For Sleep(), GetTickCount() */
#  include <mmsystem.h> /* For timeBeginPeriod() */
#else
#  include <unistd.h>   /* For usleep() */
#  include <time.h>     /* For time(), localtime() */
#  include <dirent.h>   /* For opendir(), readdir() */
#  include <sys/stat.h> /* For stat(), S_ISDIR() */
#endif

/* The loop's only waits. A test names its own, to step the loop on a clock of its own. */
#ifdef BC_LOOP_WAIT
void BC_LOOP_WAIT(void);
#endif
static void loop_wait(void)
{
#ifdef BC_LOOP_WAIT
    BC_LOOP_WAIT();
#elif defined(_WIN32)
    Sleep(1);
#else
    usleep(1000);
#endif
}

/* --- Module loader --- */

static obc_module_loader_t g_module_loader;

/* --- Signal handler --- */

/* How long to wait for the players' goodbyes. A second Ctrl+C ends it at once, and
 * Windows gives a closing window 5 seconds. */
#define CLOSING_WINDOW_LIMIT_MS 4000
/* Of the 5 s a closing window gives, what goodbyes and writers may take together. */
#define CLOSING_DRAIN_MS 4700u
static volatile u32 g_leave_limit_ms = BC_LEAVE_LIMIT_MS;

#ifdef _WIN32
static BOOL WINAPI console_handler(DWORD type)
{
    switch (type) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
        /* Console stays open -- main thread will run cleanup normally */
        if (!g_running) g_leave_limit_ms = 0;
        g_running = false;
        return TRUE;
    case CTRL_CLOSE_EVENT:
    case CTRL_LOGOFF_EVENT:
    case CTRL_SHUTDOWN_EVENT:
        /* Console is closing -- Windows will force-kill us after handler returns.
         * Signal main thread to stop, then wait for it to finish cleanup so
         * sockets are closed and the process exits cleanly. */
        g_leave_limit_ms = CLOSING_WINDOW_LIMIT_MS;
        g_running = false;
        WaitForSingleObject(g_shutdown_done, 5000);
        return TRUE;
    default:
        return FALSE;
    }
}
#else
static void posix_signal_handler(int sig)
{
    /* A closing terminal may hang up more than once: only Ctrl+C or a kill, asked a
     * second time, leaves the players untold. */
    if (!g_running && sig != SIGHUP) g_leave_limit_ms = 0;
    g_running = false;
}
#endif

/* --- Main --- */

/* The commit and its date this was built from. */
static const char *build_name(void)
{
    static const char ours[] = OBC_BUILD_ID, packed[] = OBC_BUILD_EXPORT;
    if (ours[0]) return ours;
    return packed[0] != '$' ? packed : "from an unknown commit";
}

#define SERVER_VERSION "0.1.0"

/* Without what it needs, the server must not stand in any list: it does not start. */
static void report_missing(bool list, bool data)
{
    char here[512] = ".";
#ifdef _WIN32
    GetCurrentDirectoryA(sizeof(here), here);
#else
    if (!getcwd(here, sizeof(here))) snprintf(here, sizeof(here), ".");
#endif
    fprintf(stderr, "openbc-server: not starting.\n");
    if (data)
        fprintf(stderr, "  No ship data: looked for data/<version>/manifest.json in %s\n"
                "  (or give --data <path>)\n", here);
    if (list)
        fprintf(stderr, "  No file list: looked for manifests/*.json in %s\n"
                "  (or give --manifest <path>; --no-checksum runs without file checks)\n",
                here);
    fprintf(stderr, "  Start the server from the folder it was unpacked into.\n");
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [options]\n"
        "Options:\n"
        "  --config <path>    Config file path (default: server.toml)\n"
        "  -p <port>          Listen port (default: 22101)\n"
        "  --bind <address>   Listen on this address of the PC only (default: all of them)\n"
        "  -n <name>          Server name (default: \"OpenBC Server\")\n"
        "  --password <text>  Ask players for this password (default: none).\n"
        "                     --password=<text> takes one that looks like an option\n"
        "  --banlist <path>   Addresses or host names that may not join, one to a line,\n"
        "                     255 for any value of a part (default: banlist.txt)\n"
        "  -m <mode>          Game mode (default: \"Multiplayer.Episode.Mission1.Mission1\")\n"
        "  --system <n>       Star system index 1-9, or as a mod counts them (default: 1)\n"
        "  --max <n>          Seats, one of them the server's own (default: 9, at most\n"
        "                     17). With 1 there is still room for one player. Past 9\n"
        "                     is more than the original's menu offers\n",
        prog);
    fprintf(stderr,
        "  --captains <n>     Computer captains beside the players, run by the server\n"
        "                     (openbc-bot next to it). They take no player's seat;\n"
        "                     players and captains together are at most 16\n"
        "  --captain-seed <n> Seed of the captains' ways (default: from the clock)\n"
        "  --time-limit <n>   Time limit in minutes (default: none)\n"
        "  --tick-report       Say once a minute how long the ticks took\n"
        "  --maps <n,n,...>   A new map each round, from this list (default: always the same)\n"
        "  --maps-shuffled    Take them in shuffled order, each once before any again\n"
        "  --all-maps         All nine maps at once, for players to warp between. They\n"
        "                     start on the one of --system. Needs --data, not with --maps\n"
        "  --no-all-maps      Only the one map (default)\n"
        "  --all-systems      --all-maps and the single-player systems, for the players who\n"
        "                     take our file. Needs --torpedo-fix, which sends it\n"
        "  --stations         With --all-systems: Starbase 12 and Vesuvi, their stations\n"
        "                     the server's ships\n"
        "  --restart-after <sec>  Time from a round to the next (default: 30, 0 = never)\n"
        "  --frag-limit <n>   Points that end the round, in ten thousands (default: none)\n"
        "  --chat-limit <n>   Chat lines a second per player, like the weapon-fire limit\n"
        "                     (default: 8, 0 = off)\n"
        "  --score-limit      Count points for --frag-limit, as stock does (default)\n"
        "  --kill-limit       Count kills for --frag-limit instead\n"
        "  --collision        Enable collision damage (default)\n"
        "  --no-collision     Disable collision damage\n"
        "  --friendly-fire    No effect: in the original teammates can always be hurt\n"
        "  --no-friendly-fire No effect\n"
        "  --named-shots-after <n>  Send stock clients others' shots as named objects,\n"
        "                     which make no launch sound, so that a long battle\n"
        "                     crashes them much later (default: never; 2000 with\n"
        "                     --torpedo-fix, for players without the fix only;\n"
        "                     'off' for none). From the\n"
        "                     start a salvo of pulse bolts is heard as one, quieter.\n"
        "                     Once a game has had n shots that used up its count, only\n"
        "                     shots aimed at it or fired within 60 units are heard, and\n"
        "                     its player is told so, once.\n"
        "                     These and its own still use it up. A game that comes back\n"
        "                     has its count; one that was restarted starts again\n"
        "  --shot-record <dir>  A folder that several servers share, so that a game's\n"
        "                     count goes with it from one to the next. Local disk\n"
        "                     only, never a network folder; addresses are in it only\n"
        "                     as a keyed hash\n"
        "  --shot-record-key-file <path>  The key for that hash, 16 to 256 bytes, the\n"
        "                     same for every server. Without it a key is kept in the\n"
        "                     folder, where whoever can read the records can read it\n");
    fprintf(stderr,
        "  --no-fresh-music   Do not have stock clients start their combat music afresh\n"
        "                     at each new ship. As the original, and a player who keeps\n"
        "                     a ship while a dozen others come freezes\n"
        "  --fresh-music      Do so (default)\n"
        "  --torpedo-fix      Offer stock clients our own script against the crash\n"
        "                     in long games. Their game asks them first\n"
        "  --no-torpedo-fix   Do not (default)\n"
        "  --clock-fix        Offer it with the part against the round clock that\n"
        "                     runs ever faster, too. One question for both\n"
        "  --no-clock-fix     Do not (default)\n"
        "  --no-warp-beam-guard  Beams on warping ships, as the original\n"
        "  --keep-wrecks      Leave a wreck on the others' screens even where it keeps\n"
        "                     them from seeing its player's or seat's next ship\n"
        "                     right, and start a newcomer while the seat's wreck\n"
        "                     burns, which can crash a stock client looking on\n"
        "  --mend-first-switch  Tell a new ship's owner the state of its systems once, so\n"
        "                     that its first switch of shields or tractor beam\n"
        "                     is not kept from the others (a defect of the original)\n"
        "  --no-checksum      Take clients whatever their files\n"
        "  --data <path>      Ship data registry versioned directory\n"
        "                     (e.g. data/vanilla-1.1/)\n"
        "  --manifest <path>  Hash manifest JSON (e.g. manifests/vanilla-1.1.json)\n"
        "  --scripts <path>   Folder of a modded game: what its weapons' own scripts do to\n"
        "                     a ship counts, its shields and its systems, and a mission\n"
        "                     with rules of its own has them\n"
        "  --allow-unknown-scripts  Also those not in manifests/known-scripts.txt\n"
        "  --story-try        For testing a campaign mission: goes on where its plot needs\n"
        "                     something the server does not have\n"
        "  --master <h:p>     Master server address (repeatable; replaces defaults)\n"
        "  --log-flood-cap    Cap how fast any one log line may repeat, so a client cannot\n"
        "                     flood the log (off by default; for public servers)\n"
        "  --no-master        Disable all master server heartbeating\n"
        "  --no-lan           Leave the LAN query port 6500 alone. Searches on the game port\n"
        "                     are still answered, so the home network may still find it\n"
        "  --lan-port <port>  Answer LAN queries on this port, not 6500 (for tests)\n"
        "  --console          Take commands typed here: players, kick NAME, say TEXT...\n"
        "  --rcon <port>      The same commands over TCP, from tools/rcon.py; needs a\n"
        "                     secret of 16 bytes or more, from --rcon-secret-file or the\n"
        "                     environment variable OPENBC_RCON_SECRET\n"
        "  --rcon-secret-file <path>\n"
        "  --rcon-bind <ip>   Where --rcon listens (default 127.0.0.1: reach it by ssh)\n"
        "  --rcon-allow-public  Listen elsewhere than 127.0.0.1, without encryption\n"
        "  --lab-orders <path>  For tests: set ships' health and end rounds as the file says\n"
        "                     (needs --no-master)\n"
        "  --log-level <lvl>  Log verbosity: quiet|error|warn|info|debug|trace (default: info)\n"
        "  --log-file <path>  Write log to this file (default: openbc-YYYYMMDD-HHMMSS.log)\n"
        "  --no-log-file      Disable disk logging entirely\n"
        "  --track <path>     Record every ship's position and health (see tools/compare_tracks.py)\n"
        "  --record <path>    Write down what players send, for openbc-replay\n"
        "  --telemetry <to>   Tell everything the server does to file:<path> or\n"
        "                     http://<host>:<port> of a ClickHouse (default: off).\n"
        "                     Password: OPENBC_TELEMETRY_PASSWORD or server.toml\n"
        "  --telemetry-user <name>    Whom to tell it as\n");
    fprintf(stderr,
        "  --telemetry-run, --telemetry-machine <text>   This session and this machine\n"
        "  --telemetry-scene, --telemetry-build <text>   What is flown, and which build\n"
        "  --telemetry-personal  Tell names, addresses and message bytes as they are\n"
        "  --telemetry-tag K=V   Said once about this process: campaign, pair, ...\n"
        "  -q                 Shorthand for --log-level quiet\n"
        "  -v                 Shorthand for --log-level debug\n"
        "  -vv                Shorthand for --log-level trace\n"
        "  --version          Say which build this is\n"
        "  -h, --help         Show this help\n");
}

/* Every option, and whether a value follows it. A word that is not one of these, or one
 * without its value, ends the server: a mistyped --no-master must not be passed over. */
static const struct { const char *name; bool value; } OPTIONS[] = {
    { "-p", true },
    { "--bind", true },
    { "-n", true },
    { "-m", true },
    { "--password", true },
    { "--console", false },
    { "--rcon", true },
    { "--rcon-secret-file", true },
    { "--rcon-bind", true },
    { "--rcon-allow-public", false },
    { "--banlist", true },
    { "--max", true },
    { "--captains", true },
    { "--captain-seed", true },
    { "--system", true },
    { "--time-limit", true },
    { "--tick-report", false },
    { "--telemetry", true },
    { "--telemetry-user", true },
    { "--telemetry-run", true },
    { "--telemetry-machine", true },
    { "--telemetry-scene", true },
    { "--telemetry-build", true },
    { "--telemetry-tag", true },
    { "--telemetry-personal", false },
    { "--restart-after", true },
    { "--maps", true },
    { "--maps-shuffled", false },
    { "--all-maps", false },
    { "--all-systems", false },
    { "--stations", false },
    { "--no-all-maps", false },
    { "--frag-limit", true },
    { "--chat-limit", true },
    { "--score-limit", false },
    { "--kill-limit", false },
    { "--data", true },
    { "--manifest", true },
    { "--scripts", true },
    { "--allow-unknown-scripts", false },
    { "--story-try", false },
    { "--collision", false },
    { "--no-collision", false },
    { "--keep-wrecks", false },
    { "--mend-first-switch", false },
    { "--no-warp-beam-guard", false },
    { "--fresh-music", false },
    { "--no-fresh-music", false },
    { "--clock-fix", false },
    { "--no-clock-fix", false },
    { "--torpedo-fix", false },
    { "--no-torpedo-fix", false },
    { "--friendly-fire", false },
    { "--named-shots-after", true },
    { "--shot-record", true },
    { "--shot-record-key-file", true },
    { "--no-checksum", false },
    { "--log-flood-cap", false },
    { "--no-friendly-fire", false },
    { "--master", true },
    { "--no-master", false },
    { "--no-lan", false },
    { "--lan-port", true },
    { "--lab-orders", true },
    { "--log-level", true },
    { "--log-file", true },
    { "--track", true },
    { "--record", true },
    { "--no-log-file", false },
    { "-q", false },
    { "-vv", false },
    { "-v", false },
    { "--config", true },
    { "-h", false },
    { "--help", false },
    { "--version", false },
};
#define OPTION_COUNT (sizeof(OPTIONS) / sizeof(OPTIONS[0]))

/* Refused: a word that is no option, one without its value, or one with an option where
 * its value belongs, a misspelt one ("--password --no-mastre") included; and one given
 * twice with two values (--master may), where one of them would be lost unsaid. */
static bool options_known(int argc, char **argv)
{
    const char *names[OPTION_COUNT], *had[OPTION_COUNT] = { 0 };
    for (size_t o = 0; o < OPTION_COUNT; o++) names[o] = OPTIONS[o].name;
    for (int i = 1; i < argc; i++) {
        const bool joined = strncmp(argv[i], "--password=", 11) == 0;
        const char *word_here = joined ? "--password" : argv[i];
        size_t o = 0;
        while (o < OPTION_COUNT && strcmp(word_here, names[o]) != 0) o++;
        if (o == OPTION_COUNT) {
            /* Not what follows a '=': that may be a password with its option mistyped. */
            char word[64];
            snprintf(word, sizeof(word), "%.*s", (int)strcspn(argv[i], "="), argv[i]);
            const char *meant = bc_nearest(word, names, OPTION_COUNT);
            fprintf(stderr, "openbc-server: unknown option %s%s%s%s (see --help)\n",
                    word, meant ? ", did you mean " : "", meant ? meant : "",
                    meant ? "?" : "");
            return false;
        }
        if (!OPTIONS[o].value) continue;
        bool there = i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0;
        for (size_t n = 0; there && n < OPTION_COUNT; n++)
            there = strcmp(argv[i + 1], names[n]) != 0;
        if (joined) there = true;
        if (!there) {
            fprintf(stderr, "openbc-server: %s wants a value (see --help)%s\n", argv[i],
                    strcmp(argv[i], "--password") != 0 ? "" :
                    "; --password=TEXT takes one that looks like an option");
            return false;
        }
        const char *value = joined ? argv[i] + 11 : argv[++i];
        /* These two add up: each one given counts. */
        const bool adds = strcmp(names[o], "--master") == 0 ||
                          strcmp(names[o], "--telemetry-tag") == 0;
        if (had[o] && strcmp(had[o], value) != 0 && !adds) {
            fprintf(stderr, "openbc-server: %s is given twice, with two values\n", names[o]);
            return false;
        }
        had[o] = value;
    }
    return true;
}

/* The number after an option, when it is one from least to most with nothing after it.
 * The original offers no free number for any of these settings, so there is nothing to
 * round a wrong one to: it is refused. Too big for a long saturates, and is out of range. */
static bool number_arg(const char *option, const char *text, long least, long most,
                       long *out)
{
    char *end;
    const long n = strtol(text, &end, 10);
    if (end == text || *end != '\0' || n < least || n > most) {
        fprintf(stderr, "%s wants a number from %ld to %ld, not %s\n",
                option, least, most, text);
        return false;
    }
    *out = n;
    return true;
}

/* A round's limit: -1 for none, else what fits the byte the clients are told it in,
 * where 255 means none. */
static bool limit_arg(const char *option, const char *text, int *out)
{
    char *end;
    const long n = strtol(text, &end, 10);
    if (end == text || *end != '\0' || (n != -1 && (n < 1 || n > OBC_ROUND_LIMIT_MAX))) {
        fprintf(stderr, "%s wants 1 to 254, or -1 for none, not %s\n", option, text);
        return false;
    }
    *out = (int)n;
    return true;
}

static bc_log_level_t parse_log_level(const char *str)
{
    if (strcmp(str, "quiet") == 0) return LOG_QUIET;
    if (strcmp(str, "error") == 0) return LOG_ERROR;
    if (strcmp(str, "warn")  == 0) return LOG_WARN;
    if (strcmp(str, "info")  == 0) return LOG_INFO;
    if (strcmp(str, "debug") == 0) return LOG_DEBUG;
    if (strcmp(str, "trace") == 0) return LOG_TRACE;
    fprintf(stderr, "Unknown log level: %s (using info)\n", str);
    return LOG_INFO;
}

/* Anyone connected, joining included (slot 0 is the server itself), but not those who
 * only wait for the next round: it need not wait for them. */
static int players_present(void)
{
    int n = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state > PEER_WAITING) n++;
    return n;
}


/* Precedence: command line, then environment, then server.toml. */
static const char *told_as(const char *arg, const char *env, const char *file)
{
    if (arg) return arg;
    const char *v = env ? getenv(env) : NULL;
    return v && v[0] ? v : file;
}

/* For the tick report: how long each tick of the last minute took (some 1800). */
#define TICKS_KEPT 4096
static u32 tick_took[TICKS_KEPT];

static int by_size(const void *a, const void *b)
{
    u32 x = *(const u32 *)a, y = *(const u32 *)b;
    return (x > y) - (x < y);
}

static void stop_telemetry(void)
{
    bc_tel_stop(1000);
}

/* Beside the tick report: what the server holds, so that a long run shows whether
 * any of it only ever grows. */
static void report_held(void)
{
    int slots = 0, ships = 0, waiting = 0, waiting_bytes = 0, most = 0;
    for (int i = 0; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->state == PEER_EMPTY) continue;
        slots++;
        if (p->has_ship) ships++;
        int here = p->reliable_out.count + p->system_out.count;
        waiting += here;
        waiting_bytes += p->reliable_out.bytes + p->system_out.bytes;
        if (here > most) most = here;
    }
    LOG_INFO("tick", "Held: %d slots in use, %d ships, %d messages waiting for an ACK "
             "(%d bytes, most for one %d), %d torpedoes flying",
             slots, ships, waiting, waiting_bytes, most, g_torpedoes.count);
}

int main(int argc, char **argv)
{
    bc_console_hold_streams();
    /* Defaults */
    u16 port = BC_DEFAULT_PORT;
    const char *name = "OpenBC Server";
    const char *map = "Multiplayer.Episode.Mission1.Mission1";
    int max_players = BC_DEFAULT_SEATS;
    int captains = 0;
    bool system_given = false;          /* by the command line or the settings file */
    u32 captain_seed = 0;
    const char *manifest_path = NULL;
    const char *scripts_path = NULL;
    const char *maps_list = NULL;
    bool maps_shuffled = false;
    const char *data_path = NULL;
    const char *user_masters[BC_MAX_MASTERS];
    int user_master_count = 0;
    bool cli_master_seen = false;
    bool no_master = false;
    bool no_lan = false;
    u16 lan_port = BC_GAMESPY_QUERY_PORT;
    const char *lab_orders = NULL;
    bool console = false;
    int rcon_port = 0;
    const char *rcon_secret_file = NULL, *rcon_bind = NULL;
    bool rcon_allow_public = false;
    u32 bind_ip = 0;                    /* every address */
    bc_log_level_t log_level = LOG_INFO;
    const char *log_file_path = NULL;
    bool no_log_file = false;
    const char *track_path = NULL;
    const char *record_path = NULL;
    bool banlist_asked_for = false;
    bool tick_report = false;
    const char *tel_to = NULL, *tel_user = NULL, *tel_run = NULL, *tel_machine = NULL;
    const char *tel_scene = NULL, *tel_build = NULL;
    bool tel_personal = false;
    char tel_tags[400] = "";

    if (!options_known(argc, argv)) return 1;

    /* Asked before any file is read: a broken server.toml must not be in the way. */
    for (int i = 1; i < argc; i++) {
        size_t o = 0;
        while (o < OPTION_COUNT && strcmp(argv[i], OPTIONS[o].name) != 0) o++;
        if (o < OPTION_COUNT && OPTIONS[o].value) { i++; continue; }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "--version") == 0) {
            printf("OpenBC Server " SERVER_VERSION " (%s)\n", build_name());
            return 0;
        }
    }

    /* Pre-scan for --config (must resolve before obc_config_load). */
    const char *config_path = "server.toml";
    bool config_asked_for = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config_path = argv[i + 1];
            config_asked_for = true;
            break;
        }
    }

    /* Load config file (optional).
     * Layering: hardcoded defaults → config file → CLI args.
     * Without --config a missing server.toml is fine; CLI always wins. */
    obc_config_defaults(&g_server_cfg);
    bool config_read = obc_config_load(config_path, &g_server_cfg);
    if (config_asked_for && !config_read && !g_server_cfg.refused) {
        fprintf(stderr, "openbc-server: there is no file %s\n", config_path);
        return 1;
    }
    if (g_server_cfg.refused) {
        fprintf(stderr, "openbc-server: not starting with %s as it is\n", config_path);
        return 1;
    }

    /* Apply TOML values (CLI args parsed below will override these). */
    port        = (u16)g_server_cfg.port;
    max_players = g_server_cfg.max_players;
    captains    = g_server_cfg.captains;
    name        = g_server_cfg.name;
    g_password  = g_server_cfg.password;
    map         = g_server_cfg.map;

    g_system_index = g_server_cfg.system;
    system_given = g_server_cfg.system_set;

    g_time_limit  = g_server_cfg.time_limit;
    g_restart_after = g_server_cfg.restart_after;
    g_frag_limit  = g_server_cfg.frag_limit;
    g_chat_limit  = g_server_cfg.chat_limit;
    g_collision_dmg  = g_server_cfg.collision_damage;
    g_friendly_fire  = g_server_cfg.friendly_fire;
    g_clear_wrecks   = g_server_cfg.clear_wrecks;
    g_mend_first_switch = g_server_cfg.mend_first_switch;
    g_warp_beam_guard = g_server_cfg.warp_beam_guard;
    g_fresh_music    = g_server_cfg.fresh_music;
    g_all_maps       = g_server_cfg.all_maps;
    g_all_systems    = g_server_cfg.all_systems;
    g_stations       = g_server_cfg.stations;
    g_torpedo_fix    = g_server_cfg.torpedo_fix;
    const char *shot_record = g_server_cfg.shot_record;
    const char *shot_record_key = g_server_cfg.shot_record_key_file;
    g_clock_fix      = g_server_cfg.clock_fix;

    if (g_server_cfg.manifest_path[0])
        manifest_path = g_server_cfg.manifest_path;
    if (g_server_cfg.scripts[0])
        scripts_path = g_server_cfg.scripts;
    bool unknown_scripts = g_server_cfg.allow_unknown_scripts;
    if (g_server_cfg.registry[0])
        data_path = g_server_cfg.registry;

    for (int ci = 0; ci < g_server_cfg.master_count &&
                     user_master_count < BC_MAX_MASTERS; ci++) {
        user_masters[user_master_count++] = g_server_cfg.masters[ci];
    }

    if (g_server_cfg.log_level[0])
        log_level = parse_log_level(g_server_cfg.log_level);
    if (g_server_cfg.log_file[0])
        log_file_path = g_server_cfg.log_file;

    /* [gamespy] in server.toml does what --no-master and --no-lan do. */
    const bool file_no_gamespy = !g_server_cfg.gamespy_enabled;
    const bool file_no_lan = file_no_gamespy || !g_server_cfg.lan_discovery;
    bool cli_lan_port_seen = false;

    /* Parse args */
    bool score_limit_asked = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("-p", argv[++i], 1, OBC_PORT_MAX, &n)) return 1;
            port = (u16)n;
        } else if (strcmp(argv[i], "--bind") == 0 && i + 1 < argc) {
            unsigned a, b, c, d;
            char more;
            if (sscanf(argv[++i], "%3u.%3u.%3u.%3u%c", &a, &b, &c, &d, &more) != 4 ||
                a > 255 || b > 255 || c > 255 || d > 255) {
                fprintf(stderr, "--bind wants an address like 127.0.0.1, not %s\n", argv[i]);
                return 1;
            }
            u8 bytes[4] = { (u8)a, (u8)b, (u8)c, (u8)d };
            memcpy(&bind_ip, bytes, sizeof(bind_ip));
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            name = argv[++i];
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            map = argv[++i];
        } else if (strcmp(argv[i], "--password") == 0 && i + 1 < argc) {
            g_password = argv[++i];
        } else if (strncmp(argv[i], "--password=", 11) == 0) {
            g_password = argv[i] + 11;
        } else if (strcmp(argv[i], "--console") == 0) {
            console = true;
        } else if (strcmp(argv[i], "--rcon") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--rcon", argv[++i], 1, OBC_PORT_MAX, &n)) return 1;
            rcon_port = (int)n;
        } else if (strcmp(argv[i], "--rcon-secret-file") == 0 && i + 1 < argc) {
            rcon_secret_file = argv[++i];
        } else if (strcmp(argv[i], "--rcon-bind") == 0 && i + 1 < argc) {
            rcon_bind = argv[++i];
        } else if (strcmp(argv[i], "--rcon-allow-public") == 0) {
            rcon_allow_public = true;
        } else if (strcmp(argv[i], "--banlist") == 0 && i + 1 < argc) {
            g_banlist_path = argv[++i];
            banlist_asked_for = true;
        } else if (strcmp(argv[i], "--max") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--max", argv[++i], 1, OBC_SEATS_MAX, &n)) return 1;
            max_players = (int)n;
        } else if (strcmp(argv[i], "--captains") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--captains", argv[++i], 0, OBC_SEATS_MAX - 1, &n)) return 1;
            captains = (int)n;
        } else if (strcmp(argv[i], "--captain-seed") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--captain-seed", argv[++i], 0, 2147483647L, &n)) return 1;
            captain_seed = (u32)n;
        } else if (strcmp(argv[i], "--system") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--system", argv[++i], 1, OBC_SYSTEM_MAX, &n)) return 1;
            g_system_index = (int)n;
            system_given = true;
        } else if (strcmp(argv[i], "--time-limit") == 0 && i + 1 < argc) {
            if (!limit_arg("--time-limit", argv[++i], &g_time_limit)) return 1;
        } else if (strcmp(argv[i], "--tick-report") == 0) {
            tick_report = true;
        } else if (strcmp(argv[i], "--telemetry") == 0 && i + 1 < argc) {
            tel_to = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-user") == 0 && i + 1 < argc) {
            tel_user = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-run") == 0 && i + 1 < argc) {
            tel_run = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-machine") == 0 && i + 1 < argc) {
            tel_machine = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-scene") == 0 && i + 1 < argc) {
            tel_scene = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-build") == 0 && i + 1 < argc) {
            tel_build = argv[++i];
        } else if (strcmp(argv[i], "--telemetry-tag") == 0 && i + 1 < argc) {
            bc_tel_add_tag(tel_tags, sizeof(tel_tags), argv[++i]);
        } else if (strcmp(argv[i], "--telemetry-personal") == 0) {
            tel_personal = true;
        } else if (strcmp(argv[i], "--restart-after") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--restart-after", argv[++i], 0, OBC_RESTART_MAX, &n)) return 1;
            g_restart_after = (int)n;
        } else if (strcmp(argv[i], "--maps") == 0 && i + 1 < argc) {
            maps_list = argv[++i];
        } else if (strcmp(argv[i], "--maps-shuffled") == 0) {
            maps_shuffled = true;
        } else if (strcmp(argv[i], "--all-systems") == 0) {
            g_all_systems = true;
        } else if (strcmp(argv[i], "--stations") == 0) {
            g_stations = true;
        } else if (strcmp(argv[i], "--all-maps") == 0) {
            g_all_maps = true;
        } else if (strcmp(argv[i], "--no-all-maps") == 0) {
            g_all_maps = false;
        } else if (strcmp(argv[i], "--frag-limit") == 0 && i + 1 < argc) {
            if (!limit_arg("--frag-limit", argv[++i], &g_frag_limit)) return 1;
        } else if (strcmp(argv[i], "--chat-limit") == 0 && i + 1 < argc) {
            char *end;
            const long n = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || n < 0 || n > OBC_ROUND_LIMIT_MAX) {
                fprintf(stderr, "--chat-limit wants 0 to %d (0 = off), not %s\n",
                        OBC_ROUND_LIMIT_MAX, argv[i]);
                return 1;
            }
            g_chat_limit = (int)n;
        } else if (strcmp(argv[i], "--score-limit") == 0) {
            g_use_score_limit = true;
            score_limit_asked = true;
        } else if (strcmp(argv[i], "--kill-limit") == 0) {
            g_use_score_limit = false;
        } else if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            data_path = argv[++i];
        } else if (strcmp(argv[i], "--manifest") == 0 && i + 1 < argc) {
            manifest_path = argv[++i];
        } else if (strcmp(argv[i], "--scripts") == 0 && i + 1 < argc) {
            scripts_path = argv[++i];
        } else if (strcmp(argv[i], "--allow-unknown-scripts") == 0) {
            unknown_scripts = true;
        } else if (strcmp(argv[i], "--story-try") == 0) {
            bc_script_mission_try();
        } else if (strcmp(argv[i], "--collision") == 0) {
            g_collision_dmg = true;
        } else if (strcmp(argv[i], "--no-collision") == 0) {
            g_collision_dmg = false;
        } else if (strcmp(argv[i], "--keep-wrecks") == 0) {
            g_clear_wrecks = false;
        } else if (strcmp(argv[i], "--mend-first-switch") == 0) {
            g_mend_first_switch = true;
        } else if (strcmp(argv[i], "--no-warp-beam-guard") == 0) {
            g_warp_beam_guard = false;
        } else if (strcmp(argv[i], "--fresh-music") == 0) {
            g_fresh_music = true;
        } else if (strcmp(argv[i], "--no-fresh-music") == 0) {
            g_fresh_music = false;
        } else if (strcmp(argv[i], "--torpedo-fix") == 0) {
            g_torpedo_fix = true;
        } else if (strcmp(argv[i], "--no-torpedo-fix") == 0) {
            g_torpedo_fix = false;
        } else if (strcmp(argv[i], "--shot-record") == 0 && i + 1 < argc) {
            shot_record = argv[++i];
        } else if (strcmp(argv[i], "--shot-record-key-file") == 0 && i + 1 < argc) {
            shot_record_key = argv[++i];
        } else if (strcmp(argv[i], "--clock-fix") == 0) {
            g_clock_fix = true;
        } else if (strcmp(argv[i], "--no-clock-fix") == 0) {
            g_clock_fix = false;
        } else if (strcmp(argv[i], "--named-shots-after") == 0 && i + 1 < argc) {
            long n;
            if (strcmp(argv[i + 1], "off") == 0) {
                i++;
                g_named_shots_after = -2;       /* not even beside --torpedo-fix */
            } else {
                if (!number_arg("--named-shots-after", argv[++i], 0, 1000000, &n)) return 1;
                g_named_shots_after = (int)n;
            }
        } else if (strcmp(argv[i], "--friendly-fire") == 0) {
            g_friendly_fire = true;
        } else if (strcmp(argv[i], "--no-checksum") == 0) {
            g_no_checksum = true;
        } else if (strcmp(argv[i], "--log-flood-cap") == 0) {
            bc_log_flood_cap(true);
        } else if (strcmp(argv[i], "--no-friendly-fire") == 0) {
            g_friendly_fire = false;
        } else if (strcmp(argv[i], "--master") == 0 && i + 1 < argc) {
            /* First CLI --master replaces any masters loaded from server.toml. */
            if (!cli_master_seen) {
                user_master_count = 0;
                cli_master_seen = true;
            }
            if (user_master_count < BC_MAX_MASTERS)
                user_masters[user_master_count++] = argv[++i];
        } else if (strcmp(argv[i], "--no-master") == 0) {
            no_master = true;
        } else if (strcmp(argv[i], "--no-lan") == 0) {
            no_lan = true;
        } else if (strcmp(argv[i], "--lan-port") == 0 && i + 1 < argc) {
            long n;
            if (!number_arg("--lan-port", argv[++i], 1, OBC_PORT_MAX, &n)) return 1;
            lan_port = (u16)n;
            cli_lan_port_seen = true;
        } else if (strcmp(argv[i], "--lab-orders") == 0 && i + 1 < argc) {
            lab_orders = argv[++i];
        } else if (strcmp(argv[i], "--log-level") == 0 && i + 1 < argc) {
            log_level = parse_log_level(argv[++i]);
        } else if (strcmp(argv[i], "--log-file") == 0 && i + 1 < argc) {
            log_file_path = argv[++i];
            no_log_file = false;
        } else if (strcmp(argv[i], "--track") == 0 && i + 1 < argc) {
            track_path = argv[++i];
        } else if (strcmp(argv[i], "--record") == 0 && i + 1 < argc) {
            record_path = argv[++i];
        } else if (strcmp(argv[i], "--no-log-file") == 0) {
            no_log_file = true;
            log_file_path = NULL;
        } else if (strcmp(argv[i], "-q") == 0) {
            log_level = LOG_QUIET;
        } else if (strcmp(argv[i], "-vv") == 0) {
            log_level = LOG_TRACE;
        } else if (strcmp(argv[i], "-v") == 0) {
            log_level = LOG_DEBUG;
        } else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            ++i; /* already handled in pre-scan; consume the argument */
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "--version") == 0) {
            /* answered above */
        }
    }

    /* The command line wins: a master or a LAN port named there switches back on what
     * the file switched off, and --no-master and --no-lan hold whatever else is said. */
    if ((file_no_gamespy || !g_server_cfg.gamespy_public) && !cli_master_seen) no_master = true;
    if (file_no_lan && !cli_lan_port_seen) no_lan = true;

    /* Issue #203: configure friendly-fire tracking from config (CLI flags
     * --friendly-fire/--no-friendly-fire only gate whether FF damage applies;
     * the tracking mode comes from [game].friendly_fire_mode). */
    {
        bc_ff_mode_t ff_mode = BC_FF_MODE_PERMISSIVE;
        const char *m = g_server_cfg.friendly_fire_mode;
        if (strcmp(m, "warning") == 0)      ff_mode = BC_FF_MODE_WARNING;
        else if (strcmp(m, "strict") == 0)  ff_mode = BC_FF_MODE_STRICT;
        bc_ff_configure(ff_mode,
                        (f32)g_server_cfg.friendly_fire_tolerance,
                        (f32)g_server_cfg.friendly_fire_warning_points);
    }

    /* Apply parsed settings to globals */
    g_map_name = map;
    g_max_players = max_players;
    g_bound_ip = bind_ip;
    {
        const int people = max_players > 1 ? max_players - 1 : 1;
        if (people + captains > BC_CLIENT_SEATS) {
            fprintf(stderr, "%d players and %d captains are %d, and the game holds %d: "
                    "lower --max or --captains\n", people, captains, people + captains,
                    BC_CLIENT_SEATS);
            return 1;
        }
        if (!bc_captains_prepare(captains)) {
            fprintf(stderr, "Cannot make the captains' secret\n");
            return 1;
        }
    }
    g_accept_new_players = true;
    g_game_ended = false;
    g_game_time = 0.0f;
    g_round_end_time = (g_time_limit > 0)
                     ? ((f32)g_time_limit * 60.0f)
                     : -1.0f;

    memset(g_player_scores, 0, sizeof(g_player_scores));
    memset(g_player_kills, 0, sizeof(g_player_kills));
    memset(g_player_deaths, 0, sizeof(g_player_deaths));
    memset(g_team_scores, 0, sizeof(g_team_scores));
    memset(g_team_kills, 0, sizeof(g_team_kills));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
    memset(g_reconnect_scores, 0, sizeof(g_reconnect_scores));
    for (int i = 0; i < BC_MAX_PLAYERS; i++) g_player_teams[i] = BC_TEAM_NONE;

    /* Generate default log file name if none specified and not disabled.
     * Format: openbc-YYYYMMDD-HHMMSS.log (one file per session). */
    if (!log_file_path && !no_log_file) {
        static char default_log[64];
#ifdef _WIN32
        SYSTEMTIME st;
        GetLocalTime(&st);
        snprintf(default_log, sizeof(default_log),
                 "openbc-%04d%02d%02d-%02d%02d%02d.log",
                 st.wYear, st.wMonth, st.wDay,
                 st.wHour, st.wMinute, st.wSecond);
#else
        time_t now_t = time(NULL);
        struct tm *tm_info = localtime(&now_t);
        snprintf(default_log, sizeof(default_log),
                 "openbc-%04d%02d%02d-%02d%02d%02d.log",
                 tm_info->tm_year + 1900, tm_info->tm_mon + 1, tm_info->tm_mday,
                 tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec);
#endif
        log_file_path = default_log;
    }

    /* Before anything is loaded, and before the log's first word: a stop asked for
     * while the server starts ends it as cleanly as any later one. */
#ifdef _WIN32
    /* Create shutdown synchronization event (manual reset, initially unsignaled) */
    g_shutdown_done = CreateEvent(NULL, TRUE, FALSE, NULL);

    /* Register CTRL+C handler */
    SetConsoleCtrlHandler(console_handler, TRUE);
#else
    /* Register POSIX signal handlers */
    signal(SIGINT,  posix_signal_handler);
    signal(SIGTERM, posix_signal_handler);
    /* A terminal that closes ends the server as Ctrl+C does; nohup's ignoring of it
     * stands. A pipe that closed with the terminal must not end it before that. */
    struct sigaction hangup;
    if (sigaction(SIGHUP, NULL, &hangup) == 0 && hangup.sa_handler != SIG_IGN)
        signal(SIGHUP, posix_signal_handler);
    signal(SIGPIPE, SIG_IGN);
#endif

    /* Initialize logging (before anything that uses LOG_*) */
    bc_log_init(log_level, log_file_path);
    char started[128];
    snprintf(started, sizeof(started), "OpenBC Server " SERVER_VERSION " (%s)", build_name());
    bc_log_mark(started);               /* at every level: the file is appended to */
    LOG_INFO("init", "%s", started);

    /* The game's own port answers LAN queries too. */
    if (no_lan && port == lan_port) {
        fprintf(stderr, "openbc-server: --no-lan leaves port %u alone, -p %u takes it\n",
                lan_port, port);
        LOG_ERROR("init", "--no-lan with -p %u: not starting", port);
        bc_log_shutdown();
        return 1;
    }

    /* For pictures in the lab: the warnings at a few shots instead of thousands. */
    const char *warn_at = getenv("OPENBC_LAB_WARN_AT");
    unsigned first, second;
    if (warn_at && no_master && sscanf(warn_at, "%u,%u", &first, &second) == 2) {
        g_warn_at[0] = first;
        g_warn_at[1] = second;
        LOG_INFO("lab", "torpedo warnings at %u and %u shots", first, second);
    }

    /* A lab's server is never one that players are sent to. */
    if (lab_orders && !no_master) {
        fprintf(stderr, "openbc-server: --lab-orders needs --no-master\n");
        LOG_ERROR("lab", "--lab-orders needs --no-master: not starting");
        bc_log_shutdown();
        return 1;
    }
    bc_lab_orders_start(lab_orders);
    if (console && !bc_console_start())
        LOG_WARN("console", "cannot read commands: no thread");

    {
        const bc_tel_config_t tel = {
            .sink = told_as(tel_to, NULL, g_server_cfg.telemetry_address),
            .user = told_as(tel_user, NULL, g_server_cfg.telemetry_user),
            .password = told_as(NULL, "OPENBC_TELEMETRY_PASSWORD",
                                g_server_cfg.telemetry_password),
            .key = told_as(NULL, "OPENBC_TELEMETRY_KEY", g_server_cfg.telemetry_key),
            .run = told_as(tel_run, "OPENBC_TELEMETRY_RUN", g_server_cfg.telemetry_run),
            .machine = told_as(tel_machine, "OPENBC_TELEMETRY_MACHINE",
                               g_server_cfg.telemetry_machine),
            .scene = told_as(tel_scene, "OPENBC_TELEMETRY_SCENE",
                             g_server_cfg.telemetry_scene),
            .build = told_as(tel_build, "OPENBC_TELEMETRY_BUILD",
                             g_server_cfg.telemetry_build),
            .source = "server",
            .tags = tel_tags[0] ? tel_tags : getenv("OPENBC_TELEMETRY_TAGS"),
            .personal = tel_personal || g_server_cfg.telemetry_personal,
        };
        if (bc_tel_start(&tel))
            LOG_INFO("init", "Telemetry goes to %s%s", tel.sink,
                     tel.personal ? ", names, addresses and message bytes included" : "");
        atexit(stop_telemetry);     /* also on the exits of a failed start */
    }

    /* Places to come back at, and the clocks of the phasers */
    srand((unsigned)bc_ms_now());

    /* Initialize session stats */
    memset(&g_stats, 0, sizeof(g_stats));
    g_stats.start_time = bc_ms_now();

    /* Load manifest.
     * If --manifest was given, use that path.  Otherwise, scan manifests/
     * for .json files -- if exactly one exists, auto-load it. */
    if (!manifest_path) {
        static char auto_path[512];
        int json_count = 0;
#ifdef _WIN32
        WIN32_FIND_DATAA fd;
        HANDLE hFind = FindFirstFileA("manifests\\*.json", &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    if (json_count == 0)
                        snprintf(auto_path, sizeof(auto_path),
                                 "manifests/%s", fd.cFileName);
                    json_count++;
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
#else
        DIR *mdir = opendir("manifests");
        if (mdir) {
            struct dirent *ment;
            while ((ment = readdir(mdir)) != NULL) {
                const char *n = ment->d_name;
                size_t nlen = strlen(n);
                if (nlen > 5 && strcmp(n + nlen - 5, ".json") == 0) {
                    if (json_count == 0)
                        snprintf(auto_path, sizeof(auto_path),
                                 "manifests/%s", n);
                    json_count++;
                }
            }
            closedir(mdir);
        }
#endif
        if (json_count == 1) {
            manifest_path = auto_path;
            LOG_INFO("init", "Auto-detected manifest: %s", manifest_path);
        } else if (json_count > 1 && !g_no_checksum) {
            LOG_ERROR("init", "%d manifests in manifests/: choose one with --manifest,"
                      " or give --no-checksum", json_count);
            bc_log_shutdown();
            return 1;
        }
    }

    char unlisted[128] = "";    /* folders whose files the list cannot check */
    if (manifest_path) {
        if (bc_manifest_load(&g_manifest, manifest_path)) {
            g_manifest_loaded = true;
            bc_manifest_print_summary(&g_manifest);
            if (bc_manifest_unlisted(&g_manifest, unlisted, sizeof(unlisted)))
                LOG_WARN("init", "%s does not list %s: players may join with changed "
                         "files there. Make it again with openbc-hash generate",
                         manifest_path, unlisted);
        } else {
            LOG_ERROR("init", "Failed to load manifest: %s", manifest_path);
            bc_log_shutdown();
            return 1;
        }
    }

    const bool no_list = !g_manifest_loaded && !g_no_checksum;

    /* Load ship data registry for server-authoritative damage.
     * Accepts both a versioned directory (contains manifest.json) and a
     * legacy monolith JSON file.  If --data was not given, scan data/ for
     * a directory with manifest.json first, then fall back to a lone .json. */
    memset(&g_registry, 0, sizeof(g_registry));
    bc_torpedo_mgr_init(&g_torpedoes);

    bool data_is_dir = false;

    if (!data_path) {
        /* Use separate buffers so dir and json don't clobber each other. */
        static char auto_dir[512];
        static char auto_json[512];
        int dir_count = 0;
        int json_count = 0;
#ifdef _WIN32
        /* Check for versioned directories first */
        WIN32_FIND_DATAA dfd;
        HANDLE dFind = FindFirstFileA("data\\*", &dfd);
        if (dFind != INVALID_HANDLE_VALUE) {
            do {
                if ((dfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    strcmp(dfd.cFileName, ".") != 0 &&
                    strcmp(dfd.cFileName, "..") != 0) {
                    char mpath[512];
                    snprintf(mpath, sizeof(mpath),
                             "data/%s/manifest.json", dfd.cFileName);
                    DWORD ma = GetFileAttributesA(mpath);
                    if (ma != INVALID_FILE_ATTRIBUTES &&
                        !(ma & FILE_ATTRIBUTE_DIRECTORY)) {
                        if (dir_count == 0)
                            snprintf(auto_dir, sizeof(auto_dir),
                                     "data/%s", dfd.cFileName);
                        dir_count++;
                    }
                } else if (!(dfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    const char *fn = dfd.cFileName;
                    size_t fnlen = strlen(fn);
                    if (fnlen > 5 && strcmp(fn + fnlen - 5, ".json") == 0) {
                        if (json_count == 0)
                            snprintf(auto_json, sizeof(auto_json),
                                     "data/%s", fn);
                        json_count++;
                    }
                }
            } while (FindNextFileA(dFind, &dfd));
            FindClose(dFind);
        }
#else
        DIR *ddir = opendir("data");
        if (ddir) {
            struct dirent *dent;
            while ((dent = readdir(ddir)) != NULL) {
                const char *n = dent->d_name;
                if (strcmp(n, ".") == 0 || strcmp(n, "..") == 0) continue;

                char full[512];
                snprintf(full, sizeof(full), "data/%s", n);
                struct stat st;
                if (stat(full, &st) != 0) continue;

                if (S_ISDIR(st.st_mode)) {
                    char mpath[640];
                    snprintf(mpath, sizeof(mpath), "%s/manifest.json", full);
                    struct stat mst;
                    if (stat(mpath, &mst) == 0 && S_ISREG(mst.st_mode)) {
                        if (dir_count == 0)
                            snprintf(auto_dir, sizeof(auto_dir), "%s", full);
                        dir_count++;
                    }
                } else if (S_ISREG(st.st_mode)) {
                    size_t nlen = strlen(n);
                    if (nlen > 5 && strcmp(n + nlen - 5, ".json") == 0) {
                        if (json_count == 0)
                            snprintf(auto_json, sizeof(auto_json), "%s", full);
                        json_count++;
                    }
                }
            }
            closedir(ddir);
        }
#endif
        if (dir_count == 1) {
            data_path = auto_dir;
            data_is_dir = true;
            LOG_INFO("init", "Auto-detected data registry: %s/", data_path);
        } else if (dir_count == 0 && json_count == 1) {
            data_path = auto_json;
            data_is_dir = false;
            LOG_INFO("init", "Auto-detected data registry: %s", data_path);
        } else if (dir_count + json_count > 1) {
            LOG_ERROR("init", "Several sets of ship data in data/: choose one with --data");
            bc_log_shutdown();
            return 1;
        }
    } else {
#ifdef _WIN32
        {
            DWORD _attr = GetFileAttributesA(data_path);
            data_is_dir = (_attr != INVALID_FILE_ATTRIBUTES) &&
                          (_attr & FILE_ATTRIBUTE_DIRECTORY);
        }
#else
        {
            struct stat _dstat;
            data_is_dir = stat(data_path, &_dstat) == 0 && S_ISDIR(_dstat.st_mode);
        }
#endif
    }

    if (no_list || !data_path) {
        report_missing(no_list, !data_path);
        bc_log_mark("not starting: no ship data or no file list");
        bc_log_shutdown();
        return 1;
    }

    {
        bool ok = data_is_dir
            ? bc_registry_load_dir(&g_registry, data_path)
            : bc_registry_load(&g_registry, data_path);
        if (ok) {
            g_registry_loaded = true;
            LOG_INFO("init", "Ship registry loaded: %d ships, %d projectiles from %s",
                     g_registry.ship_count, g_registry.projectile_count, data_path);
            int models = 0;
            for (int i = 0; i < g_registry.ship_count; i++)
                models += g_registry.ships[i].hull.model != NULL;
            if (models)
                LOG_INFO("init", "Shots meet the model itself of %d of the %d ships",
                         models, g_registry.ship_count);
            for (int i = 0; i < g_registry.ship_count; i++)
                if (!g_registry.ships[i].hull.known && !g_registry.ships[i].server_only)
                    LOG_INFO("init", "The shape of the ship %s is not in the data: shots hit a "
                             "box around its systems", g_registry.ships[i].name);
        } else {
            LOG_ERROR("init", "Failed to load ship registry: %s", data_path);
            bc_log_shutdown();
            return 1;
        }
        g_all_maps = g_all_maps || g_all_systems;
        bool damaged = false;
        if (data_is_dir && bc_world_load(&g_world, data_path, g_system_index, &damaged))
        {
            LOG_INFO("init", "Map %s: %d bodies, %d nebulae", g_world.name,
                     g_world.body_count, g_world.nebula_count);
            bc_rotation_name_map(g_system_index, g_world.name);
            for (int system = 1; g_all_maps && system <= BC_STOCK_MAPS; system++) {
                if (system == g_system_index ||
                    bc_world_add(&g_world, data_path, system, &damaged)) continue;
                if (g_world.unfit[0]) {
                    bc_rotation_leave_out(system, g_world.unfit);
                    continue;
                }
                LOG_ERROR("init", "Map %d has no data, or damaged data, so not every map "
                          "can be there at once", system);
                bc_log_shutdown();
                return 1;
            }
            if (g_all_systems &&
                !bc_world_add(&g_world, data_path, BC_SINGLE_SYSTEMS, &damaged)) {
                LOG_ERROR("init", "The single-player systems have no data, or damaged data");
                bc_log_shutdown();
                return 1;
            }
            if (g_stations && g_all_systems &&
                !bc_world_add(&g_world, data_path, BC_STATION_SYSTEMS, &damaged)) {
                LOG_ERROR("init", "The stations' systems have no data, or damaged data");
                bc_log_shutdown();
                return 1;
            }
            if (g_all_maps)
                LOG_INFO("init", "With every map: %d places, %d bodies, %d nebulae",
                         g_world.place_count, g_world.body_count, g_world.nebula_count);
        }
        else if (data_is_dir && g_world.unfit[0]) {
            LOG_ERROR("init", "Map %d is not fit for multiplayer: %s. Choose another map with "
                      "--system", g_system_index, g_world.unfit);
            bc_log_shutdown();
            return 1;
        }
        else if (damaged) {
            LOG_ERROR("init", "The data of map %d is damaged or more than the server takes: "
                      "choose another map with --system, or make the data again",
                      g_system_index);
            bc_log_shutdown();
            return 1;
        } else
            LOG_WARN("init", "No data for map %d: ships and shots pass through "
                     "whatever is on it", g_system_index);
    }

    /* What the mission is, by the data if that says so */
    char why[700];
    if (!bc_mode_load(data_is_dir ? data_path : NULL, why, sizeof(why))) {
        fprintf(stderr, "openbc-server: not starting.\n"
                "  Cannot play %s: %s.\n"
                "  (choose another mission with -m, or give data that has this one with --data;\n"
                "  tools/mod_data.py makes it from a modded game, its report.txt says what it\n"
                "  left out)\n", g_map_name, why);
        char mark[900];
        snprintf(mark, sizeof(mark), "not starting: cannot play %s: %s", g_map_name, why);
        bc_log_mark(mark);
        bc_log_shutdown();
        return 1;
    }
    if (bc_mode()->by_script && !scripts_path) {
        LOG_ERROR("init", "Cannot play %s: its rules are run from the mod's own script. Start "
                  "with --scripts and the folder of the modded game", g_map_name);
        bc_log_shutdown();
        return 1;
    }

    if (!bc_mode()->by_script && (g_server_cfg.team_ships[0][0] || g_server_cfg.team_ships[1][0]))
        LOG_WARN("init", "[game].team1_ships and team2_ships are not used: no script makes ships in %s", g_map_name);
    for (int side = 0; bc_mode()->by_script && side < 2; side++) {
        if (bc_script_mission_pick(side, g_server_cfg.team_ships[side], why, sizeof(why))) continue;
        LOG_ERROR("init", "Cannot start: [game].%s", why);
        bc_log_shutdown();
        return 1;
    }

    if (!bc_captains_ships(&g_registry, g_server_cfg.captain_ships, bc_mode()->teams,
                           bc_mode()->side0_faction, why, sizeof(why))) {
        LOG_ERROR("init", "Cannot start: [server].%s", why);
        bc_log_shutdown();
        return 1;
    }

    if (scripts_path) {
        if (!bc_scripts_open(scripts_path, BC_KNOWN_SCRIPTS, unknown_scripts, why,
                             sizeof(why))) {
            LOG_ERROR("init", "Cannot use the scripts of that game: %s", why);
            bc_log_shutdown();
            return 1;
        }
    } else if (unknown_scripts)
        LOG_WARN("init", "--allow-unknown-scripts does nothing without --scripts");
    if (scripts_path || g_registry.modded) {
        bc_first_answer_ms = BC_FIRST_ANSWER_MODDED_MS;
        LOG_INFO("init", "A mod: a player who joins has %u s for the first answer",
                 (unsigned)(bc_first_answer_ms / 1000));
    }

    if (!g_system_table[g_system_index].key) {
        LOG_ERROR("init", "There is no map %d", g_system_index);
        bc_log_shutdown();
        return 1;
    }

    if (g_all_systems && !g_torpedo_fix) {
        LOG_ERROR("init", "--all-systems: needs --torpedo-fix, which sends the file that "
                  "loads them");
        bc_log_shutdown();
        return 1;
    }
    /* With the systems the file is a condition: who has it not is not let in. */
    if (g_all_systems) g_required_parts |= BC_FIX_SYSTEMS;
    if (g_stations && !g_all_systems) {
        LOG_ERROR("init", "--stations: needs --all-systems");
        bc_log_shutdown();
        return 1;
    }
    if (g_stations) g_required_parts |= BC_FIX_STATIONS;

    if (g_all_maps) {
        const char *listed = maps_list ? maps_list : g_server_cfg.maps;
        const char *bad = listed[0] ? "not with --maps: every map is there already"
            : g_system_index > BC_STOCK_MAPS ? "players start on one of the maps 1 to 9"
            : !g_world.place_count ? "needs the maps' data, see --data" : NULL;
        if (bad) {
            LOG_ERROR("init", "--all-maps: %s", bad);
            bc_log_shutdown();
            return 1;
        }
    }

    bc_rotation_data(data_is_dir ? data_path : NULL);
    {
        char bad[200];
        if (!bc_rotation_set(maps_list ? maps_list : g_server_cfg.maps,
                             maps_shuffled || g_server_cfg.maps_shuffled, bad, sizeof(bad))) {
            LOG_ERROR("init", "--maps: %s", bad);
            bc_log_shutdown();
            return 1;
        }
    }
    if (captains > 0 && !system_given && bc_rotation_start())
        LOG_INFO("init", "The first map is drawn from the list: %d, %s", g_system_index,
                 g_info.system);
    /* Here, so that it names the map that is played. */
    TEL("server.start", -1, TEL_N("port", port), TEL_N("max_players", max_players),
        TEL_DATA("map", map), TEL_WHO("name", name), TEL_N("system", g_system_index),
        TEL_N("time_limit", g_time_limit), TEL_N("frag_limit", g_frag_limit),
        TEL_N("score_limit", g_use_score_limit), TEL_N("collision", g_collision_dmg),
        TEL_N("restart_after", g_restart_after), TEL_N("password", g_password[0] != 0),
        TEL_N("no_checksum", g_no_checksum), TEL_N("tick_ms", BC_TICK_MS));

    g_team_mode = bc_mode()->teams;
    if (bc_mission_limit_rules() && (g_frag_limit > 0 || score_limit_asked))
        LOG_WARN("init", "This mission has no score limit: a limit counts the defenders' kills");

    bc_shot_record_open(shot_record, shot_record_key);
    if (track_path && !bc_track_open(track_path)) {
        LOG_ERROR("init", "Cannot write track file: %s", track_path);
        bc_log_shutdown();
        return 1;
    }
    if (record_path && !bc_record_open(record_path)) {
        LOG_ERROR("init", "Cannot write recording: %s", record_path);
        bc_log_shutdown();
        return 1;
    }

    /* Initialize */
    if (!bc_net_init()) {
        LOG_ERROR("init", "Failed to initialize networking");
        bc_log_shutdown();
        return 1;
    }

    /* Names on the ban list are looked up now, while nobody is held up by it. A list
     * that was asked for has to be there: without it everybody would get in. */
    if (!bc_ban_refresh(g_banlist_path, true) && banlist_asked_for) {
        LOG_ERROR("init", "Cannot read the ban list %s", g_banlist_path);
        bc_net_shutdown();
        bc_log_shutdown();
        return 1;
    }

    if (!bc_socket_open_server(&g_socket, bind_ip, port)) {
        LOG_ERROR("init", "Failed to bind port %u", port);
        bc_net_shutdown();
        bc_log_shutdown();
        return 1;
    }
    /* Read with the log open, and before any child is started: none gets the secret. */
    if (!rcon_port) rcon_port = g_server_cfg.rcon_port;
    if (!rcon_secret_file && g_server_cfg.rcon_secret_file[0])
        rcon_secret_file = g_server_cfg.rcon_secret_file;
    if (!rcon_bind)
        rcon_bind = g_server_cfg.rcon_bind[0] ? g_server_cfg.rcon_bind : "127.0.0.1";
    if (g_server_cfg.rcon_allow_public) rcon_allow_public = true;
    static u8 rcon_secret[BC_RCON_SECRET_MAX + 2];
    int rcon_secret_len = 0;
    u32 rcon_ip = 0;
    {
        const char *wrong = bc_rcon_secret(rcon_port ? rcon_secret_file : NULL,
                                           rcon_secret, &rcon_secret_len);
        if (rcon_port) {
            unsigned a, b, c, d;
            char more;
            if (!wrong && !rcon_secret_len)
                wrong = "no secret: give --rcon-secret-file or OPENBC_RCON_SECRET";
            if (sscanf(rcon_bind, "%3u.%3u.%3u.%3u%c", &a, &b, &c, &d, &more) != 4 ||
                a > 255 || b > 255 || c > 255 || d > 255) {
                wrong = "--rcon-bind wants an address like 127.0.0.1";
            } else {
                u8 bytes[4] = { (u8)a, (u8)b, (u8)c, (u8)d };
                memcpy(&rcon_ip, bytes, sizeof(rcon_ip));
            }
            if (wrong) {
                fprintf(stderr, "openbc-server: no remote administration: %s\n", wrong);
                bc_socket_close(&g_socket);
                bc_net_shutdown();
                bc_log_shutdown();
                return 1;
            }
        }
    }

    if (rcon_port) {
        const bc_rcon_cfg_t rcon = { rcon_ip, (u16)rcon_port, rcon_allow_public,
                                     rcon_secret, rcon_secret_len, bc_admin_do };
        const char *wrong = bc_rcon_start(&rcon);
        memset(rcon_secret, 0, sizeof(rcon_secret));
        if (wrong) {
            fprintf(stderr, "openbc-server: no remote administration: %s\n", wrong);
            LOG_ERROR("init", "Remote administration on port %d: %s", rcon_port, wrong);
            bc_net_shutdown();
            bc_log_shutdown();
            return 1;
        }
        LOG_INFO("init", "Remote administration on %s:%d", rcon_bind, rcon_port);
    }
    bc_admin_set_build(build_name());

    /* Open LAN query socket on port 6500 (GameSpy standard).
     * BC clients broadcast queries here for LAN server discovery.
     * Non-fatal if port is in use (e.g., another server instance).
     * --no-lan leaves it to another server on this machine. */
    if (no_lan) {
        LOG_INFO("init", "LAN query port %u left alone (--no-lan)",
                 lan_port);
    } else if (port != lan_port) {
        if (bc_socket_open_at(&g_query_socket, bind_ip, lan_port)) {
            g_query_socket_open = true;
            LOG_INFO("init", "LAN query socket open on port %u",
                     lan_port);
        } else {
            LOG_WARN("init", "Could not bind LAN query port %u "
                     "(LAN browser discovery may not work)",
                     lan_port);
        }
    }

    bc_peers_init(&g_peers);

    /* Reserve slot 0 for the dedicated server itself.
     * The stock BC dedi creates a "Dedicated Server" pseudo-player at slot 0
     * that doesn't count as a joined player.  This ensures joining players
     * start at slot 1 (wire_slot=2, direction=0x02), matching stock behavior. */
    {
        bc_peer_t *dedi = &g_peers.peers[0];
        dedi->state = PEER_LOBBY;  /* Always "connected" */
        snprintf(dedi->name, sizeof(dedi->name), "Dedicated Server");
        g_peers.count++;
    }

    /* Server info for GameSpy responses.
     * Fields must match stock BC QR1 callbacks (basic + info + rules).
     * missionscript = game mode (e.g. "DM"), mapname = system key (e.g. "Multi1"),
     * system = display name (e.g. "Asteroids"), maxplayers excludes dedi slot. */
    memset(&g_info, 0, sizeof(g_info));
    snprintf(g_info.hostname, sizeof(g_info.hostname), "%s", name);
    g_info.password = g_password[0] != '\0';
    snprintf(g_info.missionscript, sizeof(g_info.missionscript), "%s", map);
    /* mapname = game mode display (e.g. "DM"), system = system key (e.g. "Multi1").
     * Verified from stock trace + live client: Type column shows mapname,
     * Game Info panel shows system. */
    snprintf(g_info.mapname, sizeof(g_info.mapname), "%s",
             bc_mode()->short_name[0] ? bc_mode()->short_name
                                      : bc_gamespy_mission_name(g_map_name, g_team_mode));
    if (g_system_index >= 1 && g_system_index < SYSTEM_TABLE_SIZE &&
        g_system_table[g_system_index].key) {
        snprintf(g_info.system, sizeof(g_info.system), "%s",
                 bc_rotation_listed_system(g_system_table[g_system_index].key,
                                           g_system_table[g_system_index].name));
        snprintf(g_info.maptitle, sizeof(g_info.maptitle), "%s",
                 g_all_maps ? "All maps" : g_system_table[g_system_index].name);
    } else {
        snprintf(g_info.system, sizeof(g_info.system), "Multi1");
    }
    snprintf(g_info.gamemode, sizeof(g_info.gamemode), "openplaying");
    g_info.numplayers = 0;
    g_info.maxplayers = max_players > 1 ? max_players - 1 : 1; /* exclude dedi slot */
    g_info.timelimit = g_time_limit > 0 ? g_time_limit : -1;
    /* The browser takes 10000 and more, and -2 for none, as a limit of points. */
    g_info.fraglimit = g_frag_limit > 0
                     ? g_frag_limit * (g_use_score_limit ? 10000 : 1)
                     : (g_use_score_limit ? -2 : -1);
    /* Player list: slot 0 = "Dedicated Server" (always present, not shown in lobby/scoreboard) */
    snprintf(g_info.player_names[0], sizeof(g_info.player_names[0]),
             "Dedicated Server");
    g_info.player_count = 1;

    /* Master server registration.
     * Precedence (highest first):
     *   1. --master CLI flag / server.toml masters (collected in user_masters)
     *   2. masterserver.txt in the working directory (runtime override)
     *   3. Baked-in default master list
     */
    memset(&g_masters, 0, sizeof(g_masters));
    if (!no_master) {
        if (user_master_count > 0) {
            for (int i = 0; i < user_master_count; i++)
                bc_master_add(&g_masters, user_masters[i], port);
        } else {
            /* No CLI/TOML masters -- check for a masterserver.txt override. */
            static char txt_masters[BC_MASTERSERVER_TXT_MAX][128];
            int txt_count = bc_master_parse_txt("masterserver.txt",
                                                txt_masters,
                                                BC_MASTERSERVER_TXT_MAX);
            if (txt_count > 0) {
                LOG_INFO("master", "masterserver.txt found: %d entr%s",
                         txt_count, txt_count == 1 ? "y" : "ies");
                memset(&g_masters, 0, sizeof(g_masters));
                g_masters.game_port = port;
                for (int i = 0; i < txt_count; i++)
                    bc_master_add(&g_masters, txt_masters[i], port);
            } else {
                bc_master_init_defaults(&g_masters, port);
            }
        }
        if (g_masters.count > 0)
            bc_master_probe(&g_masters, &g_socket, &g_info);
    }
    const char *unchecked_and_listed = g_no_checksum && g_masters.count > 0
        ? "Players' files are not checked, and the server is on the public list" : NULL;
    if (unchecked_and_listed)
        LOG_WARN("init", "%s", unchecked_and_listed);

    /* Startup banner (raw printf, not a log message) */
    printf("OpenBC Server " SERVER_VERSION " (%s)\n", build_name());
    printf("Listening on port %u (%d max players)\n", port, g_info.maxplayers);
    printf("Server name: %s | System: %s (%s)\n", name,
           g_info.system, g_info.mapname);
    printf("Collision damage: %s\n", g_collision_dmg ? "on" : "off");
    printf("Score mode: %s\n", g_use_score_limit ? "score-limit" : "frag-limit");
    if (!g_no_checksum && unlisted[0])
        printf("Checksum validation: partial, not checked: %s\n", unlisted);
    else
        printf("Checksum validation: %s\n", g_no_checksum ? "off (--no-checksum)" : "on");
    if (g_registry_loaded) {
        printf("Damage authority: server (%d ships, %d projectiles)\n",
               g_registry.ship_count, g_registry.projectile_count);
    } else {
        printf("Damage authority: client (relay-only, no registry)\n");
    }
    if (log_file_path)
        printf("Log file: %s\n", log_file_path);
    if (g_masters.count > 0) {
        int verified = 0;
        for (int i = 0; i < g_masters.count; i++)
            if (g_masters.entries[i].verified) verified++;
        printf("Master servers: %d/%d registered\n",
               verified, g_masters.count);
        for (int i = 0; i < g_masters.count; i++) {
            if (g_masters.entries[i].verified)
                printf("  + %s\n", g_masters.entries[i].hostname);
        }
    }
    if (unchecked_and_listed)
        printf("Note: %s.\n", unchecked_and_listed);
    printf("Press Ctrl+C to stop.\n\n");
    fflush(stdout);     /* only bc_log() does it by itself */

    bc_server_ships_start();
    bc_server_ships_tell_all();         /* nobody is there yet */
    /* Initialize event bus and load modules */
    obc_event_bus_init();
    if (g_server_cfg.module_count > 0) {
        if (obc_module_loader_init(&g_module_loader, &g_server_cfg) != 0) {
            LOG_ERROR("init", "Module loading failed -- aborting");
            obc_event_bus_shutdown();
            if (g_query_socket_open) {
                bc_socket_close(&g_query_socket);
                g_query_socket_open = false;
            }
            bc_socket_close(&g_socket);
            bc_net_shutdown();
            bc_log_shutdown();
            return 1;
        }
    }

    /* After all that may still end the start: nothing is left running behind it. */
    if (!bc_captains_start(argv[0], bind_ip, port, data_is_dir ? data_path : NULL,
                           bc_mode()->teams, bc_mode()->side0_faction, captain_seed))
        LOG_WARN("captains", "The server goes on without them");

    /* Diagnostic: check for ghost peers created during startup/probe.
     * Only slot 0 (dedi) should be non-empty at this point. */
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_peers.peers[i].state != PEER_EMPTY) {
            LOG_WARN("init", "Ghost peer at slot %d: state=%d, addr=%08X:%u, "
                     "last_recv=%u",
                     i, g_peers.peers[i].state,
                     g_peers.peers[i].addr.ip, g_peers.peers[i].addr.port,
                     g_peers.peers[i].last_recv_time);
            bc_peers_remove(&g_peers, i);
        }
    }

    LOG_INFO("init", "Listening on port %u", port);

    /* Main loop -- 33ms tick (~30 Hz).
     * Stock BC dedi runs an unbounded busy loop at thousands of FPS.
     * 30 Hz is more than sufficient: a player is told of a ship ten times a second at most
     * and most game timers fire at 1-second intervals. */
    /* Without this Sleep(1) lasts about 15.6 ms on Windows: ticks come unevenly and
     * a packet waits that long to be read. Linux and macOS sleep the 1 ms asked. */
#ifdef _WIN32
    timeBeginPeriod(1);
#endif

    u8 recv_buf[2048];
    u32 last_tick = bc_ms_now();
    u32 next_tick = last_tick + BC_TICK_MS;
    u32 tick_counter = 0;
    u32 last_track = last_tick;
    bc_match_clock_t match_clock = { 0 };
    u64 longest_tick = 0;      /* microseconds */
    struct { u32 ticks, late; u64 longest, sum, gap, began; u32 since; } minute = { 0 };
    minute.since = last_tick;

    /* While the game runs, nothing it writes may hold it up. */
    bc_log_threaded(true);
    if (!bc_track_threaded(true))
        LOG_WARN("track", "No thread to write the track: it is written directly, and a "
                 "slow disk can hold up the game");
    if (!bc_record_threaded(true))
        LOG_WARN("record", "No thread to write the recording: it is written directly, "
                 "and a slow disk can hold up the game");
    unsigned long dropped_said = 0;
    u32 dropped_said_at = 0;

    while (g_running) {
        /* Receive pending packets on game port, up to the per-pass cap: a flood can
         * never hold the loop here long enough to starve the tick; leftover packets
         * wait in the socket for the next pass. */
        bc_addr_t from;
        int received;
        int budget = BC_RECV_PASS_CAP;
        while (budget > 0 &&
               (received = bc_socket_recv_counted(&g_socket, &from,
                                           recv_buf, sizeof(recv_buf), &budget)) > 0) {
            if (bc_gamespy_is_query(recv_buf, received)) {
                TEL("net.query.in", -1, TEL_N("len", received), TEL_N("lan", 0));
                bc_handle_gamespy(&g_socket, &from, recv_buf, received);
            } else {
                bc_handle_packet(&from, recv_buf, received);
            }
        }

        /* Receive pending packets on LAN query port (6500), same per-pass cap. */
        if (g_query_socket_open) {
            budget = BC_RECV_PASS_CAP;
            while (budget > 0 &&
                   (received = bc_socket_recv_counted(&g_query_socket, &from,
                                               recv_buf, sizeof(recv_buf), &budget)) > 0) {
                if (bc_gamespy_is_query(recv_buf, received)) {
                    TEL("net.query.in", -1, TEL_N("len", received), TEL_N("lan", 1));
                    bc_handle_gamespy(&g_query_socket, &from, recv_buf, received);
                }
                /* Non-GameSpy packets on port 6500 are ignored */
            }
        }

        /* Tick at ~33ms intervals (~30 Hz) */
        u32 now = bc_ms_now();
        if (bc_tick_due(&next_tick, now)) {
            u64 began = bc_us_now();
            u64 began_cpu = bc_cpu_us(), began_log = bc_log_us();

            /* Advance game clock */
            const f32 dropped = bc_tick_game_clock(&match_clock, now - last_tick);
            tick_counter++;
            bc_stel_tick_start(tick_counter, g_game_time);    /* what follows is this tick's */
            if (dropped > 0.0f) bc_restart_captains();
            if (players_present() == 0) bc_keep_empty_server_open();
            bc_next_round_tick((f32)(now - last_tick) / 1000.0f);
            bc_rotation_tick();

            /* Every 30 ticks (~1 second): waiting players, timeout, master heartbeat */
            if (tick_counter % 30 == 0) {
                unsigned long console, file;
                bc_log_dropped(&console, &file);
                unsigned long tracked = bc_track_dropped(), recorded = bc_record_dropped();
                if (console + file + tracked + recorded != dropped_said &&
                    (dropped_said == 0 || bc_ms_now() - dropped_said_at >= 60000)) {
                    dropped_said_at = bc_ms_now();
                    dropped_said = console + file + tracked + recorded;
                    LOG_WARN("log", "Lines dropped because their writer fell behind: "
                             "console %lu, log %lu, track %lu, recording %lu",
                             console, file, tracked, recorded);
                }
                bc_waiting_tick(now);
                bc_client_fix_tick(now);

                /* Timeout stale peers (skip slot 0 = dedi) */
                for (int i = 1; i < BC_MAX_PLAYERS; i++) {
                    if (g_peers.peers[i].state == PEER_EMPTY) continue;
                    if (now - g_peers.peers[i].last_recv_time >
                        bc_peer_silence_limit_ms(&g_peers.peers[i])) {
                        g_stats.timeouts++;
                        LOG_INFO("net", "Peer slot %d timed out (no packets)", i);
                        bc_handle_peer_disconnect(i, true);
                    } else if (bc_join_first_answer_overdue(i, now)) {
                        /* Connected and still sending, but its first round of file
                         * checks has not validated in time -- take the seat back. */
                        g_stats.timeouts++;
                        LOG_INFO("net", "Peer slot %d dropped: no first checksum answer in time", i);
                        bc_boot_peer(i, BC_BOOT_TIMED_OUT);
                    } else if (bc_peer_join_overdue(&g_peers.peers[i], now)) {
                        /* Alive (still sending keepalives) but never finishing its
                         * checksum rounds -- a stuck or deliberate join holding a seat.
                         * The lobby and between-rounds waits are left alone. Tell the
                         * client, as the silence and file-box timeouts do: bc_boot_peer
                         * sends a reliable boot and moves it to PEER_REFUSED (not an
                         * overdue state, so it is not judged here again; the seat frees
                         * on goodbye or the 45 s refused-state cleanup). */
                        g_stats.timeouts++;
                        LOG_INFO("net", "Peer slot %d dropped: join did not complete in time", i);
                        bc_boot_peer(i, BC_BOOT_TIMED_OUT);
                    }
                }

                /* Master server heartbeat */
                bc_master_tick(&g_masters, &g_socket, now);
            }
            bc_stel_part("us.timers");

            /* Delta time for this tick (used by simulation + respawn) */
            f32 dt = (f32)(now - last_tick) / 1000.0f;

            /* === Simulation tick (every 100ms when registry loaded) === */
            bc_console_tick();
            bc_admin_tick(now);
            bc_rcon_tick(now);
            if (g_registry_loaded) {

                bc_wrecks_burn_out(dt);
                for (int i = 1; i < bc_ship_slots(); i++) {
                    bc_peer_t *p = &g_peers.peers[i];
                    if (!p->has_ship && p->ship.dying_time <= 0.0f) continue;

                    const bc_ship_class_t *cls =
                        bc_registry_get_ship(&g_registry, p->class_index);
                    if (!cls) continue;

                    if (!p->has_ship) {
                        if (i < BC_BASE_SLOT || !bc_script_mission_flies(i, dt))
                            bc_ship_follow_tick(&p->ship, cls, 0.0f, dt);
                        bc_ship_dying_tick(&p->ship, cls, dt);
                    }
                    if (!p->has_ship || !p->ship.alive) continue;

                    /* Reactor: generate power, compute per-subsystem efficiency */
                    if (i >= BC_BASE_SLOT && bc_script_mission_on())
                        bc_ship_power_own_tick(&p->ship, cls, dt);      /* no player's: it can run short */
                    else
                        bc_ship_power_tick(&p->ship, cls, dt);

                    /* The copy that shots hit and the other players see */
                    if (i < BC_BASE_SLOT || !bc_script_mission_flies(i, dt))
                        bc_ship_follow_tick(&p->ship, cls,
                                            bc_ship_engine_power(&p->ship, cls), dt);
                    if (!bc_world_step(i, dt)) continue;

                    /* Shield recharge */
                    bc_combat_shield_tick(&p->ship, cls, 1.0f, dt);

                    /* Phaser charge + torpedo cooldown (use weapon efficiency).
                     * Gate at 3 Hz (BC_WEAPON_TICK_INTERVAL) to match stock
                     * WeaponSystem cadence -- ticking per-frame (~30 Hz) made
                     * phaser charge / torpedo reload advance ~10x too fast.
                     * Fixed-step accumulator, mirroring the power 1 Hz gate;
                     * power_level is sampled per fixed step so charge rate
                     * stays correct while value updates happen at 3 Hz. */
                    f32 cannons_dt = 0.0f;
                    p->ship.weapon_tick_accum += dt;
                    while (p->ship.weapon_tick_accum >= BC_WEAPON_TICK_INTERVAL) {
                        p->ship.weapon_tick_accum -= BC_WEAPON_TICK_INTERVAL;
                        cannons_dt += BC_WEAPON_TICK_INTERVAL;
                        bc_combat_torpedo_tick(&p->ship, cls,
                                               BC_WEAPON_TICK_INTERVAL);
                    }

                    bc_phaser_hold_step(i, dt);
                    bc_combat_charge_step(&p->ship, cls, 1.0f, cannons_dt);

                    /* Cloak state machine (energy-failure auto-decloak) */
                    bc_cloak_run(i, cls, dt);

                    /* Repair, three times a second like the weapons: a ship that burns is
                     * hurt all the time, and would be repaired and reported as often.
                     * Queue transitions (subsystem fully repaired, or destroyed
                     * while queued) must be announced to clients so their
                     * Engineering panel state stays in sync. Stock emits these
                     * as PythonEvent (0x06) to all peers, reliably:
                     *   - REPAIR_COMPLETED (0x00800074)
                     *   - REPAIR_CANNOT_BE_COMPLETED (0x00800075)
                     * from the repair system, to the ship, naming the system.
                     * Host-only: only the simulating server emits these. */
                    p->ship.repair_tick_accum += dt;
                    while (p->ship.repair_tick_accum >= BC_WEAPON_TICK_INTERVAL) {
                        p->ship.repair_tick_accum -= BC_WEAPON_TICK_INTERVAL;
                        bc_repair_event_t rq_evts[BC_MAX_SUBSYSTEMS];
                        int rq_count = 0;
                        bc_repair_tick(&p->ship, cls, BC_WEAPON_TICK_INTERVAL,
                                       rq_evts, BC_MAX_SUBSYSTEMS, &rq_count);
                        bc_send_repair_events(i, rq_evts, rq_count);
                    }
                    bc_queue_repairs(i);

                    bc_tractor_hold_step(i, dt);
                }

                bc_lab_orders_tick(now);
                bc_stel_part("us.ships");
                bc_server_ships_tick(dt);
                bc_updates_wrecks_tick(dt);
                bc_wrecks_tick();
                bc_seat_wait_tick();
                bc_updates_bounce(dt);
                bc_script_ships_collide(dt);

                bc_stel_part("us.world");

                /* Torpedo tracker tick */
                if (g_torpedoes.count > 0) {
                    bc_torpedo_tick(&g_torpedoes, dt, bc_torpedo_target,
                                    bc_torpedo_meet, bc_torpedo_hit, NULL);
                }

                bc_dock_tick(dt);   /* after whatever hurts this tick */
            }

            /* What each player is told about each ship. There is no resending of lost
             * updates: each second everything is said again, and the health of all
             * systems comes round by itself. */
            bc_stel_part("us.torpedoes");
            if (g_registry_loaded) bc_updates_tick();
            bc_stel_part("us.updates");

            /* Win condition: time limit */
            if (g_registry_loaded) bc_check_time_limit();

            /* Respawn: countdown dead players, re-create ships */
            if (g_registry_loaded && !g_game_ended) {
                for (int i = 1; i < BC_MAX_PLAYERS; i++) {
                    bc_peer_t *rp = &g_peers.peers[i];
                    if (rp->state < PEER_IN_GAME || rp->has_ship) continue;
                    if (rp->respawn_timer <= 0.0f) continue;

                    rp->respawn_timer -= dt;
                    if (rp->respawn_timer > 0.0f) continue;
                    rp->respawn_timer = 0.0f;

                    const bc_ship_class_t *rcls =
                        bc_registry_get_ship(&g_registry, rp->respawn_class);
                    if (!rcls) continue;
                    if (rp->spawn_len < 24) continue;

                    u8 team_id = g_player_teams[i];
                    if (team_id == BC_TEAM_NONE) team_id = rp->ship.team_id;
                    if (team_id == BC_TEAM_NONE) team_id = 0;

                    int gs = i > 0 ? i - 1 : 0;
                    bc_ship_init(&rp->ship, rcls, rp->respawn_class,
                                 bc_make_ship_id(gs), (u8)i, team_id);
                    bc_ship_shuffle_clocks(&rp->ship);
                    f32 spawn_x = (f32)(rand() % 4001) - 2000.0f;
                    f32 spawn_y = (f32)(rand() % 1001) - 500.0f;
                    f32 spawn_z = (f32)(rand() % 4001) - 2000.0f;
                    bc_ship_place(&rp->ship, spawn_x, spawn_y, spawn_z);
                    rp->class_index = rp->respawn_class;
                    rp->has_ship = true;
                    bc_updates_new_ship(i);
                    bc_ship_assign_subsystem_ids(&rp->ship, rcls);

                    /* Build respawn ObjCreateTeam by patching the cached
                     * initial-spawn payload with the new position.  This
                     * preserves the exact wire format the client originally
                     * sent (factory_class_id prefix, owner byte, species,
                     * name/set strings, subsystem state format), avoiding the
                     * crash that occurred when bc_ship_build_create_packet
                     * produced a different layout missing the factory_class_id.
                     *
                     * Fixed-header offsets:
                     *   0:     opcode  (0x03)
                     *   1:     owner_slot   (preserved from initial spawn)
                     *   2:     team_id
                     *   3-6:   factory_class_id  (0x00008008 for ships)
                     *   7-10:  object_id
                     *   11:    species_type
                     *   12-15: pos_x  (f32, little-endian)
                     *   16-19: pos_y
                     *   20-23: pos_z
                     */
                    u8 cpkt[sizeof(rp->spawn_payload)];
                    int clen = rp->spawn_len;
                    if (clen > (int)sizeof(cpkt)) clen = (int)sizeof(cpkt);
                    memcpy(cpkt, rp->spawn_payload, (size_t)clen);

                    /* Patch position */
                    {
                        u32 bx, by, bz;
                        memcpy(&bx, &rp->ship.pos.x, 4);
                        memcpy(&by, &rp->ship.pos.y, 4);
                        memcpy(&bz, &rp->ship.pos.z, 4);
                        cpkt[12] = (u8)(bx);        cpkt[13] = (u8)(bx >> 8);
                        cpkt[14] = (u8)(bx >> 16);  cpkt[15] = (u8)(bx >> 24);
                        cpkt[16] = (u8)(by);        cpkt[17] = (u8)(by >> 8);
                        cpkt[18] = (u8)(by >> 16);  cpkt[19] = (u8)(by >> 24);
                        cpkt[20] = (u8)(bz);        cpkt[21] = (u8)(bz >> 8);
                        cpkt[22] = (u8)(bz >> 16);  cpkt[23] = (u8)(bz >> 24);
                    }

                    /* Update cached spawn payload for late-joiners */
                    memcpy(rp->spawn_payload, cpkt, (size_t)clen);
                    rp->spawn_len = clen;

                    bc_send_to_all(cpkt, clen, true);
                    LOG_INFO("game", "slot=%d respawned as %s", i, rcls->name);
                }
            }

            bc_stel_part("us.respawn");

            /* A line that has been quiet gets the original's "nothing"; a busy one
             * gets nothing extra. A player's identity is told once, when it is learnt.
             * Those still joining too: a game leaves a server that is silent for
             * 45 s, and at a slow file check or the box for our file it hears
             * nothing else. */
            for (int i = 1; i < BC_MAX_PLAYERS; i++)
                if (g_peers.peers[i].state >= PEER_CHECKSUMMING)
                    bc_keep_line_alive(i, bc_ms_now());

            /* Flush all peer outboxes (skip slot 0 = dedi), then what they have not
             * acknowledged in time */
            for (int i = 1; i < BC_MAX_PLAYERS; i++) {
                if (g_peers.peers[i].state == PEER_EMPTY) continue;
                bc_flush_peer(i);
                bc_resend_overdue(i, now);
            }
            bc_door_tick(now);
            static u32 shots_saved;
            if (now - shots_saved >= 5000) {
                shots_saved = now;
                bc_shots_save();
            }
            if (bc_captains_tick(now))
                for (int i = 1; i < BC_MAX_PLAYERS; i++)
                    if (g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].captain)
                        bc_handle_peer_disconnect(i, false);
            bc_stel_part("us.flush");

            if (now - last_track >= BC_TRACK_INTERVAL_MS) {
                bc_track_all_peers();
                last_track = now;
            }

            bc_stel_ships();
            bc_stel_part("us.tell");
            u32 gap = now - last_tick;
            last_tick = now;
            /* That the server stood still, whatever it then sent: tests read this. */
            if (gap > 3u * BC_TICK_MS)
                LOG_DEBUG("tick", "Late tick: %u ms after the one before, begun %u ms ago",
                          (unsigned)gap, (unsigned)(bc_ms_now() - now));

            u64 took = bc_us_now() - began;
            /* Waiting on the disk, on another program, or working? */
            if (took > BC_TICK_MS * 1000u)
                LOG_INFO("tick", "Long tick: %u us, %u of them writing the log, "
                         "%u on the processor", (unsigned)took,
                         (unsigned)(bc_log_us() - began_log),
                         (unsigned)(bc_cpu_us() - began_cpu));
            bc_stel_tick_end((u32)took, gap * 1000u, (u32)(bc_log_us() - began_log),
                             (u32)(bc_cpu_us() - began_cpu));
            if (took > longest_tick) {
                longest_tick = took;
                LOG_DEBUG("tick", "longest so far %u us", (unsigned)took);
            }
            if (tick_report) {
                if (minute.ticks < TICKS_KEPT) tick_took[minute.ticks] = (u32)took;
                minute.ticks++;
                minute.sum += took;
                if (took > minute.longest) minute.longest = took;
                if (took > BC_TICK_MS * 1000u) minute.late++;
                if (minute.began && began - minute.began > minute.gap)
                    minute.gap = began - minute.began;
                minute.began = began;
                if (now - minute.since >= 60000u) {
                    u32 kept = minute.ticks < TICKS_KEPT ? minute.ticks : TICKS_KEPT;
                    qsort(tick_took, kept, sizeof(tick_took[0]), by_size);
                    LOG_INFO("tick", "Last minute: %u ticks, longest %u us, mean %u us, "
                             "%u over %u ms, longest gap %u us; half under %u us, "
                             "95%% under %u, 99%% under %u",
                             (unsigned)minute.ticks, (unsigned)minute.longest,
                             (unsigned)(minute.sum / minute.ticks), (unsigned)minute.late,
                             (unsigned)BC_TICK_MS, (unsigned)minute.gap,
                             (unsigned)tick_took[kept / 2], (unsigned)tick_took[kept * 95 / 100],
                             (unsigned)tick_took[kept * 99 / 100]);
                    report_held();
                    minute.ticks = minute.late = 0;
                    minute.longest = minute.sum = minute.gap = 0;
                    minute.since = now;
                }
            }
        }

        /* Don't burn CPU -- sleep 1ms between polls */
        loop_wait();
    }

    /* What is written stays queued until the players have been told: they come first. */
    u32 leaving = bc_ms_now();
    LOG_INFO("shutdown", "Shutting down...");
    bc_shots_save();

    /* Shut down modules before network teardown (shutdown callbacks may
     * fire events or send messages that need the network layer alive). */
    obc_module_loader_shutdown(&g_module_loader);
    obc_event_bus_shutdown();

    /* Log session summary before tearing down */
    bc_log_session_summary();

    /* Unregister from master servers (sends exit heartbeat) */
    bc_master_shutdown(&g_masters, &g_socket);

    /* Flush all pending outbox data before sending shutdown (skip slot 0 = dedi) */
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_peers.peers[i].state == PEER_EMPTY) continue;
        bc_flush_peer(i);
    }

    /* Tell the players, and stay until they have answered: a client that is told goes
     * back to its menu at once, one that is not stands still for 45 seconds. */
    {
        u32 start = bc_ms_now();
        bc_goodbye_start(start);
        while (!bc_goodbye_step(bc_ms_now()) &&
               bc_ms_now() - start < g_leave_limit_ms) {
            loop_wait();
        }
    }
    for (int i = 1; i < BC_MAX_PLAYERS; i++) bc_peers_remove(&g_peers, i);
    bc_captains_stop();
#ifdef _WIN32
    timeEndPeriod(1);
#endif

    /* Close all sockets */
    if (g_query_socket_open) {
        bc_socket_close(&g_query_socket);
        g_query_socket_open = false;
    }
    bc_rcon_stop();
    bc_socket_close(&g_socket);

    /* Release Winsock */
    bc_net_shutdown();

    /* The console handler stays: while a window closes it is running, waiting for the
     * end of this function, and taking it out then does not return until it has given
     * up, which is when Windows kills the program. */

    /* The players are gone; now what is queued gets written. A closing window gives 5 s
     * in all, and the writers share what is left of them. */
    if (g_leave_limit_ms == CLOSING_WINDOW_LIMIT_MS) {
        u32 gone = bc_ms_now() - leaving;
        bc_writer_leave_within(gone < CLOSING_DRAIN_MS ? CLOSING_DRAIN_MS - gone : 0);
    }
    bc_record_close();
    bc_track_close();
    unsigned long console_lost, file_lost;
    bc_log_dropped(&console_lost, &file_lost);
    if (console_lost + file_lost + bc_track_dropped() + bc_record_dropped())
        LOG_WARN("log", "Dropped in all: console %lu, log %lu, track %lu, recording %lu",
                 console_lost, file_lost, bc_track_dropped(), bc_record_dropped());

    LOG_INFO("shutdown", "Server stopped.");
    TEL("server.stop", -1, TEL_N("game_time", g_game_time));
    /* A closing console gives 5 s in all, of which the goodbyes may take 4. */
    bc_tel_stop(g_leave_limit_ms == CLOSING_WINDOW_LIMIT_MS ? 0 : 3000);
    if (bc_tel_dropped())
        LOG_WARN("telemetry", "%llu events were lost: the sink was full or unreachable",
                 (unsigned long long)bc_tel_dropped());
    bc_scripts_close();
    bc_log_shutdown();

#ifdef _WIN32
    /* Signal console handler that cleanup is done (unblocks CTRL_CLOSE_EVENT) */
    SetEvent(g_shutdown_done);
    CloseHandle(g_shutdown_done);
#endif
    return 0;
}
