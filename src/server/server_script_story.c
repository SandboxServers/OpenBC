#include "server_script_inside.h"

#include "openbc/game_builders.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "script/pyrun.h"
#include "openbc/log.h"
#include "openbc/movement.h"

#include <math.h>
#include <stdio.h>

/* What a story mission has and a multiplayer mission does not: sequences, lines, goals and
 * cutscenes. A sequence is a list of ours, gone through by the server's clock. What it shows
 * is sent to the players, whose own game has the words, the voice and the camera.
 * A mission of a multiplayer mode has of all this only one thing: it calls itself later. */

enum { MANY_ACTIONS = 1024, MANY_NAMES = 64, MANY_DATABASES = 16, MANY_EVENTS = 64,
       MANY_ARGS = 6, STARTS_A_TICK = 32,
       MANY_PLACES = 192, MANY_REGIONS = 160, MANY_GOALS = 16 };
#define STEPS_A_TICK 100000u        /* what starts its script actions in a tick, together */
#define LINE_TAKES 4.0f             /* seconds; a voice's length is not the server's to know */
#define ANSWER_WITHIN 60.0f         /* an action that is to say when it is done, and does not */

/* The message: [type][kind][count], then as many of [length][text] */
#define MSG_STORY 0x60
enum { TELL_LINE = 1, TELL_GOAL_ADD, TELL_GOAL_DONE, TELL_CUTSCENE, TELL_CUTSCENE_END, TELL_WORDS };

typedef enum { FREE_SLOT, BUILT, PENDING, DUE, RUNNING, DONE } state_t;
typedef enum { A_SEQUENCE, A_SCRIPT, A_LINE, A_NOTHING, A_WARP } kind_t;

typedef struct {
    u8 state, kind;
    u32 number;                     /* a handle's: another one after the slot was used again */
    i32 parent, after, last;        /* numbers, 0: none */
    f32 delay, at;                  /* at: when it is due, or has taken its time */
    py_val module, function, args[MANY_ARGS];
    int count;
    char line[64], speaker[32], database[96];
    bool queued;                    /* one of those that play one after another */
    char group[24];                 /* the name it was registered under, to be ended by */
    f32 delay_warp;                 /* how long its warp takes */
    i32 ship;                       /* the one that warps; module and place: line and database */
} action;

typedef struct { u32 action; py_val event; } waiting_event;

static struct {
    bool on;
    py_vm *vm;
    char own[96];                   /* the mission's module */
    int used;                       /* so many of the actions are not free */
    u32 numbers, steps, queued;     /* queued: the last of those that play one after another */
    action actions[MANY_ACTIONS];
    char names[MANY_NAMES][32];
    char databases[MANY_DATABASES][96];
    waiting_event events[MANY_EVENTS];
    bool broken, said;
    i32 lead;                       /* the player whose ship is "the player" */
    i32 named;                      /* the ship that is called "player" */
    int place;                      /* where the players are, as the lead's ship last arrived */
    char home[24];                  /* the region of place 0, as the mission names it */
    bool starting;                  /* its Initialize runs and has made no player yet */
    int mission_text;               /* the mission's own text file: one more than its number */
    u32 left_out;                   /* a bit for each of LEFT_OUT that has been said */
    char region[24];                /* the players': where their ship is made; else the map's */
    /* What still holds, for who joins later: by name, as it could be saved. */
    char goals[MANY_GOALS][64], watched[64];
    bool marked[MANY_REGIONS];      /* a region whose own markers have been read */
} g_s;

static action *of_number(u32 number)
{
    action *a = &g_s.actions[number % MANY_ACTIONS];
    return number && a->state != FREE_SLOT && a->number == number ? a : NULL;
}

/* --- what the players are told --- */

/* slot 0: everybody */
static void tell_to(int slot, u8 kind, int count, const char *a, const char *b, const char *c)
{
    const char *const text[3] = { a, b, c };
    u8 msg[3 + 3 * 256];
    int len = 3;
    msg[0] = MSG_STORY;
    msg[1] = kind;
    msg[2] = (u8)count;
    for (int i = 0; i < count && i < 3; i++) {
        const size_t n = strnlen(text[i], 255);
        msg[len++] = (u8)n;
        memcpy(msg + len, text[i], n);
        len += (int)n;
    }
    if (slot) bc_queue_reliable(slot, msg, len);
    else bc_send_to_all(msg, len, true);
}
static void tell(u8 kind, int count, const char *a, const char *b, const char *c)
{
    tell_to(0, kind, count, a, b, c);
}

void bc_script_story_joined(int slot)
{
    if (!g_s.on || g_s.broken || slot <= 0) return;
    for (int i = 0; i < MANY_GOALS; i++)
        if (g_s.goals[i][0]) tell_to(slot, TELL_GOAL_ADD, 2, "", g_s.goals[i], "");
    if (g_s.watched[0]) tell_to(slot, TELL_CUTSCENE, 1, g_s.watched, "", "");
}

static int goal_at(const char *name)
{
    for (int i = 0; i < MANY_GOALS; i++)
        if (!strncmp(g_s.goals[i], name, sizeof(g_s.goals[0]) - 1)) return i;
    return -1;
}

/* A story that needs what the server does not have stops, by name: it never goes on as
 * if that had happened. */
void bc_script_story_failed(const char *what)
{
    char said[256];
    if (!g_s.on || g_s.broken) return;
    g_s.broken = true;
    LOG_ERROR("script", "The story cannot go on, the server does not have what it needs: %s", what);
    snprintf(said, sizeof(said), "This mission cannot go on. The server lacks: %.180s", what);
    tell(TELL_WORDS, 1, said, "", "");
    bc_end_round(BC_END_REASON_OVER, "story");
}

/* One region is where the players are: the map's. The others are only names, and no ship is
 * made in them. Places are kept by their region's name and their own, so they can be saved. */
typedef struct {
    char region[24], name[40];
    bc_vec3_t pos, fwd, up;
} place_t;
static place_t g_places[MANY_PLACES];
static char g_regions[MANY_REGIONS][24];
static int g_place_count, g_region_count;

/* --- "the player": the lead captain's ship --- */

/* The lead stays while connected; after that whoever has been here longest. While the lead
 * has no ship, another captain's stands in. NULL: no captain has one. */
static const bc_script_ship_t *choose_ship(void)
{
    const bc_script_ship_t *lead = NULL, *stands_in = NULL, *next = NULL;
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        if (s->state == FREE || s->player <= 0 || g_peers.peers[s->slot].state < PEER_IN_GAME)
            continue;
        if (s->player == g_s.lead && (!lead || s->state == HERE)) lead = s;
        if (s->state == HERE && (!stands_in || g_peers.peers[s->slot].arrived <
                                 g_peers.peers[stands_in->slot].arrived))
            stands_in = s;
        if (!next || g_peers.peers[s->slot].arrived < g_peers.peers[next->slot].arrived) next = s;
    }
    if (!lead) {
        const bc_script_ship_t *chosen = stands_in ? stands_in : next;
        if (!chosen) return NULL;
        g_s.lead = chosen->player;
        LOG_INFO("script", "%s is now the lead captain", g_peers.peers[chosen->slot].name);
        return chosen;
    }
    return lead->state == HERE || !stands_in ? lead : stands_in;
}

/* The mission's scripts know it as "player"; the one that was is its captain's again. */
static const bc_script_ship_t *players_ship(void)
{
    const bc_script_ship_t *s = choose_ship();
    if (!s || s->id == g_s.named) return s;
    bc_script_ship_t *was = bc_script_ship_by_id(g_s.named);
    if (was && was->player > 0) snprintf(was->name, sizeof(was->name), "%s", g_peers.peers[was->slot].name);
    bc_script_ship_t *now = bc_script_ship_by_id(s->id);
    if (now) snprintf(now->name, sizeof(now->name), "player");
    g_s.named = s->id;
    return s;
}

