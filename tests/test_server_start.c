/* ports: 29910-29917 */
/* The real server program, started on data that is whole, broken or ambiguous (OPS-02)
 * and with the file check on, off and on again (OPS-03). Run from the repository. */
#include "test_util.h"
#include "die_with_us.h"
#include "openbc/client_transport.h"
#include "openbc/cipher.h"
#include "openbc/net.h"
#include "openbc/json_parse.h"

#ifdef _WIN32
#  include <windows.h>
#  include <direct.h>
#  include <process.h>
#else
#  include <arpa/inet.h>
#  include <sys/stat.h>
#  include <sys/wait.h>
#  include <fcntl.h>
#  include <signal.h>
#  include <unistd.h>
#endif

#define STOCK "data/vanilla-1.1"
#define FIRST_PORT 29910    /* a case that starts a server takes this one */

static char g_server[1024];     /* the program under test, its whole path */
static char g_scratch[1024];    /* a folder of this run's own */
static char g_dir[1200];        /* the case's folder in it */
static char g_said[1 << 16];    /* what the server printed and logged */
static u16  g_port;

static void pause_ms(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

static void make_dir(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0777);
#endif
}

/* A path below the case's folder. */
static const char *in_case(const char *rest)
{
    static char path[2400];
    snprintf(path, sizeof(path), "%s/%s", g_dir, rest);
    return path;
}

static size_t read_file(const char *path, char *into, size_t room)
{
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(into, 1, room - 1, f) : 0;
    if (f) fclose(f);
    into[n] = '\0';
    return n;
}

static void write_file(const char *path, const char *text, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }
    fwrite(text, 1, n, f);
    fclose(f);
}

static void copy_file(const char *from, const char *to)
{
    static char text[1 << 20];
    FILE *f = fopen(from, "rb");
    if (!f) return;                 /* hull.json is not there for every ship */
    size_t n = fread(text, 1, sizeof(text), f);
    fclose(f);
    write_file(to, text, n);
}

/* The files of one list of the stock manifest, copied to data/<set> of the case. */
static void copy_list(const json_value_t *manifest, const char *list, const char *set,
                      const char *const *files, int count)
{
    const json_value_t *names = json_get(manifest, list);
    char from[512], to[2400];
    snprintf(to, sizeof(to), "%s/data/%s/%s", g_dir, set, list);
    make_dir(to);
    for (size_t i = 0; names && i < json_array_len(names); i++) {
        const char *name = json_string(json_array_get(names, i));
        if (count > 1) {
            snprintf(to, sizeof(to), "%s/data/%s/%s/%s", g_dir, set, list, name);
            make_dir(to);
        }
        for (int k = 0; k < count; k++) {
            snprintf(from, sizeof(from), STOCK "/%s/%s%s", list, name, files[k]);
            snprintf(to, sizeof(to), "%s/data/%s/%s/%s%s", g_dir, set, list, name,
                     files[k]);
            copy_file(from, to);
        }
    }
}

static void copy_data(const char *set)
{
    static const char *const SHIP[] = { "/ship.json", "/subsystems.json",
                                        "/serialization.json", "/power.json",
                                        "/hull.json" };
    static const char *const ONE[] = { ".json" };
    static char text[1 << 16];
    char to[2400];
    read_file(STOCK "/manifest.json", text, sizeof(text));
    json_value_t *manifest = json_parse(text);
    if (!manifest) { fprintf(stderr, "run this from the repository\n"); exit(1); }
    snprintf(to, sizeof(to), "data/%s", set);
    make_dir(in_case(to));
    snprintf(to, sizeof(to), "data/%s/manifest.json", set);
    copy_file(STOCK "/manifest.json", in_case(to));
    copy_list(manifest, "ships", set, SHIP, 5);
    copy_list(manifest, "projectiles", set, ONE, 1);
    copy_list(manifest, "maps", set, ONE, 1);
    copy_list(manifest, "gamemodes", set, ONE, 1);
    json_free(manifest);
}

/* A new folder for a case: the stock data and file list, as a server's folder has them. */
static void new_case(const char *name)
{
    snprintf(g_dir, sizeof(g_dir), "%s/%s", g_scratch, name);
    make_dir(g_dir);
    make_dir(in_case("data"));
    make_dir(in_case("manifests"));
    copy_file("manifests/vanilla-1.1.json", in_case("manifests/vanilla-1.1.json"));
    copy_data("vanilla-1.1");
}

static void take_away(const char *rest)
{
    if (remove(in_case(rest)) != 0) {
        fprintf(stderr, "no %s to take away\n", rest);
        exit(1);
    }
}

/* --- The program --- */

typedef struct {
#ifdef _WIN32
    PROCESS_INFORMATION pi;
#else
    pid_t pid;
#endif
    int ended;                  /* 0: running; else 1, and code is its exit code */
    int code;
} server_t;

/* Starts it in the case's folder, with "--a --b" split at the spaces. */
static void start_server(server_t *s, const char *args)
{
    char port[16], out[2400];
    memset(s, 0, sizeof(*s));
    snprintf(port, sizeof(port), "%u", g_port);
    remove(in_case("out.txt"));
    remove(in_case("server.log"));
    snprintf(out, sizeof(out), "%s", in_case("out.txt"));
#ifdef _WIN32
    char cmd[2400];
    snprintf(cmd, sizeof(cmd), "\"%s\" --no-master --no-lan --bind 127.0.0.1 -p %s "
             "-vv --log-file server.log %s", g_server, port, args);
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE file = CreateFileA(out, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = file;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, g_dir,
                        &si, &s->pi)) {
        fprintf(stderr, "cannot start %s\n", g_server);
        exit(1);
    }
    CloseHandle(file);
#else
    static char words[1024];
    const char *argv[32] = { g_server, "--no-master", "--no-lan", "--bind", "127.0.0.1",
                             "-p", port, "-vv", "--log-file", "server.log" };
    int n = 10;
    snprintf(words, sizeof(words), "%s", args);
    for (char *w = strtok(words, " "); w && n < 31; w = strtok(NULL, " ")) argv[n++] = w;
    s->pid = fork();
    if (s->pid == 0) {
        int fd = open(out, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd < 0 || chdir(g_dir) != 0) _exit(127);
        dup2(fd, 1);
        dup2(fd, 2);
        execv(g_server, (char *const *)argv);
        _exit(127);
    }
    bc_test_watch_child(s->pid);
#endif
}

static int has_ended(server_t *s)
{
    if (s->ended) return 1;
#ifdef _WIN32
    DWORD code = 0;
    if (WaitForSingleObject(s->pi.hProcess, 0) != WAIT_OBJECT_0) return 0;
    GetExitCodeProcess(s->pi.hProcess, &code);
    s->code = (int)code;
#else
    int status = 0;
    if (waitpid(s->pid, &status, WNOHANG) != s->pid) return 0;
    s->code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    return s->ended = 1;
}

static void stop_server(server_t *s)
{
    if (!has_ended(s)) {
#ifdef _WIN32
        TerminateProcess(s->pi.hProcess, 0);
        WaitForSingleObject(s->pi.hProcess, 5000);
#else
        kill(s->pid, SIGKILL);
        waitpid(s->pid, NULL, 0);
#endif
    }
#ifdef _WIN32
    CloseHandle(s->pi.hProcess);
    CloseHandle(s->pi.hThread);
#endif
}

static void hear(void)
{
    size_t n = read_file(in_case("out.txt"), g_said, sizeof(g_said) / 2);
    read_file(in_case("server.log"), g_said + n, sizeof(g_said) - n);
}

static bool said(const char *what) { return strstr(g_said, what) != NULL; }

/* Waits until it says that, or ends, or half a minute is over. */
static bool wait_for(server_t *s, const char *what)
{
    for (int i = 0; i < 600; i++) {
        int ended = has_ended(s);
        hear();
        if (said(what)) return true;
        if (ended) break;
        pause_ms(50);
    }
    return false;
}

#define UP "Damage authority:"       /* the last of what it says as it starts */

/* A start that must go through, with what it says. The server is stopped again. */
static bool starts(const char *args)
{
    server_t s;
    start_server(&s, args);
    bool up = wait_for(&s, UP) && !has_ended(&s);
    stop_server(&s);
    if (!up) printf("\n    did not start:\n%s\n", g_said);
    return up;
}

/* A start that must be refused: it ends by itself, and not well. */
static bool refuses(const char *args)
{
    server_t s;
    start_server(&s, args);
    bool up = wait_for(&s, UP);
    for (int i = 0; i < 200 && !up && !has_ended(&s); i++) pause_ms(50);
    bool refused = !up && has_ended(&s) && s.code != 0;
    hear();
    stop_server(&s);
    if (!refused) printf("\n    was not refused:\n%s\n", g_said);
    return refused;
}

/* --- OPS-02: the data --- */

TEST(whole_data_is_loaded_and_counted)
{
    new_case("whole");
    ASSERT(starts(""));
    ASSERT(said("Ship registry loaded: 26 ships, 15 projectiles from data/vanilla-1.1"));
    ASSERT(said("Damage authority: server (26 ships, 15 projectiles)"));
}