/* A mission that finds a player before it made one takes it that the mission before it
 * left one there, and waits for a warp instead of opening. */
FN(get_player) { IDLE; return g_s.starting ? py_none() : bc_script_a_ship(vm, players_ship()); }
void bc_script_story_starting(bool starting) { g_s.starting = starting && g_s.on; }

/* --- actions --- */

static py_val action_attr(py_vm *vm, py_val self, const char *name);
static const py_type ACTION = { "TGSequence", action_attr };

static py_val handle_of(py_vm *vm, const action *a)
{
    return py_host_obj(vm, &ACTION, a ? (i32)a->number : 0, 0);
}
static action *self_of(py_val self) { return of_number((u32)py_host_id(self)); }
static action *arg_action(const py_val *arg, int n, int i)
{
    return i < n && py_host_type(arg[i]) == &ACTION ? self_of(arg[i]) : NULL;
}

static void away(u32 number);
static action *new_action(kind_t kind)
{
    for (u32 tried = 0; tried < MANY_ACTIONS; tried++) {
        const u32 number = ++g_s.numbers ? g_s.numbers : ++g_s.numbers;
        action *a = &g_s.actions[number % MANY_ACTIONS];
        if (a->state != FREE_SLOT) continue;
        memset(a, 0, sizeof(*a));
        a->state = BUILT;
        a->kind = (u8)kind;
        a->number = number;
        g_s.used++;
        return a;
    }
    /* A server of a mode runs for days: there, the oldest that was made and never played makes room. */
    const action *oldest = NULL;
    for (int i = 0; i < MANY_ACTIONS && !g_s.on; i++) {
        const action *a = &g_s.actions[i];
        if (a->state == BUILT && !a->parent && (!oldest || g_s.numbers - a->number > g_s.numbers - oldest->number))
            oldest = a;
    }
    if (oldest) {
        away(oldest->number);
        return new_action(kind);
    }
    bc_script_story_failed("room for more actions that are not over");
    return NULL;
}

/* It is part of that sequence from now on, `after` that one of it (NULL: from its start). */
static void add_to(action *sequence, action *what, const action *after, f32 delay)
{
    if (!sequence || !what || sequence == what || sequence->kind != A_SEQUENCE ||
        what->state != BUILT || what->parent) return;
    for (const action *up = sequence; up; up = of_number((u32)up->parent))
        if (up == what) return;                     /* a sequence inside itself */
    what->parent = (i32)sequence->number;
    what->after = after ? (i32)after->number : 0;
    what->delay = delay;
    sequence->last = (i32)what->number;
    if (sequence->state == RUNNING) what->state = PENDING;
}

FN(append_action)
{
    action *s = self_of(self);
    if (s) add_to(s, arg_action(arg, n, 0), of_number((u32)s->last), real(arg, n, 1));
    (void)vm;
    return py_none();
}
FN(add_action)
{
    (void)vm;
    add_to(self_of(self), arg_action(arg, n, 0), arg_action(arg, n, 1), real(arg, n, 2));
    return py_none();
}
FN(play)
{
    IDLE;
    action *a = self_of(self);
    if (a && a->state == BUILT && !a->parent) a->state = PENDING;
    return py_none();
}
static void said_done(const action *a);
/* A step of the script's own is over, told from outside the tick: whoever waits hears of it now,
 * as the tick finds it over already. */
static void finish_step(action *a)
{
    if (!a || a->state != RUNNING || a->kind != A_SCRIPT) return;
    a->state = DONE;
    if (!g_s.broken) said_done(a);
}
FN(completed)
{
    IDLE;
    finish_step(self_of(self));
    return py_none();
}
FN(add_completed_event)
{
    const action *a = g_s.on ? self_of(self) : NULL;
    int i = 0;
    while (i < MANY_EVENTS && g_s.events[i].action) i++;
    if (a && n && i < MANY_EVENTS)
        g_s.events[i] = (waiting_event){ .action = a->number, .event = arg[0] };
    else if (a && n)
        bc_script_story_failed("room for more events that wait for an action");
    (void)vm;
    return py_none();
}
FN(nothing_to_do) { IDLE; return py_none(); }
FN(object_id) { IDLE; return py_int(py_host_id(self)); }

#define MOST_WARP_SECONDS 60.0f
/* WarpSequence_Create(ship, set's module, seconds, placement) */
FN(new_warp)
{
    (void)self;
    const bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    if (!s) return n ? nothing() : py_none();
    action *a = new_action(A_WARP);
    if (a) {
        a->ship = s->id;
        snprintf(a->database, sizeof(a->database), "%s", n > 1 ? py_text(arg[1]) : "");
        /* it goes to the players' games: a real number of seconds, and no ship stays in warp for ever */
        const double seconds = n > 2 ? py_number(arg[2], 5.0) : 5.0;
        a->delay_warp = !(seconds >= 0.0) ? 5.0f : seconds > MOST_WARP_SECONDS ? MOST_WARP_SECONDS
                                                                              : (f32)seconds;
        snprintf(a->line, sizeof(a->line), "%s", n > 3 && arg[3].kind == PY_STR ? py_text(arg[3]) : "");
    }
    return handle_of(vm, a);
}
/* warp.AddActionAfterWarp(action, delay): it starts once the ship has arrived */
FN(after_warp)
{
    (void)vm;
    const action *warp = self_of(self);
    action *a = arg_action(arg, n, 0);
    if (warp && warp->kind == A_WARP && a && a->state == BUILT && !a->parent) {
        a->after = (i32)warp->number;
        a->delay = real(arg, n, 1);
        a->state = PENDING;
    }
    return py_none();
}
static py_val action_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "AppendAction", append_action }, { "AddAction", add_action }, { "Play", play },
        { "Completed", completed }, { "AddCompletedEvent", add_completed_event },
        { "SetSkippable", nothing_to_do }, { "Skippable", nothing_to_do },
        { "SetUseRealTime", nothing_to_do }, { "SetDestroyOnCompletion", nothing_to_do },
        { "GetObjID", object_id }, { "AddActionAfterWarp", after_warp },
        { "SetEventDestination", nothing_to_do },
    };
    const py_val v = FIND(LIST);
    return v.kind || g_s.on || name[0] == '_' ? v : py_native_named(vm, "of a scene", nothing_to_do, py_none());
}

FN(new_sequence) { IDLE; return handle_of(vm, new_action(A_SEQUENCE)); }

static py_val database_attr(py_vm *vm, py_val self, const char *name);
static const py_type DATABASE;
static py_val character_attr(py_vm *vm, py_val self, const char *name);
static const py_type CHARACTER;

/* MissionLib.SubtitledLine(database, line, set, who): a step that says a line */
static void a_subtitled_line(action *a, const py_val *arg, int n)
{
    const i32 from = py_host_type(arg[0]) == &DATABASE ? py_host_id(arg[0]) : -1;
    a->kind = A_LINE;
    snprintf(a->line, sizeof(a->line), "%s", py_text(arg[1]));
    if (n > 3 && arg[3].kind == PY_STR) snprintf(a->speaker, sizeof(a->speaker), "%s", py_text(arg[3]));
    if (from >= 0 && from < MANY_DATABASES) memcpy(a->database, g_s.databases[from], sizeof(a->database));
}

/* TGScriptAction_Create(module, function, what else the function gets) */
FN(new_script_action)
{
    (void)self;
    action *a = new_action(A_SCRIPT);
    /* Of a mode only its own functions: the others move a camera nobody looks through. */
    if (a && !g_s.on && (n < 2 || strcmp(py_text(arg[0]), g_s.own))) a->kind = A_NOTHING;
    else if (a && n >= 2) {
        a->module = arg[0];
        a->function = arg[1];
        for (int i = 2; i < n && a->count < MANY_ARGS; i++) a->args[a->count++] = arg[i];
        if (n > 3 && !strcmp(py_text(a->module), "MissionLib") && !strcmp(py_text(a->function), "SubtitledLine"))
            a_subtitled_line(a, arg + 2, n - 2);
    }
    return handle_of(vm, a);
}

/* --- who speaks, and from which of the game's text files --- */

FN(say_line)
{
    (void)vm;
    const i32 who = py_host_id(self), from = n && py_host_type(arg[0]) == &DATABASE ? py_host_id(arg[0]) : -1;
    if (n > 1 && who >= 0 && who < MANY_NAMES)
        tell(TELL_LINE, 3, from >= 0 && from < MANY_DATABASES ? g_s.databases[from] : "", py_text(arg[1]),
             g_s.names[who]);
    return py_none();
}
/* No bridge officer has a menu here: what a script hangs on one comes to nothing. */
FN(no_menu) { IDLE; bc_script_story_left_out(STORY_ORDERS); return bc_script_for_the_eye(vm); }
/* Nor is one ever spoken to. */
FN(no_orders) { IDLE; bc_script_story_left_out(STORY_ORDERS); return py_none(); }
static py_val character_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "SayLine", say_line },
        { "GetObjID", object_id }, { "SetLocation", nothing_to_do },       /* for the eye */
        { "SetCharacterName", nothing_to_do }, { "GetMenu", no_menu }, { "SetMenu", nothing_to_do },
        { "SetHidden", nothing_to_do },
        { "AddPythonFuncHandlerForInstance", no_orders }, { "RemoveHandlerForInstance", no_orders },
    };
    return FIND(LIST);
}
static const py_type CHARACTER = { "CharacterClass", character_attr };

static int name_number(char *list, int many, size_t room, const char *name)
{
    for (int i = 0; i < many; i++) {
        char *at = list + (size_t)i * room;
        if (!*at) snprintf(at, room, "%s", name);
        if (!strncmp(at, name, room - 1)) return i;
    }
    bc_script_story_failed("room for more speakers or text files");
    return -1;
}

FN(get_character)
{
    (void)self;
    const int i = n > 1 ? name_number(g_s.names[0], MANY_NAMES, sizeof(g_s.names[0]),
                                      py_text(arg[1])) : -1;
    return i < 0 ? py_none() : py_host_obj(vm, &CHARACTER, i, 0);
}

/* Bridge.BridgeUtils, where a mission goes on to use what it was given: an officer by their
 * station, and the warp button, whose course is a player's own and not known here. */
FN(officer)
{
    IDLE;
    const int i = n ? name_number(g_s.names[0], MANY_NAMES, sizeof(g_s.names[0]), py_text(arg[0])) : -1;
    return i < 0 ? py_none() : py_host_obj(vm, &CHARACTER, i, 0);
}
static py_val button_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetDestination", nothing_to_do }, { "AddPythonFuncHandlerForInstance", no_orders },
                                  { "RemoveHandlerForInstance", no_orders } };
    return FIND(LIST);
}
static const py_type WARP_BUTTON = { "STWarpButton", button_attr };
FN(warp_button) { IDLE; return py_host_obj(vm, &WARP_BUTTON, 0, 0); }
py_val bc_script_story_bridge(py_vm *vm, const char *name)
{
    static const entry LIST[] = { { "GetBridgeCharacter", officer }, { "GetWarpButton", warp_button } };
    py_val self = py_none();
    if (!g_s.on) return nothing();
    return FIND(LIST);
}

#define AT_SAY_LINE 1
static py_val kinds_of_character_action(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self;
    if (name[0] != 'A' || name[1] != 'T' || name[2] != '_') return nothing();
    return py_int(!strncmp(name, "AT_SAY_LINE", 11) || !strcmp(name, "AT_SPEAK_LINE") ? AT_SAY_LINE : 0);
}
static const py_type CHARACTER_ACTION = { "CharacterAction", kinds_of_character_action };

static py_val database_attr(py_vm *vm, py_val self, const char *name);
static const py_type DATABASE = { "TGLocalizationDatabase", database_attr };
FN(its_name) { IDLE; return n ? arg[0] : py_str(vm, ""); }
FN(has_no_string) { IDLE; return py_int(0); }
static py_val database_attr(py_vm *vm, py_val self, const char *name)
{
    /* The words are the players': to the server a name stands for itself, and none is looked up. */
    static const entry LIST[] = { { "GetString", its_name }, { "HasString", has_no_string } };
    return FIND(LIST);
}
FN(load_database)
{
    (void)self;
    const int i = n ? name_number(g_s.databases[0], MANY_DATABASES, sizeof(g_s.databases[0]),
                                  py_text(arg[0])) : -1;
    return py_host_obj(vm, &DATABASE, i, 0);
}

/* CharacterAction_Create(who, what, line, to whom, look, database) */
FN(new_character_action)
{
    (void)self;
    const bool says = n > 2 && whole(arg, n, 1) == AT_SAY_LINE;
    action *a = new_action(says ? A_LINE : A_NOTHING);
    if (a && says) {
        const i32 who = py_host_type(arg[0]) == &CHARACTER ? py_host_id(arg[0]) : -1;
        const i32 from = n > 5 && py_host_type(arg[5]) == &DATABASE ? py_host_id(arg[5]) : -1;
        snprintf(a->line, sizeof(a->line), "%s", py_text(arg[2]));
        if (who >= 0 && who < MANY_NAMES) memcpy(a->speaker, g_s.names[who], sizeof(a->speaker));
        if (from >= 0 && from < MANY_DATABASES)
            memcpy(a->database, g_s.databases[from], sizeof(a->database));
    }
    return handle_of(vm, a);
}

/* --- MissionLib's --- */

/* It plays when the one queued before it is over. */
FN(queue_action)
{
    IDLE;
    action *a = arg_action(arg, n, 0);
    if (a && a->state == BUILT && !a->parent) {
        a->after = (i32)g_s.queued;
        a->queued = true;
        a->state = PENDING;
        g_s.queued = a->number;
    }
    return py_none();
}
FN(add_goal)
{
    (void)vm; (void)self;
    for (int i = 0; i < n; i++) {
        int at = goal_at(py_text(arg[i]));
        if (at < 0) at = goal_at("");                    /* a free one */
        if (at < 0) bc_script_story_failed("room for more open goals");
        else snprintf(g_s.goals[at], sizeof(g_s.goals[0]), "%s", py_text(arg[i]));
        tell(TELL_GOAL_ADD, 2, "", py_text(arg[i]), "");
    }
    return py_none();
}
FN(remove_goal)
{
    (void)vm; (void)self;
    for (int i = 0; i < n; i++) {
        const int at = goal_at(py_text(arg[i]));
        if (at >= 0) g_s.goals[at][0] = '\0';
        tell(TELL_GOAL_DONE, 1, py_text(arg[i]), "", "");
    }
    return py_none();
}

/* --- going through them --- */

/* What the game's own scripts do for the eye is not run here; the players are told where
 * that is built. Anything else of theirs is missing, and the story stops. */
static const char *const ONLY_SHOWN[] = {
    "StartCutscene", "CutsceneCameraBegin", "CutsceneCameraEnd", "ChangeRenderedSet", "ChangeToBridge",
    "PreloadSequenceLines", "ViewscreenOn", "ViewscreenOff", "ViewscreenWatchObject", "CallWaiting", "FadeOut",
};
/* MissionLib.GameOver: the mission is lost. Nothing else of it happens. */
static void mission_over(void)
{
    if (g_s.broken) return;
    g_s.broken = true;
    LOG_INFO("script", "The mission is over: lost");
    tell(TELL_WORDS, 1, "Mission over.", "", "");
    bc_end_round(BC_END_REASON_OVER, "story");
}