TEST(everything_missing_is_refused_and_named_at_once)
{
    static const char *const GONE[] = {
        "data/vanilla-1.1/ships/galaxy/ship.json",
        "data/vanilla-1.1/ships/akira/subsystems.json",
        "data/vanilla-1.1/ships/nebula/serialization.json",
        "data/vanilla-1.1/ships/vorcha/power.json",
        "data/vanilla-1.1/projectiles/photontorpedo.json",
        "data/vanilla-1.1/maps/system-8-1.json",
        "data/vanilla-1.1/gamemodes/deathmatch.json",
    };
    new_case("missing");
    for (size_t i = 0; i < sizeof(GONE) / sizeof(GONE[0]); i++) take_away(GONE[i]);
    ASSERT(refuses(""));
    for (size_t i = 0; i < sizeof(GONE) / sizeof(GONE[0]); i++) ASSERT(said(GONE[i]));
    ASSERT(!said("Ship registry loaded"));
}

TEST(a_file_that_is_not_what_it_should_be_is_refused)
{
    new_case("broken");
    write_file(in_case("data/vanilla-1.1/ships/galaxy/subsystems.json"), "{}", 2);
    ASSERT(refuses(""));
    ASSERT(said("ships/galaxy/subsystems.json"));
    copy_file(STOCK "/ships/galaxy/subsystems.json",
              in_case("data/vanilla-1.1/ships/galaxy/subsystems.json"));
    write_file(in_case("data/vanilla-1.1/ships/galaxy/ship.json"), "{\"name\": \"Gal", 13);
    ASSERT(refuses(""));
    ASSERT(said("ships/galaxy/ship.json: not JSON"));
}

TEST(data_that_lists_less_starts_and_says_how_much)
{
    /* As a mod's data does: what it does not have, it does not list. */
    static const char LESS[] = "{\"version\":\"vanilla-1.1\",\"ships\":[\"galaxy\"],"
                               "\"projectiles\":[\"photontorpedo\"]}";
    new_case("less");
    write_file(in_case("data/vanilla-1.1/manifest.json"), LESS, sizeof(LESS) - 1);
    ASSERT(starts(""));
    ASSERT(said("Damage authority: server (1 ships, 1 projectiles)"));
}

TEST(two_sets_of_data_are_refused_until_one_is_named)
{
    new_case("two");
    copy_data("other");
    ASSERT(refuses(""));
    ASSERT(said("Several sets of ship data in data/: choose one with --data"));
    ASSERT(starts("--data data/other"));
    ASSERT(said("26 ships, 15 projectiles from data/other"));
}

TEST(no_data_and_the_wrong_folder_are_refused)
{
    new_case("none");
    ASSERT(refuses("--data data/nothing"));
    ASSERT(said("Failed to load ship registry: data/nothing"));
    snprintf(g_dir, sizeof(g_dir), "%s/bare", g_scratch);
    make_dir(g_dir);
    make_dir(in_case("manifests"));
    copy_file("manifests/vanilla-1.1.json", in_case("manifests/vanilla-1.1.json"));
    ASSERT(refuses(""));
    ASSERT(said("No ship data"));
    write_file(in_case("empty.json"), "{}", 2);
    ASSERT(refuses("--data empty.json"));
    ASSERT(said("has no ships"));
}

TEST(more_than_there_is_room_for_is_refused)
{
    static char text[1 << 16];
    new_case("many");
    int n = snprintf(text, sizeof(text), "{\"version\":\"vanilla-1.1\",\"ships\":[\"akira\"");
    for (int i = 0; i < 300; i++)
        n += snprintf(text + n, sizeof(text) - (size_t)n, ",\"akira\"");
    n += snprintf(text + n, sizeof(text) - (size_t)n, "]}");
    write_file(in_case("data/vanilla-1.1/manifest.json"), text, (size_t)n);
    ASSERT(refuses(""));
    ASSERT(said("301 ships, and there is room for 255"));
}

/* --- OPS-03: the file check --- */

static void send_as_a_game(bc_socket_t *sock, const bc_addr_t *to, u8 *pkt, int len)
{
    alby_cipher_encrypt(pkt, (size_t)len);
    bc_socket_send(sock, to, pkt, len);
}

/* A player whose first file answer is of another version of the game: the server's
 * words about it, from its log. */
static bool answer_wrongly(server_t *s, const char *expect)
{
    bc_socket_t sock;
    if (!bc_socket_open(&sock, 0)) return false;
    bc_addr_t to, from;
    to.ip = htonl(0x7F000001);
    to.port = htons(g_port);
    u8 pkt[512], msg[256], in[2048];
    int len = bc_client_build_connect(pkt, sizeof(pkt), htonl(0x7F000001));
    send_as_a_game(&sock, &to, pkt, len);
    for (int i = 0; i < 100 && bc_socket_recv(&sock, &from, in, sizeof(in)) <= 0; i++)
        pause_ms(50);
    len = bc_client_build_keepalive_name(pkt, sizeof(pkt), 0, htonl(0x7F000001), "Wrong");
    send_as_a_game(&sock, &to, pkt, len);
    int mlen = bc_client_build_checksum_resp(msg, sizeof(msg), 0, 1, 1, NULL, 0);
    len = bc_client_build_reliable(pkt, sizeof(pkt), 0, msg, mlen, 0);
    send_as_a_game(&sock, &to, pkt, len);
    bool heard = wait_for(s, expect);
    bc_socket_close(&sock);
    return heard;
}