static bool shown_not_run(const action *a)
{
    const char *module = py_text(a->module), *function = py_text(a->function);
    if (strncmp(module, "Actions.", 8) && strcmp(module, "MissionLib") && strncmp(module, "Bridge.", 7))
        return false;
    bool shown = false;
    for (size_t i = 0; i < COUNT(ONLY_SHOWN); i++) shown = shown || !strcmp(function, ONLY_SHOWN[i]);
    if (!strncmp(function, "Viewscreen", 10)) bc_script_story_left_out(STORY_VIEWSCREEN);
    if ((!strcmp(function, "DropAndWatch") || !strcmp(function, "TargetWatch") ||
         !strcmp(function, "LockedView")) && a->count > 1)
    {
        snprintf(g_s.watched, sizeof(g_s.watched), "%s", py_text(a->args[1]));
        tell(TELL_CUTSCENE, 1, g_s.watched, "", "");
    } else if (!strcmp(function, "EndCutscene")) {
        g_s.watched[0] = '\0';
        tell(TELL_CUTSCENE_END, 0, "", "", "");
    }
    else if (!strcmp(module, "MissionLib") && !strcmp(function, "GameOver")) {
        mission_over();
    }
    else if (!shown && strcmp(function, "DropAndWatch") && strcmp(function, "TargetWatch") &&
             strcmp(function, "LockedView")) {
        char what[160];
        snprintf(what, sizeof(what), "%.80s.%.60s", module, function);
        bc_script_story_failed(what);
    }
    return true;
}

/* Where the players are: the lead captain's ship says, whatever the server's map calls it. */
static int players_place(void) { return g_s.place; }
/* The players' region goes where the lead captain's ship goes: the mission hears it leave
 * its set when the warp begins, and enter the other when it has arrived. */
/* the ship, unless it has burned out and its seat is another's by now */
static bool still_there(const bc_script_ship_t *s)
{
    return s && g_peers.peers[s->slot].ship.alive && g_peers.peers[s->slot].ship.object_id == s->id;
}
static void goes_with(int place)
{
    if (place >= BC_MAX_PLACES) return;
    g_s.place = place;
    snprintf(g_s.region, sizeof(g_s.region), "%s",
             place ? bc_world_place_name(&g_world, (u8)place) : g_s.home);
}
/* A deleted ship's row is let go while its seat still says alive. */
static bool in_the_game(const bc_script_ship_t *s)
{
    return (s->state == HERE || s->state == BURNING) && g_peers.peers[s->slot].has_ship && still_there(s);
}
/* The mission hears news at once, and may do anything on it: also take that very ship out. */
static bool news(const bc_script_ship_t *s, const char *kind)
{
    const i32 id = s->id;
    bc_script_mission_news(kind, id);
    return s->id == id && in_the_game(s);
}

/* A nebula entered or left, and what burns: the server's own world says, as its damage does. */
static void follow_surroundings(void)
{
    for (int i = 0; !g_s.starting && i < BC_SCRIPT_SHIPS; i++) {
        bc_script_ship_t *s = &g_script_ships[i];
        const bc_ship_class_t *cls;
        if (!in_the_game(s)) continue;
        const bc_ship_state_t *ship = bc_script_ship_state(s, &cls);
        if (!ship || !cls) continue;
        const bool in = bc_world_in_nebula(&g_world, ship->place, ship->pos, cls->radius);
        if (in != s->in_cloud) {
            s->in_cloud = in;
            if (!news(s, in ? "ET_ENTERED_NEBULA" : "ET_EXITED_NEBULA")) continue;
        }
        if (g_game_time - s->burnt_at < 1.0f && g_game_time >= s->burnt_at) continue;
        for (int w = 0; w < bc_world_sources(&g_world); w++) {
            f32 shields, hull;
            if (!bc_world_burn(&g_world, w, ship, cls, &shields, &hull)) continue;
            s->burnt_at = g_game_time;
            news(s, "ET_ENVIRONMENT_DAMAGE");
            break;
        }
    }
}

/* Who warps: the mission hears the lead captain and the computer's ships leave their set when
 * the warp begins, and enter the other when it is over. */
static void follow_warps(void)
{
    const bc_script_ship_t *lead = g_s.starting ? NULL : players_ship();
    for (int i = 0; !g_s.starting && i < BC_SCRIPT_SHIPS; i++) {
        bc_script_ship_t *s = &g_script_ships[i];
        const bc_peer_t *p = &g_peers.peers[s->slot];
        if (!still_there(s) || (s->player > 0 && s != lead) || !p->has_ship) continue;
        const bool warping = p->ship.place == BC_PLACE_WARPING;
        if (warping && !s->in_warp) {
            s->in_warp = true;
            if (news(s, "ET_START_WARP_NOTIFY")) bc_script_ship_left(s);
        } else if (!warping) {
            /* the players' region goes where the lead's ship goes, also to another lead's */
            const bool arrived = s->in_warp || (s == lead && p->ship.place != g_s.place);
            s->in_warp = false;
            if (!arrived) continue;
            if (s == lead) goes_with(p->ship.place);
            bc_script_ship_arrived(s);
        }
    }
}
/* A computer ship's warp: where the mission put a place of that name, else where it is. */
static bool start_warp(action *a)
{
    const bc_script_ship_t *s = bc_script_ship_by_id(a->ship);
    if (!still_there(s) || s->player > 0) return false;     /* a player's own game warps their ship */
    const bc_ship_state_t *ship = &g_peers.peers[s->slot].ship;
    const char *dot = strrchr(a->database, '.'), *region = dot ? dot + 1 : a->database;
    /* the players' region is where their ship is, whatever the server's map calls it */
    const int to = !strcmp(region, g_s.region) ? players_place() : -1;
    bc_vec3_t at = ship->pos, fwd = ship->fwd, up = ship->up;
    bc_script_story_place(region, a->line, &at, &fwd, &up);
    return bc_server_warp_ship(s->slot, a->database, to, at, fwd, up, a->delay_warp);
}
static bool on_its_way(i32 id)
{
    const bc_script_ship_t *s = bc_script_ship_by_id(id);
    return still_there(s) && g_peers.peers[s->slot].ship.place == BC_PLACE_WARPING;
}

static void start(action *a)
{
    a->state = RUNNING;
    if (a->kind == A_SEQUENCE) {
        for (int i = 0; i < MANY_ACTIONS; i++)
            if (g_s.actions[i].state == BUILT && g_s.actions[i].parent == (i32)a->number)
                g_s.actions[i].state = PENDING;
    } else if (a->kind == A_WARP) {
        if (!start_warp(a)) a->state = DONE;
    } else if (a->kind == A_LINE) {
        tell(TELL_LINE, 3, a->database, a->line, a->speaker);
        a->at = g_game_time + LINE_TAKES;
    } else if (a->kind == A_NOTHING || (g_s.on && shown_not_run(a))) {
        a->state = DONE;
    } else {
        py_val module, function, result, given[1 + MANY_ARGS];
        given[0] = handle_of(g_s.vm, a);
        for (int i = 0; i < a->count; i++) given[1 + i] = a->args[i];
        const u32 number = a->number;
        const bool ok = py_import(g_s.vm, py_text(a->module), &module) &&
                        py_get(g_s.vm, module, py_text(a->function), &function) &&
                        py_call(g_s.vm, function, given, 1 + a->count, &result);
        g_s.steps += py_steps(g_s.vm);
        if (!ok && g_s.on) {
            bc_script_story_failed(py_error(g_s.vm));
            return;
        }
        if (!ok) {
            if (!g_s.said) LOG_WARN("script", "What the mission put off failed (said once): %s", py_error(g_s.vm));
            g_s.said = true;
            result = py_none();
        }
        /* It may have ended all of this itself. */
        if (of_number(number) != a || a->state != RUNNING) return;
        if (py_number(result, 0.0) == 0.0) a->state = DONE;
        else a->at = g_game_time + ANSWER_WITHIN;
    }
}

static bool has_more(const action *sequence)
{
    for (int i = 0; i < MANY_ACTIONS; i++)
        if (g_s.actions[i].state != FREE_SLOT && g_s.actions[i].state != DONE &&
            g_s.actions[i].parent == (i32)sequence->number)
            return true;
    return false;
}

static void said_done(const action *a)
{
    for (int i = 0; i < MANY_EVENTS; i++) {
        if (g_s.events[i].action != a->number) continue;
        g_s.events[i].action = 0;
        bc_script_event_again(g_s.vm, g_s.events[i].event);
    }
}

static void away(u32 number)
{
    for (int i = 0; i < MANY_ACTIONS; i++)
        if (g_s.actions[i].state != FREE_SLOT && g_s.actions[i].parent == (i32)number)
            away(g_s.actions[i].number);
    for (int i = 0; i < MANY_EVENTS; i++)           /* nobody is told of one that never was over */
        if (g_s.events[i].action == number) g_s.events[i].action = 0;
    if (of_number(number)) g_s.used--;
    g_s.actions[number % MANY_ACTIONS].state = FREE_SLOT;
}

void bc_script_story_tick(void)
{
    if (g_s.on && !g_s.broken) {
        follow_warps();
        follow_surroundings();
    }
    if (!g_s.used || g_s.broken) return;
    int starts = 0;
    g_s.steps = 0;
    for (bool moved = true; moved && !g_s.broken;) {
        moved = false;
        for (int i = 0; i < MANY_ACTIONS && !g_s.broken; i++) {
            action *a = &g_s.actions[i];
            const action *after;
            const state_t was = (state_t)a->state;
            switch (was) {
            case PENDING:
                after = of_number((u32)a->after);
                if (!after || after->state == DONE) {
                    a->state = DUE;
                    a->at = g_game_time + a->delay;
                }
                break;
            case DUE:
                if (a->at <= g_game_time && starts < STARTS_A_TICK && g_s.steps < STEPS_A_TICK) {
                    starts++;
                    start(a);
                }
                break;
            case RUNNING:
                if (a->kind == A_SEQUENCE ? !has_more(a)
                    : a->kind == A_WARP ? !on_its_way(a->ship) : a->at <= g_game_time) a->state = DONE;
                break;
            default:
                break;
            }
            if (a->state != was) {
                moved = true;
                /* A step that ended the story is not one that happened. */
                if (a->state == DONE && !g_s.broken) said_done(a);
            }
        }
    }
    for (int i = 0; i < MANY_ACTIONS; i++)          /* one that is over takes its parts with it */
        if (g_s.actions[i].state == DONE && !g_s.actions[i].parent) away(g_s.actions[i].number);
}

/* --- for server_script_mission.c --- */

void bc_script_story_stop(void) { memset(&g_s, 0, sizeof(g_s)); }

void bc_script_story_start(py_vm *vm, const char *mission)
{
    bc_script_story_stop();
    g_place_count = g_region_count = 0;
    g_s.vm = vm;
    g_s.on = strncmp(mission, "Multiplayer.", 12) != 0;
    snprintf(g_s.own, sizeof(g_s.own), "%s", mission);
}

bool bc_script_story_on(void) { return g_s.on; }

u32 bc_script_story_steps(void)
{
    const u32 steps = g_s.steps;
    g_s.steps = 0;
    return steps;
}

void bc_script_story_hold(py_vm *vm)
{
    for (int i = 0; g_s.used && i < MANY_ACTIONS; i++) {
        const action *a = &g_s.actions[i];
        if (a->state == FREE_SLOT || a->kind != A_SCRIPT) continue;
        if (a->module.kind) py_hold(vm, a->module);
        if (a->function.kind) py_hold(vm, a->function);
        for (int j = 0; j < a->count; j++) py_hold(vm, a->args[j]);
    }
    for (int i = 0; g_s.on && i < MANY_EVENTS; i++)
        if (g_s.events[i].action) py_hold(vm, g_s.events[i].event);
}

/* --- the mission's regions and the named places in them --- */

static const py_type REGION;
static const py_type PLACE;

const char *bc_script_story_players_region(void) { return g_s.region[0] ? g_s.region : g_world.name; }

static py_val a_region(py_vm *vm, const char *name)
{
    int i = 0;
    while (i < g_region_count && strcmp(g_regions[i], name)) i++;
    if (i == g_region_count) {
        if (i == MANY_REGIONS) return py_raise(vm, "RuntimeError", "too many regions");
        snprintf(g_regions[g_region_count++], sizeof(g_regions[0]), "%s", name);
    }
    /* The server's own set goes with the players: it is the map's only while they are there. */
    return !strcmp(g_regions[i], g_world.name) && players_place() == 0 ? bc_script_the_set(vm)
                                                                       : py_host_obj(vm, &REGION, i, 0);
}
static int place_of_region(const char *region)
{
    if (!strcmp(region, bc_script_story_players_region())) return players_place();
    if (!strcmp(region, g_s.home)) return 0;        /* where the mission began */
    const int place = bc_world_place(&g_world, region, (int)strlen(region));
    return place >= 0 && place < BC_MAX_PLACES ? place : -1;
}
bool bc_script_story_in_players(int place) { return place == players_place(); }
int bc_script_story_players_place(void) { return players_place(); }
py_val bc_script_story_set_of(py_vm *vm, int place)
{
    if (place == players_place()) return a_region(vm, bc_script_story_players_region());
    return place < BC_MAX_PLACES ? a_region(vm, bc_world_place_name(&g_world, (u8)place)) : py_none();
}
FN(region_name) { IDLE; return py_str(vm, g_regions[py_host_id(self) % MANY_REGIONS]); }
/* pRegion.GetObject(name), for a region the players are not in */
FN(region_object)
{
    IDLE;
    const int place = place_of_region(g_regions[py_host_id(self) % MANY_REGIONS]);
    const bc_script_ship_t *s = n ? bc_script_ship_named(py_text(arg[0])) : NULL;
    return place >= 0 && s && g_peers.peers[s->slot].ship.place == place ? bc_script_a_ship(vm, s) : py_none();
}
/* pRegion.IsLocationEmptyTG(...): in a region the server has no place for, nothing is */
FN(region_is_empty)
{
    IDLE;
    const int place = place_of_region(g_regions[py_host_id(self) % MANY_REGIONS]);
    return place < 0 ? py_int(1) : bc_script_place_is_free(vm, arg, n, place);
}
/* Of what a set holds only a computer's ship is the server's to take out: characters,
 * markers and grids are on the captain's screen, and a player's ship is theirs. */
void bc_script_story_delete_named(const char *name, int place)
{
    bc_script_ship_t *s = bc_script_ship_named(name);
    if (s && s->player <= 0 && g_peers.peers[s->slot].ship.place == place) bc_script_mission_delete(s);
}
FN(region_delete)
{
    IDLE;
    if (n) bc_script_story_delete_named(py_text(arg[0]),
                                        place_of_region(g_regions[py_host_id(self) % MANY_REGIONS]));
    return py_none();
}
FN(delete_me)
{
    IDLE;
    bc_script_ship_t *s = bc_script_ship_of(vm, self);
    if (!s) return nothing();
    if (s->player <= 0 && n && py_true(vm, arg[0])) bc_script_mission_delete(s);
    return py_none();
}
/* MissionLib.SetMaxTorpsForPlayer: a player's own game holds their load */
FN(torpedo_limit) { IDLE; bc_script_story_left_out(STORY_LOADS); return py_none(); }
FN(the_episode) { IDLE; return bc_script_the_mission(vm); }
/* MissionLib.IsInSameSet(name): a ship of that name is where the players are */
FN(in_same_set)
{
    IDLE;
    const bc_script_ship_t *s = n ? bc_script_ship_named(py_text(arg[0])) : NULL;
    return py_int(s && s->state == HERE && bc_script_story_in_players(g_peers.peers[s->slot].ship.place));
}
FN(player_warping)
{
    IDLE;
    const bc_script_ship_t *lead = players_ship();
    return py_int(lead && g_peers.peers[lead->slot].ship.place == BC_PLACE_WARPING);
}
/* the orders of a ship in any region ask for it */
FN(region_space) { IDLE; return bc_script_space(vm); }
static py_val region_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetName", region_name }, { "GetProximityManager", region_space },
                                  { "DeleteObjectFromSet", region_delete } };
    const char *region = g_regions[py_host_id(self) % MANY_REGIONS];
    const py_val own = FIND(LIST);
    py_val v;
    if (own.kind) return own;
    if (strcmp(region, bc_script_story_players_region())) {
        if (!strcmp(name, "IsLocationEmptyTG")) return py_native(vm, "IsLocationEmptyTG", region_is_empty, self);
        if (!strcmp(name, "GetObject")) return py_native(vm, "GetObject", region_object, self);
        /* where the mission began, its ships' orders go on as when the players were there */
        /* anywhere, they look for what is coming at them */
        return (!strcmp(region, g_s.home) || !strcmp(name, "GetClassObjectList")) &&
               py_get(vm, bc_script_the_set(vm), name, &v) ? v : own;
    }
    /* The players' own, though not named as the map is: it has all the set has. */
    return py_get(vm, bc_script_the_set(vm), name, &v) ? v : nothing();
}
static const py_type REGION = { "SetClass", region_attr };