static bool checked(const char *args)
{
    server_t s;
    start_server(&s, args);
    bool ok = wait_for(&s, UP) && said("Checksum validation: on") &&
              answer_wrongly(&s, "slot=1 refused:");
    stop_server(&s);
    if (!ok) printf("\n    not checked:\n%s\n", g_said);
    return ok;
}

TEST(the_check_is_on_off_when_asked_and_on_again_after)
{
    server_t s;
    new_case("check");
    ASSERT(checked(""));

    start_server(&s, "--no-checksum");
    bool off = wait_for(&s, UP) && said("Checksum validation: off (--no-checksum)") &&
               answer_wrongly(&s, "round 0 accepted (permissive") && !said("refused:");
    stop_server(&s);      /* before any ASSERT can leave the case with it running */
    ASSERT(off);

    /* The same folder, started as before: nothing of the private start stayed. */
    ASSERT(checked(""));
}

/* OPS-02: a list that names two of the five folders starts, and says which go unchecked. */
TEST(a_list_of_two_folders_is_called_partial_in_the_banner)
{
    static const char TWO[] =
        "{\"version_string\":\"60\",\"version_string_hash\":\"0x7E0CE243\",\"directories\":["
        "{\"index\":0,\"path\":\"scripts\",\"filter\":\"App.pyc\",\"recursive\":false,"
        "\"dir_name_hash\":\"0x4DAFCB2F\",\"files\":[{\"filename\":\"App.pyc\","
        "\"name_hash\":\"0x373EB677\",\"content_hash\":\"0x09555159\"}],\"subdirs\":[]},"
        "{\"index\":1,\"path\":\"scripts\",\"filter\":\"Autoexec.pyc\",\"recursive\":false,"
        "\"dir_name_hash\":\"0x4DAFCB2F\",\"files\":[{\"filename\":\"Autoexec.pyc\","
        "\"name_hash\":\"0x373EB677\",\"content_hash\":\"0x09555159\"}],\"subdirs\":[]}]}";
    new_case("partial");
    write_file(in_case("manifests/vanilla-1.1.json"), TWO, sizeof(TWO) - 1);
    ASSERT(starts(""));
    ASSERT(said("Checksum validation: partial, not checked: "
                "scripts/ships, scripts/mainmenu, scripts/Multiplayer"));
    ASSERT(!said("Checksum validation: on"));
}

static void find_server(const char *self)
{
    char here[1000], full[4096];           /* realpath wants PATH_MAX */
#ifdef _WIN32
    if (!_fullpath(full, self, 1024)) exit(1);
    for (char *p = full; *p; p++) if (*p == '\\') *p = '/';
    const char *ext = ".exe";
    const int pid = _getpid();
#else
    if (!realpath(self, full)) exit(1);
    const char *ext = "";
    const int pid = (int)getpid();
#endif
    char *slash = strrchr(full, '/');
    if (!slash) exit(1);
    *slash = '\0';
    snprintf(here, sizeof(here), "%.999s", full);
    snprintf(g_server, sizeof(g_server), "%s/../openbc-server%s", here, ext);
    snprintf(g_scratch, sizeof(g_scratch), "%s/start-%d", here, pid);
    g_port = FIRST_PORT;
    make_dir(g_scratch);
}

int main(int argc, char **argv)
{
    (void)argc;
    bc_test_take_children_with_us();
    bc_net_init();
    find_server(argv[0]);

    RUN(whole_data_is_loaded_and_counted);
    RUN(everything_missing_is_refused_and_named_at_once);
    RUN(a_file_that_is_not_what_it_should_be_is_refused);
    RUN(data_that_lists_less_starts_and_says_how_much);
    RUN(two_sets_of_data_are_refused_until_one_is_named);
    RUN(no_data_and_the_wrong_folder_are_refused);
    RUN(more_than_there_is_room_for_is_refused);
    RUN(the_check_is_on_off_when_asked_and_on_again_after);
    RUN(a_list_of_two_folders_is_called_partial_in_the_banner);

    bc_net_shutdown();
    printf("\n%d/%d tests passed\n", test_pass, test_count);
    if (test_count == 0) {
        printf("FAIL: no test case ran (OBC_TEST_FILTER)\n");
        return 1;
    }
    return test_fail ? 1 : 0;
}