/* A campaign mission makes some of its regions through the game's own script of each,
 * Systems.<system>.<region>, which builds suns and planets for the eye: the region is ours. */
/* A region's markers are in the game's own script of it, and only they are wanted of it:
 * its suns and planets are the server's map's. */
static void load_markers(py_vm *vm, const char *module)
{
    const char *dot = strrchr(module, '.');
    if (!dot || strncmp(module, "Systems.", 8)) return;
    (void)a_region(vm, dot + 1);            /* it has a number now, whatever set it is given as */
    int at = 0;
    while (at < g_region_count && strcmp(g_regions[at], dot + 1)) at++;
    if (at == g_region_count || g_s.marked[at]) return;
    g_s.marked[at] = true;
    const py_val m = py_run_file(vm, module);
    py_val fn, code, count, result, name = py_str(vm, dot + 1);
    /* most take the region's name; a few of the game's take nothing */
    if (m.kind && py_get(vm, m, "LoadPlacements", &fn) && py_get(vm, fn, "func_code", &code) &&
        py_get(vm, code, "co_argcount", &count))
        py_call(vm, fn, &name, py_number(count, 1.0) == 0.0 ? 0 : 1, &result);
    else if (!m.kind) LOG_WARN("script", "No script for the markers of %.60s: what a mission puts at one is not there", dot + 1);
}
FN(system_start)
{
    IDLE;
    py_val name;
    if (py_get(vm, self, "__name__", &name)) load_markers(vm, py_text(name));
    return py_none();
}
FN(system_menus) { IDLE; return bc_script_for_the_eye(vm); }
FN(system_set)
{
    IDLE;
    py_val name;
    if (!py_get(vm, self, "__name__", &name)) return nothing();
    const char *dot = strrchr(py_text(name), '.');
    return a_region(vm, dot ? dot + 1 : "");
}
static py_val system_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "Initialize", system_start }, { "GetSet", system_set },
                                  { "CreateMenus", system_menus } };
    return FIND(LIST);
}
static const py_type SYSTEM = { "module", system_attr };
const py_type *bc_script_story_stands(void *ctx, const char *full)
{
    (void)ctx;
    const char *dot = g_s.on && !strncmp(full, "Systems.", 8) ? strchr(full + 8, '.') : NULL;
    return dot && !strchr(dot + 1, '.') ? &SYSTEM : NULL;
}

/* MissionLib.SetupSpaceSet("Systems.Name.Region") */
FN(setup_region)
{
    IDLE;
    const char *module = n ? py_text(arg[0]) : "", *dot = strrchr(module, '.');
    const py_val region = a_region(vm, dot ? dot + 1 : module);
    load_markers(vm, module);
    return region;
}

int bc_script_story_place_of(py_val set)
{
    if (py_host_type(set) == &REGION) return place_of_region(g_regions[py_host_id(set) % MANY_REGIONS]);
    return g_s.on ? players_place() : -2;              /* the server's set: where the players are */
}

const char *bc_script_story_region_of(py_val set)
{
    return py_host_type(set) == &REGION ? g_regions[py_host_id(set) % MANY_REGIONS] : g_world.name;
}

/* MissionLib.CreatePlayerShip(class, set, name, place): the players have their own ships;
 * what it says is which region they play in. */
FN(create_player_ship)
{
    /* Only the first says where: a mission may make "the player" anew, and the players are
     * then wherever the lead captain has taken them. */
    if (!g_s.home[0] && n > 1 && py_host_type(arg[1]) == &REGION) {
        snprintf(g_s.region, sizeof(g_s.region), "%s", g_regions[py_host_id(arg[1]) % MANY_REGIONS]);
        snprintf(g_s.home, sizeof(g_s.home), "%s", g_s.region);
    }
    g_s.starting = false;
    return get_player(vm, self, arg, n);
}

/* The scripts chain their places for cameras and flights, which nothing here follows. */
FN(find_place)
{
    IDLE;
    for (int i = 0; n > 1 && i < g_place_count; i++)
        if (!strcmp(g_places[i].region, py_text(arg[0])) && !strcmp(g_places[i].name, py_text(arg[1])))
            return py_host_obj(vm, &PLACE, i, 0);
    return py_none();
}
FN(same_place) { IDLE; return n ? arg[0] : py_none(); }
FN(for_the_eye) { IDLE; return bc_script_for_the_eye(vm); }
FN(new_place)
{
    IDLE;
    if (n < 2) return py_raise(vm, "TypeError", "a place has a name and a region");
    const char *name = py_text(arg[0]), *region = py_text(arg[1]);
    int i = 0;
    while (i < g_place_count && (strcmp(g_places[i].name, name) || strcmp(g_places[i].region, region))) i++;
    if (i == MANY_PLACES) return py_raise(vm, "RuntimeError", "too many places");
    if (i == g_place_count) g_place_count++;
    g_places[i] = (place_t){ .fwd = { 0.0f, 1.0f, 0.0f }, .up = { 0.0f, 0.0f, 1.0f } };
    snprintf(g_places[i].name, sizeof(g_places[i].name), "%s", name);
    snprintf(g_places[i].region, sizeof(g_places[i].region), "%s", region);
    return py_host_obj(vm, &PLACE, i, 0);
}
#define THE_PLACE place_t *p = &g_places[py_host_id(self) % MANY_PLACES]
/* Finite and not too far: what a ship at a place is told to the players as. */
static bool sensible(bc_vec3_t v)
{
    return fabsf(v.x) <= BC_POS_LIMIT && fabsf(v.y) <= BC_POS_LIMIT && fabsf(v.z) <= BC_POS_LIMIT;
}
FN(place_put)
{
    IDLE; THE_PLACE;
    if (n < 3) return py_raise(vm, "TypeError", "three numbers");
    const bc_vec3_t to = { (f32)py_number(arg[0], 0.0), (f32)py_number(arg[1], 0.0),
                           (f32)py_number(arg[2], 0.0) };
    /* A ship put there goes to the players as it is: no number that is none, none too far. */
    if (!sensible(to)) return py_raise(vm, "ValueError", "no place is there");
    p->pos = to;
    return py_none();
}
FN(place_align)
{
    IDLE; THE_PLACE;
    const bc_vec3_t *fwd = n > 1 ? bc_script_point_of(arg[0]) : NULL;
    const bc_vec3_t *up = n > 1 ? bc_script_point_of(arg[1]) : NULL;
    if (!fwd || !up) return py_raise(vm, "TypeError", "two directions");
    if (!sensible(*fwd) || !sensible(*up)) return py_raise(vm, "ValueError", "no direction is that");
    p->fwd = *fwd;
    p->up = *up;
    return py_none();
}
static py_val place_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetTranslateXYZ", place_put }, { "AlignToVectors", place_align },
        { "SetStatic", nothing_to_do }, { "SetNavPoint", nothing_to_do },     /* for the eye */
        { "SetSpeed", nothing_to_do }, { "Update", nothing_to_do }, { "InsertAfterObj", nothing_to_do },
    };
    return FIND(LIST);
}
static const py_type PLACE = { "Waypoint", place_attr };

bool bc_script_story_place(const char *region, const char *name,
                           bc_vec3_t *pos, bc_vec3_t *fwd, bc_vec3_t *up)
{
    for (int i = 0; g_s.on && i < g_place_count; i++) {
        if (strcmp(g_places[i].name, name) || strcmp(g_places[i].region, region)) continue;
        *pos = g_places[i].pos;
        *fwd = g_places[i].fwd;
        *up = g_places[i].up;
        return true;
    }
    return false;
}

/* The bridge and the sets one is called from are the players' games' to show: names here. */
FN(setup_bridge_set) { IDLE; return a_region(vm, n ? py_text(arg[0]) : ""); }
FN(setup_character)
{
    (void)self;
    const char *module = n ? py_text(arg[0]) : "", *dot = strrchr(module, '.');
    const int i = name_number(g_s.names[0], MANY_NAMES, sizeof(g_s.names[0]), dot ? dot + 1 : module);
    return i < 0 ? py_none() : py_host_obj(vm, &CHARACTER, i, 0);
}
/* Nothing is looked for in a warp's way: it goes. */
FN(warp_obstacles) { IDLE; return py_list(vm, NULL, 0); }
FN(game_over) { IDLE; mission_over(); return py_none(); }
FN(delete_all_goals)
{
    IDLE;
    for (int i = 0; i < MANY_GOALS; i++) {
        if (!g_s.goals[i][0]) continue;
        tell(TELL_GOAL_DONE, 1, g_s.goals[i], "", "");
        g_s.goals[i][0] = '\0';
    }
    return py_none();
}
/* Those queued and not yet over never happen. */
FN(delete_queued)
{
    IDLE;
    for (int i = 0; i < MANY_ACTIONS; i++)
        if (g_s.actions[i].state != FREE_SLOT && g_s.actions[i].queued) away(g_s.actions[i].number);
    g_s.queued = 0;
    return py_none();
}
/* App.TGActionManager_RegisterAction(action, name) and _KillActions(name) */
FN(register_action)
{
    IDLE;
    action *a = arg_action(arg, n, 0);
    if (n > 1 && strlen(py_text(arg[1])) >= sizeof(a->group))       /* cut, two could be one */
        return py_raise(vm, "ValueError", "too long a name for a group of actions");
    if (a && n > 1) snprintf(a->group, sizeof(a->group), "%s", py_text(arg[1]));
    return py_none();
}
FN(kill_actions)
{
    IDLE;
    const char *name = n ? py_text(arg[0]) : "";
    for (int i = 0; name[0] && i < MANY_ACTIONS; i++)
        if (g_s.actions[i].state != FREE_SLOT && !strcmp(g_s.actions[i].group, name))
            away(g_s.actions[i].number);
    return py_none();
}
static py_val manager_attr(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self; (void)name;
    return nothing();
}
static const py_type ACTION_MANAGER = { "TGActionManager", manager_attr };

/* The event a script sends that manager to say a step of its own is over. */
bool bc_script_story_takes(py_val to, py_val about)
{
    if (py_host_type(to) != &ACTION_MANAGER) return false;
    finish_step(py_host_type(about) == &ACTION ? self_of(about) : NULL);
    return true;
}

/* App.Game's difficulties. Game_GetDifficulty() says medium. */
static py_val difficulties(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self;
    return !strcmp(name, "EASY") ? py_int(0) : !strcmp(name, "MEDIUM") ? py_int(1)
         : !strcmp(name, "HARD") ? py_int(2) : nothing();
}
static const py_type DIFFICULTIES = { "Game", difficulties };

/* a menu or a button on the captain's own screen: there to be built on, and no more */
FN(a_widget) { IDLE; return bc_script_for_the_eye(vm); }
py_val bc_script_story_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "TGSequence_Create", new_sequence }, { "TGScriptAction_Create", new_script_action },
        { "CharacterAction_Create", new_character_action },
        { "CharacterClass_GetObject", get_character }, { "Game_GetCurrentPlayer", get_player },
        { "Waypoint_Create", new_place }, { "TGActionManager_RegisterAction", register_action },
        { "PlacementObject_GetObjectBySetName", find_place }, { "Waypoint_Cast", same_place },
        { "LightPlacement_Create", for_the_eye },
        /* what only draws on a captain's screen: docs/host/campaign.md */
        { "SortedRegionMenu_ClearSetCourseMenu", nothing_to_do }, { "SortedRegionMenu_SetPauseSorting", nothing_to_do },
        { "STTopLevelMenu_Cast", same_place }, { "STButton_CreateW", a_widget }, { "STButton_Cast", same_place },
        { "CharacterClass_Cast", same_place },
        { "TGActionManager_KillActions", kill_actions }, { "WarpSequence_Create", new_warp },
    };
    py_val self = py_none();
    if (!g_s.on) return !strcmp(name, "TGSequence_Create") || !strcmp(name, "TGScriptAction_Create") ? FIND(LIST) : nothing();
    if (!strcmp(name, "CharacterAction")) return py_host_obj(vm, &CHARACTER_ACTION, 0, 0);
    if (!strcmp(name, "g_kTGActionManager")) return py_host_obj(vm, &ACTION_MANAGER, 0, 0);
    if (!strcmp(name, "Game")) return py_host_obj(vm, &DIFFICULTIES, 0, 0);
    static const char *const TYPES[] = { "AT_ONE", "AT_TWO", "AT_THREE", "AT_FOUR" };
    for (int i = 0; i < 4; i++)
        if (!strcmp(name, TYPES[i])) return py_int(i);   /* a ship's torpedo types, in order */
    return FIND(LIST);
}

FN(friendly_fire) { IDLE; bc_script_story_left_out(STORY_FRIENDLY_FIRE); return py_none(); }
/* The events the server raises (server_script_*.c), and of the others those a mission can
 * do without. A name that is not ET_ is the mission's own. */
bool bc_script_story_hears(const char *event)
{
    static const char *const RAISED[] = {
        "ET_CLOAK_COMPLETED", "ET_DECLOAK_BEGINNING", "ET_DELETE_OBJECT_PUBLIC", "ET_ENTERED_NEBULA", "ET_ENTERED_SET", "ET_ENVIRONMENT_DAMAGE", "ET_EXITED_NEBULA",
        "ET_START_WARP_NOTIFY",
        "ET_EXITED_SET", "ET_EXITED_WARP", "ET_NETWORK_DELETE_PLAYER", "ET_NETWORK_MESSAGE_EVENT", "ET_NEW_PLAYER_IN_GAME",
        "ET_OBJECT_CREATED_NOTIFY", "ET_OBJECT_DESTROYED", "ET_OBJECT_EXPLODING", "ET_OBJECT_GROUP_CHANGED",
        "ET_OBJECT_GROUP_OBJECT_ENTERED_SET", "ET_OBJECT_GROUP_OBJECT_EXITED_SET", "ET_SUBSYSTEM_DISABLED",
        "ET_SUBSYSTEM_OPERATIONAL", "ET_TARGET_WAS_CHANGED", "ET_TORPEDO_ENTERED_SET",
        "ET_TORPEDO_EXITED_SET", "ET_TORPEDO_FIRED", "ET_TORPEDO_RELOAD", "ET_WEAPON_HIT",
    };
    static const struct { const char *name; int what; } WITHOUT[] = {
        { "ET_WARP_BUTTON_PRESSED", STORY_WARP },
        { "ET_SENSORS_SHIP_IDENTIFIED", STORY_SENSORS }, { "ET_SENSORS_SHIP_FAR_PROXIMITY", STORY_SENSORS },
        { "ET_FRIENDLY_FIRE_REPORT", STORY_FRIENDLY_FIRE }, { "ET_FRIENDLY_FIRE_DAMAGE", STORY_FRIENDLY_FIRE }, { "ET_FRIENDLY_FIRE_GAME_OVER", STORY_FRIENDLY_FIRE },
        { "ET_WEAPON_FIRED", STORY_FIRING }, { "ET_HAIL", STORY_ORDERS }, { "ET_COMMUNICATE", STORY_ORDERS },
    };
    if (strncmp(event, "ET_", 3)) return true;
    for (size_t i = 0; i < sizeof(RAISED) / sizeof(RAISED[0]); i++)
        if (!strcmp(event, RAISED[i])) return true;
    for (size_t i = 0; i < sizeof(WITHOUT) / sizeof(WITHOUT[0]); i++)
        if (!strcmp(event, WITHOUT[i].name)) { bc_script_story_left_out(WITHOUT[i].what); return true; }
    return false;
}

FN(starbase_stock) { IDLE; bc_script_story_left_out(STORY_STOCK); return py_none(); }

FN(save_game) { IDLE; bc_script_story_left_out(STORY_SAVING); return py_none(); }
FN(watch_on_viewscreen) { IDLE; bc_script_story_left_out(STORY_VIEWSCREEN); return py_none(); }
FN(players_set) { IDLE; return players_ship() ? bc_script_the_set(vm) : py_none(); }

/* What a plot needs is no rule to go on without: the mission stops, but under --story-try */
FN(protect)
{
    IDLE;
    if (n && !whole(arg, n, n - 1)) return py_none();       /* it may be hurt again */
    if (!bc_story_try) return py_raise(vm, "NotImplementedError", "no ship here is safe from harm");
    bc_script_story_left_out(STORY_INVINCIBLE);
    return py_none();
}
/* MissionLib.MakeEnginesInvincible(ship, reverse) */
FN(protect_engines)
{
    IDLE;
    if (n > 1 && whole(arg, n, 1)) return py_none();    /* they may be hurt again */
    if (!bc_story_try) return py_raise(vm, "NotImplementedError", "no ship here is safe from harm");
    bc_script_story_left_out(STORY_INVINCIBLE);
    return py_none();
}
FN(splash) { IDLE; bc_script_story_left_out(STORY_SPLASH); return py_none(); }

py_val bc_script_story_mission_lib(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "QueueActionToPlay", queue_action }, { "GetPlayer", get_player }, { "AddGoal", add_goal }, { "RemoveGoal", remove_goal },
        { "SetupSpaceSet", setup_region }, { "SetupBridgeSet", setup_bridge_set },
        { "SetupCharacter", setup_character }, { "CreatePlayerShip", create_player_ship }, { "MakeSubsystemsInvincible", protect }, { "SetupFriendlyFire", friendly_fire }, { "SetTotalTorpsAtStarbase", starbase_stock }, { "SaveGame", save_game }, { "GameOver", game_over }, { "GrabWarpObstaclesFromSet", warp_obstacles }, { "DeleteAllGoals", delete_all_goals },
        { "DeleteQueuedActions", delete_queued }, { "ShutdownFriendlyFire", friendly_fire },
        { "ViewscreenWatchObject", watch_on_viewscreen }, { "GetPlayerSet", players_set },
        { "MakeEnginesInvincible", protect_engines }, { "DamageShip", bc_script_damage_ship },
        { "SetConditionPercentage", bc_script_set_share }, { "IsPlayerWarping", player_warping },
        { "SetMaxTorpsForPlayer", torpedo_limit }, { "GetEpisode", the_episode }, { "GetMission", the_episode },
        { "IsInSameSet", in_same_set },
        /* no set here holds ships on their way: there is nothing to clear out of one */
        { "DeleteShipsFromWarpSetExceptForMe", nothing_to_do },
        { "ReplaceBridgeTexture", nothing_to_do },
    };
    py_val self = py_none();
    if (!g_s.on) return nothing();
    return FIND(LIST);
}

py_val bc_script_story_helper(py_vm *vm, const char *name)
{
    static const entry LIST[] = { { "PreloadShip", bc_script_preload_ship } };
    py_val self = py_none();
    if (!g_s.on) return nothing();
    return FIND(LIST);
}

/* The game's managers load the mission's text files. */
/* --- the mission itself, the bridge sets and who is in them --- */

FN(set_database)
{
    const py_val it = load_database(vm, self, arg, n);
    if (n) g_s.mission_text = py_host_id(it) + 1;
    return it;
}
FN(get_database)
{
    (void)self; (void)arg; (void)n;
    return g_s.mission_text ? py_host_obj(vm, &DATABASE, g_s.mission_text - 1, 0) : py_none();
}
py_val bc_script_story_mission(py_vm *vm, const char *name)
{
    static const entry LIST[] = { { "SetDatabase", set_database }, { "GetDatabase", get_database } };
    py_val self = py_none();
    if (!g_s.on) return nothing();
    return FIND(LIST);
}

FN(get_named_set)
{
    IDLE;
    const char *name = n ? py_text(arg[0]) : "";
    if (!strcmp(name, g_world.name)) return bc_script_the_set(vm);
    for (int i = 0; i < g_region_count; i++)
        if (!strcmp(g_regions[i], name)) return a_region(vm, name);
    return !strcmp(name, "bridge") ? a_region(vm, name) : py_none();
}

/* Rules of the single player's that the server does not have. A mission goes on without
 * them, and the log says which: it is a different mission by that much. */
bool bc_story_try;

static const char *const LEFT_OUT[] = {     /* in STORY_...'s order; docs/host/campaign.md */
    "friendly fire limits (nobody is warned for shooting friends, and it never loses the mission)",
    "warping to other regions (what the mission keeps elsewhere does not happen)",
    "the viewscreen (a caller is heard and not seen)",
    "ships that cannot be hurt (those the mission protects can be damaged and destroyed)",
    "what a ship's explosion does to those near it, as the mission sets it",
    "which targets the mission wants its ships to prefer",
    "sensors (the mission is not told that a ship was identified or came near)",
    "knowing that a captain fired",
    "the bridge menus' orders to the crew (you cannot hail or ask anybody)",
    "the starbase's limited stock of torpedoes (it does not run out)",
    "saving the game (a mission that stops is begun again from its start)",
    "the mission's torpedo limits (captains carry the full load)",
};
void bc_script_story_left_out(int what)
{
    if (!(g_s.left_out & 1u << what))
        LOG_WARN("script", "The story goes on without %s: the server does not have it", LEFT_OUT[what]);
    g_s.left_out |= 1u << what;
}

py_val bc_script_story_ship(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "SetInvincible", protect }, { "SetSplashDamage", splash },
                                  { "ReplaceTexture", nothing_to_do },
                                  /* a station that stays put does so here without being told; scars are seen only */
                                  { "SetStatic", nothing_to_do }, { "AddObjectDamageVolume", nothing_to_do },
                                  { "DamageRefresh", nothing_to_do },
                                  { "SetHailable", no_orders }, { "SetDeleteMe", delete_me } };
    if (!g_s.on) return nothing();
    return FIND(LIST);
}

py_val bc_script_story_manager(py_vm *vm, const char *name)
{
    static const entry LIST[] = { { "Load", load_database }, { "GetSet", get_named_set },
                                  { "SetMaxFriendlyFire", friendly_fire },
                                  { "SetFriendlyFireWarningPoints", friendly_fire } };
    py_val self = py_none();
    if (!g_s.on) return nothing();
    return FIND(LIST);
}
