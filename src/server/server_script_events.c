/* What reaches the objects of a mission's scripts, and when: events, clocks, what is looked at
 * again and again, limits a figure crosses, and who comes near whom.
 *
 * Handlers belong to objects of the scripts. Such an object goes when no script has it any
 * more, and with it all that was to reach it; nothing here keeps one alive but an event that
 * is still on its way, an armed clock and a limit that is watched. An event waits until the
 * script that caused it is through, as in the original. */
#include "server_script_inside.h"

#include "openbc/log.h"
#include "openbc/movement.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"

#include <stdio.h>
#include <stdlib.h>

enum { MANY_HANDLERS = 16384, MANY_CLOCKS = 256, MANY_CHECKS = 512, MANY_LIMITS = 1024, MANY_WAITING = 512,
       MANY_NEAR = 256, NEAR_SHIPS = BC_SCRIPT_SHIPS, METHOD_ROOM = 40, CHECKS_A_TICK = 12, KINDS = 200 };

#define OWN_EVENTS 200000                           /* UtopiaModule_GetNextEventType() counts from here */

typedef struct { int type; f32 number; i32 whole; bool flag; char text[BC_SCRIPT_NAME]; } event_data;
typedef struct { f32 at, every, until; bool armed; } clock_data;
typedef struct { f32 every, next; u32 ran; char method[METHOD_ROOM]; bool listed; } check_data;
typedef struct {
    i32 ship;                                       /* it goes where this one goes */
    int type;
    f32 radius;
    bool listed, own_size, looked;                  /* own_size: another's size doesn't count */
    int count;
    struct { i32 ship; u8 when; } on[NEAR_SHIPS];
} near_data;
enum { NEAR_INVALID = -1, NEAR_INSIDE = 0, NEAR_OUTSIDE = 1 };

/* An object that hears of something. `about`: only when it is about this (kind PY_NULL: always);
 * own: of what is sent to it, else of what everybody may hear. `who` is not kept alive here, and
 * neither is an `about` whose end is told (see ends_are_told()); any other is. */
typedef struct { py_val who, about; int type; char method[METHOD_ROOM]; bool own, said; } handler;
typedef struct { int id, how; i32 ship; bc_script_figure_t figure; f32 limit; bool above; py_val event; } limit;

static struct {
    py_vm *vm;
    handler *handlers;                              /* MANY_HANDLERS */
    int handler_count;
    py_val clocks[MANY_CLOCKS], checks[MANY_CHECKS], close[MANY_NEAR];
    int clock_count, check_count, near_count, near_next;
    limit limits[MANY_LIMITS];
    int limit_count, limit_id;
    py_val waiting[MANY_WAITING];
    int waiting_count;
    char kinds[KINDS][40];                          /* App.ET_...: its place here is its number */
    int kind_count, own_events;
    bool delivering, next_wanted, full_said;
    u32 steps;                                      /* of all calls since it was asked */
    u32 tick;
} g_e;

static const py_type EVENT, LISTENER, CLOCK, CHECK, CLOSE_BY, WATCHER;

/* --- numbers of events --- */

int bc_script_event_kind(const char *name)
{
    int i = 0;
    while (i < g_e.kind_count && strcmp(g_e.kinds[i], name)) i++;
    if (i == KINDS) return -1;
    if (i == g_e.kind_count) snprintf(g_e.kinds[g_e.kind_count++], sizeof(g_e.kinds[0]), "%.39s", name);
    return i + 1;
}
const char *bc_script_event_name(int type)
{
    return type > 0 && type <= g_e.kind_count ? g_e.kinds[type - 1] : "";
}
int bc_script_event_known(const char *name)
{
    for (int i = 0; i < g_e.kind_count; i++) if (!strcmp(g_e.kinds[i], name)) return i + 1;
    return 0;
}

static bool too_many(py_vm *vm, int count, int most, const char *what)
{
    if (count < most) return false;
    py_raise(vm, "MemoryError", "too many %s", what);
    return true;
}

/* --- events: where from, where to and what about are tied to each as a list --- */

enum { FROM, TO, ABOUT };

static py_val new_event(py_vm *vm, int type, py_val from, py_val to, py_val what)
{
    const event_data d = { .type = type };
    const py_val three[3] = { from, to, what };
    const py_val list = py_list(vm, three, 3), v = py_host_data(vm, &EVENT, &d, sizeof(d));
    py_tie(v, list);
    return v;
}
static void set_part(py_vm *vm, py_val event, int part, py_val v)
{
    py_val three[3];
    for (int i = 0; i < 3; i++) three[i] = i == part ? v : py_at(py_tied(event), i);
    py_tie(event, py_list(vm, three, 3));
}

#define WITH_EVENT event_data *e = py_data(self, &EVENT); IDLE; \
    if (!e) return py_raise(vm, "TypeError", "not an event")
FN(event_new) { IDLE; return new_event(vm, 0, py_none(), py_none(), py_none()); }
FN(event_type) { WITH_EVENT; return py_int(e->type); }
FN(event_set_type) { WITH_EVENT; e->type = whole(arg, n, 0); return py_none(); }
FN(event_from) { WITH_EVENT; return py_at(py_tied(self), FROM); }
FN(event_to) { WITH_EVENT; return py_at(py_tied(self), TO); }
FN(event_about) { WITH_EVENT; return py_at(py_tied(self), ABOUT); }
FN(event_set_from) { WITH_EVENT; set_part(vm, self, FROM, n ? arg[0] : py_none()); return py_none(); }
FN(event_set_to) { WITH_EVENT; set_part(vm, self, TO, n ? arg[0] : py_none()); return py_none(); }
FN(event_set_about) { WITH_EVENT; set_part(vm, self, ABOUT, n ? arg[0] : py_none()); return py_none(); }
FN(event_number) { WITH_EVENT; return py_float(e->number); }
FN(event_set_number) { WITH_EVENT; e->number = real(arg, n, 0); return py_none(); }
FN(event_whole) { WITH_EVENT; return py_int(e->whole); }
FN(event_set_whole) { WITH_EVENT; e->whole = whole(arg, n, 0); return py_none(); }
FN(event_text) { WITH_EVENT; return py_str(vm, e->text); }
FN(event_set_text)
{
    WITH_EVENT;
    snprintf(e->text, sizeof(e->text), "%s", n ? py_text(arg[0]) : "");
    return py_none();
}
static py_val event_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetEventType", event_type }, { "SetEventType", event_set_type },
        { "GetSource", event_from }, { "SetSource", event_set_from },
        { "GetDestination", event_to }, { "SetDestination", event_set_to },
        { "GetObjPtr", event_about }, { "SetObjPtr", event_set_about }, { "GetObject", event_about },
        { "GetProximityCheck", event_from },
        { "GetFloat", event_number }, { "SetFloat", event_set_number },
        { "GetInt", event_whole }, { "SetInt", event_set_whole },
        { "GetBool", event_whole }, { "SetBool", event_set_whole },
        { "GetCString", event_text }, { "SetString", event_set_text },
    };
    return FIND(LIST);
}
static const py_type EVENT = { "TGEvent", event_attr };

static void wait_for_it(py_vm *vm, py_val event)
{
    if (bc_script_story_on() && bc_script_story_takes(py_at(py_tied(event), TO), py_at(py_tied(event), ABOUT)))
        return;
    if (g_e.waiting_count < MANY_WAITING) { g_e.waiting[g_e.waiting_count++] = event; return; }
    (void)vm;
    if (!g_e.full_said) LOG_WARN("script", "The mission's scripts are told of more than they hear (said once)");
    g_e.full_said = true;
}
void bc_script_event_again(py_vm *vm, py_val event) { if (py_data(event, &EVENT)) wait_for_it(vm, event); }
FN(add_event)
{
    IDLE;
    if (n && py_data(arg[0], &EVENT)) wait_for_it(vm, arg[0]);
    return py_none();
}

/* --- who hears of it --- */

static bool add_handler(py_vm *vm, py_val who, int type, const char *method, py_val about, bool own)
{
    if (too_many(vm, g_e.handler_count, MANY_HANDLERS, "handlers")) return false;
    if (!py_data(who, &LISTENER)) {
        py_raise(vm, "TypeError", "that hears of nothing");
        return false;
    }
    handler *h = &g_e.handlers[g_e.handler_count++];
    *h = (handler){ .who = who, .about = about.kind == PY_NONE ? nothing() : about, .type = type, .own = own };
    snprintf(h->method, sizeof(h->method), "%s", method);
    return true;
}
/* They are called by their place, so one that goes leaves a gap until nobody is called. */
static void drop_handler(handler *h) { h->type = 0; h->who = h->about = nothing(); }
static void close_gaps(void)
{
    int kept = 0;
    for (int i = 0; i < g_e.handler_count; i++) if (g_e.handlers[i].type) g_e.handlers[kept++] = g_e.handlers[i];
    g_e.handler_count = kept;
}
static py_val remove_handler(py_val who, int type, const char *method, py_val about, bool own)
{
    for (int i = 0; i < g_e.handler_count; i++) {
        handler *h = &g_e.handlers[i];
        if (h->type != type || h->own != own || !py_same(h->who, who) || strcmp(h->method, method)) continue;
        if (!own && (about.kind > PY_NONE) != (h->about.kind != PY_NULL)) continue;
        if (!own && h->about.kind && !py_same(h->about, about)) continue;
        drop_handler(h);
        return py_int(1);
    }
    return py_int(0);
}

FN(listener_new)
{
    IDLE;
    const i32 one = 1;
    return py_host_data(vm, &LISTENER, &one, sizeof(one));
}
FN(listener_is) { IDLE; py_tie(self, n ? arg[0] : py_none()); return py_none(); }
FN(listener_add)
{
    IDLE;
    return add_handler(vm, self, whole(arg, n, 0), n > 1 ? py_text(arg[1]) : "", nothing(), true) ? py_int(1) : nothing();
}
FN(listener_remove) { IDLE; return remove_handler(self, whole(arg, n, 0), n > 1 ? py_text(arg[1]) : "", nothing(), true); }
FN(listener_next) { IDLE; g_e.next_wanted = true; return py_int(1); }
static py_val listener_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetPyWrapper", listener_is }, { "AddPythonMethodHandlerForInstance", listener_add },
        { "RemoveHandlerForInstance", listener_remove }, { "CallNextHandler", listener_next },
    };
    return FIND(LIST);
}
static const py_type LISTENER = { "TGPythonInstanceWrapper", listener_attr };

FN(hear_all)
{
    IDLE;
    return n > 2 && add_handler(vm, arg[1], whole(arg, n, 0), py_text(arg[2]), n > 3 ? arg[3] : nothing(), false)
        ? py_int(1) : n > 2 ? nothing() : py_raise(vm, "TypeError", "what, who and how");
}
FN(hear_no_more)
{
    IDLE;
    return n > 2 ? remove_handler(arg[1], whole(arg, n, 0), py_text(arg[2]), n > 3 ? arg[3] : nothing(), false) : py_int(0);
}

/* A script's method, called from outside. An error of its own is said once for each. */
bool bc_script_call_method(py_val instance, const char *method, const py_val *arg, int n,
                           py_val *result, bool *said)
{
    py_val fn;
    if (!g_e.vm || !py_there(g_e.vm, instance, method, &fn)) return false;
    const bool ok = py_call(g_e.vm, fn, arg, n, result);
    g_e.steps += py_steps(g_e.vm);
    if (!ok && !*said) LOG_WARN("script", "A script's %s failed (said once): %s", method, py_error(g_e.vm));
    if (!ok) *said = true;
    return ok;
}
u32 bc_script_events_steps(void)
{
    const u32 steps = g_e.steps;
    g_e.steps = 0;
    return steps;
}

static void call_handler(int i, py_val event)
{
    const py_val who = g_e.handlers[i].who;
    char method[METHOD_ROOM];
    bool said = g_e.handlers[i].said;
    py_val result;
    memcpy(method, g_e.handlers[i].method, sizeof(method));
    bc_script_call_method(py_tied(who), method, &event, 1, &result, &said);
    if (g_e.handlers[i].type) g_e.handlers[i].said = said;
}

/* To the one it is for: its newest handler, and the one before if that asks for it. Then to
 * everybody who waits for such a one. */
static void deliver(py_val event)
{
    const event_data *e = py_data(event, &EVENT);
    const py_val to = py_at(py_tied(event), TO);
    const int count = g_e.handler_count, type = e->type;    /* one that is added now waits for the next */
    g_e.next_wanted = true;
    for (int i = count - 1; i >= 0 && g_e.next_wanted; i--) {
        const handler *h = &g_e.handlers[i];
        if (h->type != type || !h->own || !py_same(h->who, to)) continue;
        g_e.next_wanted = false;
        call_handler(i, event);
    }
    for (int i = 0; i < count; i++) {
        const handler *h = &g_e.handlers[i];
        if (h->type != type || h->own || (h->about.kind && !py_same(h->about, to))) continue;
        call_handler(i, event);
    }
}

/* Whether anybody waits for this, so that events nobody hears of cost nothing. */
static bool heard(int type)
{
    for (int i = 0; type && i < g_e.handler_count; i++) if (g_e.handlers[i].type == type) return true;
    return false;
}

void bc_script_events_deliver(void)
{
    py_vm *vm = g_e.vm;
    if (!vm || g_e.delivering) return;
    g_e.delivering = true;
    /* What an event causes comes after all that waits; a script that never ends that is cut off. */
    for (int turn = 0; g_e.waiting_count && turn < 2 * MANY_WAITING; turn++) {
        const py_val event = g_e.waiting[0];
        py_keep(vm, "event", event);
        g_e.waiting_count--;
        memmove(&g_e.waiting[0], &g_e.waiting[1], (size_t)g_e.waiting_count * sizeof(g_e.waiting[0]));
        if (heard(((event_data *)py_data(event, &EVENT))->type)) deliver(event);
    }
    g_e.waiting_count = 0;
    g_e.delivering = false;
    py_keep(vm, "event", nothing());
    close_gaps();
}

static void post(const char *kind, py_val from, py_val to, py_val what, const char *words)
{
    const int type = bc_script_event_known(kind);
    if (!heard(type)) return;
    const py_val event = new_event(g_e.vm, type, from, to, what);
    if (words) snprintf(((event_data *)py_data(event, &EVENT))->text, BC_SCRIPT_NAME, "%s", words);
    wait_for_it(g_e.vm, event);
}

/* Every group that is waited for, once each; what for says which of its news it wants to tell. */
static void tell_groups(const char *kind, int what_for, const bc_script_ship_t *ship)
{
    const int type = bc_script_event_known(kind);
    for (int i = 0; type && i < g_e.handler_count; i++) {
        const handler *h = &g_e.handlers[i];
        const bc_script_group_t *g = h->type == type && !h->own ? bc_script_group_of(h->about) : NULL;
        bool before = false;
        for (int k = 0; g && k < i && !before; k++)
            before = g_e.handlers[k].type == type && !g_e.handlers[k].own && py_same(g_e.handlers[k].about, h->about);
        if (g && !before && (g->told & what_for) && bc_script_in_group(h->about, ship->name))
            post(kind, py_none(), h->about, bc_script_a_ship(g_e.vm, ship), NULL);
    }
}

void bc_script_ship_came(const bc_script_ship_t *ship)
{
    if (!g_e.vm) return;
    post("ET_ENTERED_SET", py_none(), bc_script_a_ship(g_e.vm, ship), py_none(), NULL);
    tell_groups("ET_OBJECT_GROUP_OBJECT_ENTERED_SET", BC_GROUP_ENTERED, ship);
}

void bc_script_ship_left(const bc_script_ship_t *ship)
{
    if (!g_e.vm) return;
    bc_script_mission_news("ET_EXITED_SET", ship->id);
    post("ET_EXITED_SET", py_none(), bc_script_a_ship(g_e.vm, ship), py_none(), bc_script_story_players_region());
    tell_groups("ET_OBJECT_GROUP_OBJECT_EXITED_SET", BC_GROUP_EXITED, ship);
}
void bc_script_ship_arrived(const bc_script_ship_t *ship)
{
    if (!g_e.vm) return;
    bc_script_mission_news("ET_ENTERED_SET", ship->id);
    bc_script_ship_came(ship);
    bc_script_mission_news("ET_EXITED_WARP", ship->id);
}

/* It is over with what hung on it. The scripts are told while its row is still there. */
void bc_script_ship_goes(const bc_script_ship_t *ship)
{
    if (!g_e.vm) return;
    const py_val it = bc_script_a_ship(g_e.vm, ship);
    post("ET_EXITED_SET", py_none(), it, py_none(), g_world.name);
    tell_groups("ET_OBJECT_GROUP_OBJECT_EXITED_SET", BC_GROUP_EXITED, ship);
    post("ET_DELETE_OBJECT_PUBLIC", py_none(), it, py_none(), NULL);
    for (int i = g_e.near_count - 1; i >= 0; i--) {
        near_data *close = py_data(g_e.close[i], &CLOSE_BY);
        if (close->ship == ship->id) {
            close->listed = false;
            post("ET_DELETE_OBJECT_PUBLIC", py_none(), g_e.close[i], py_none(), NULL);
            g_e.close[i] = g_e.close[--g_e.near_count];
            continue;
        }
        for (int k = close->count - 1; k >= 0; k--)
            if (close->on[k].ship == ship->id) close->on[k] = close->on[--close->count];
    }
    for (int i = g_e.limit_count - 1; i >= 0; i--)
        if (g_e.limits[i].ship == ship->id) g_e.limits[i] = g_e.limits[--g_e.limit_count];
}
bool bc_script_event_heard(const char *kind) { return g_e.vm && heard(bc_script_event_known(kind)); }
void bc_script_event_post(const char *kind, py_val from, py_val to)
{
    if (g_e.vm) post(kind, from, to, py_none(), NULL);
}

/* --- clocks --- */

#define WITH_CLOCK clock_data *c = py_data(self, &CLOCK); IDLE; \
    if (!c) return py_raise(vm, "TypeError", "not a clock")
FN(clock_new)
{
    IDLE;
    const clock_data c = { 0.0f, 0.0f, 0.0f, false };
    return py_host_data(vm, &CLOCK, &c, sizeof(c));
}
FN(clock_event) { WITH_CLOCK; (void)c; py_tie(self, n ? arg[0] : py_none()); return py_none(); }
FN(clock_start) { WITH_CLOCK; c->at = real(arg, n, 0); return py_none(); }
FN(clock_every) { WITH_CLOCK; c->every = real(arg, n, 0); return py_none(); }
FN(clock_lasts) { WITH_CLOCK; c->until = real(arg, n, 0); return py_none(); }
FN(thing_id) { IDLE; return py_int(py_host_id(self)); }
static py_val clock_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetEvent", clock_event }, { "SetTimerStart", clock_start }, { "SetDelay", clock_every },
        { "SetDuration", clock_lasts }, { "GetObjID", thing_id },
    };
    return FIND(LIST);
}
static const py_type CLOCK = { "TGTimer", clock_attr };

FN(clock_arm)
{
    IDLE;
    clock_data *c = n ? py_data(arg[0], &CLOCK) : NULL;
    if (!c) return py_raise(vm, "TypeError", "not a clock");
    if (c->armed) return py_none();
    if (too_many(vm, g_e.clock_count, MANY_CLOCKS, "timers")) return nothing();
    c->armed = true;
    g_e.clocks[g_e.clock_count++] = arg[0];
    return py_none();
}
static void disarm(int i)
{
    ((clock_data *)py_data(g_e.clocks[i], &CLOCK))->armed = false;
    g_e.clock_count--;
    memmove(&g_e.clocks[i], &g_e.clocks[i + 1], (size_t)(g_e.clock_count - i) * sizeof(g_e.clocks[0]));
}
bool bc_script_clock_stop(i32 id)
{
    for (int i = 0; i < g_e.clock_count; i++) if (py_host_id(g_e.clocks[i]) == id) { disarm(i); return true; }
    return false;
}
FN(clock_stop) { IDLE; return py_int(bc_script_clock_stop(whole(arg, n, 0))); }

static void ring(void)
{
    for (int i = 0; i < g_e.clock_count;) {
        const py_val v = g_e.clocks[i];
        clock_data *c = py_data(v, &CLOCK);
        if (c->at > g_game_time) { i++; continue; }
        if (py_data(py_tied(v), &EVENT)) wait_for_it(g_e.vm, py_tied(v));
        c->at += c->every;
        if (c->every > 0.0f && (c->until < 0.0f || c->at <= c->until)) i++;
        else disarm(i);
    }
}

/* --- what a script looks at again and again --- */

#define WITH_CHECK check_data *c = py_data(self, &CHECK); IDLE; \
    if (!c) return py_raise(vm, "TypeError", "not such a process")
FN(check_new)
{
    IDLE;
    const check_data c = { .next = g_game_time, .listed = true };
    if (too_many(vm, g_e.check_count, MANY_CHECKS, "processes")) return nothing();
    return g_e.checks[g_e.check_count++] = py_host_data(vm, &CHECK, &c, sizeof(c));
}
FN(check_whose) { WITH_CHECK; (void)c; py_tie(self, n ? arg[0] : py_none()); return py_none(); }
FN(check_how) { WITH_CHECK; snprintf(c->method, sizeof(c->method), "%s", n ? py_text(arg[0]) : ""); return py_none(); }
FN(check_every) { WITH_CHECK; c->every = real(arg, n, 0); return py_none(); }
FN(check_whenever) { IDLE; return py_none(); }
static py_val check_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetInstance", check_whose }, { "SetFunction", check_how }, { "SetDelay", check_every },
        { "SetPriority", check_whenever }, { "SetDelayUsesGameTime", check_whenever },
    };
    return FIND(LIST);
}
static const py_type CHECK = { "PythonMethodProcess", check_attr };

static void unlist_check(int i)
{
    ((check_data *)py_data(g_e.checks[i], &CHECK))->listed = false;
    g_e.check_count--;
    memmove(&g_e.checks[i], &g_e.checks[i + 1], (size_t)(g_e.check_count - i) * sizeof(g_e.checks[0]));
}
/* One is over as soon as its object lets go of it, and does not wait to be tidied up. */
static void check_again(void)
{
    static bool said;
    const py_val rest = py_float(0.01);
    g_e.tick++;
    for (int i = 0; i < g_e.check_count;) {
        const py_val v = g_e.checks[i];
        check_data *c = py_data(v, &CHECK);
        if (!py_has(py_tied(v), v)) { unlist_check(i); continue; }
        i++;
        if (g_game_time < c->next || c->ran == g_e.tick) continue;
        py_val result;
        char method[METHOD_ROOM];
        memcpy(method, c->method, sizeof(method));
        c->next = g_game_time + c->every;
        c->ran = g_e.tick;
        py_keep(g_e.vm, "check", v);                /* the call may let go of it */
        bc_script_call_method(py_tied(v), method, &rest, 1, &result, &said);
        if (!c->listed || (i <= g_e.check_count && !py_same(g_e.checks[i - 1], v))) i = 0;
    }
    py_keep(g_e.vm, "check", nothing());
}

/* --- limits a figure crosses --- */

/* A figure of one of a ship's systems, as a share of what it is at most */
FN(watch_from)                                      /* AddRangeCheck(limit, how, event) */
{
    IDLE;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    if (!s || n < 3 || !py_data(arg[2], &EVENT)) return py_raise(vm, "TypeError", "a limit and an event");
    if (too_many(vm, g_e.limit_count, MANY_LIMITS, "limits")) return nothing();
    limit *l = &g_e.limits[g_e.limit_count];
    *l = (limit){ .id = ++g_e.limit_id, .how = whole(arg, n, 1), .ship = s->id, .limit = real(arg, n, 0), .event = arg[2] };
    l->figure = bc_script_figure(py_host_more(self));
    l->above = bc_script_figure_now(s, l->figure) >= l->limit;
    g_e.limit_count++;
    return py_int(l->id);
}
FN(watch_no_more)
{
    IDLE;
    for (int i = 0; n && arg[0].kind == PY_INT && i < g_e.limit_count; i++)
        if (g_e.limits[i].id == arg[0].u.i) { g_e.limits[i] = g_e.limits[--g_e.limit_count]; break; }
    return py_none();
}
FN(watch_now)
{
    IDLE;
    const bc_script_ship_t *s = bc_script_ship_by_id(py_host_id(self));
    return py_float(s ? bc_script_figure_now(s, bc_script_figure(py_host_more(self))) : 0.0);
}
static py_val watcher_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "AddRangeCheck", watch_from }, { "RemoveRangeCheck", watch_no_more },
                                  { "GetWatchedVariable", watch_now } };
    return FIND(LIST);
}
static const py_type WATCHER = { "FloatRangeWatcher", watcher_attr };
py_val bc_script_watcher(py_vm *vm, i32 ship, bc_script_figure_t figure)
{
    return py_host_obj(vm, &WATCHER, ship, bc_script_figure_number(figure));
}

static void check_limits(void)
{
    for (int i = 0; i < g_e.limit_count; i++) {
        limit *l = &g_e.limits[i];
        const bc_script_ship_t *s = bc_script_ship_by_id(l->ship);
        const f32 now = s ? bc_script_figure_now(s, l->figure) : 0.0f;
        const bool above = now >= l->limit;
        if (!s || above == l->above) continue;
        l->above = above;
        if (!(l->how & (above ? 2 : 1))) continue;
        const event_data *e = py_data(l->event, &EVENT);
        const py_val three = py_tied(l->event);
        const py_val it = new_event(g_e.vm, e->type, py_at(three, FROM), py_at(three, TO), py_at(three, ABOUT));
        ((event_data *)py_data(it, &EVENT))->number = now;
        wait_for_it(g_e.vm, it);
    }
}

/* --- who comes near whom --- */

#define WITH_NEAR near_data *c = py_data(self, &CLOSE_BY); IDLE; \
    if (!c) return py_raise(vm, "TypeError", "not a proximity check")
FN(near_new)                                        /* ProximityCheck_Create(type, whom it tells) */
{
    IDLE;
    static near_data c;                             /* too much for the stack */
    memset(&c, 0, sizeof(c));
    c.type = whole(arg, n, 0);
    const py_val v = py_host_data(vm, &CLOSE_BY, &c, sizeof(c));
    py_tie(v, n > 1 ? arg[1] : py_none());
    return v;
}
static int near_place(const near_data *c, i32 ship)
{
    for (int i = 0; i < c->count; i++) if (c->on[i].ship == ship) return i;
    return -1;
}
static void near_unlist(py_val v)
{
    for (int i = 0; i < g_e.near_count; i++)
        if (py_same(g_e.close[i], v)) { g_e.close[i] = g_e.close[--g_e.near_count]; break; }
    ((near_data *)py_data(v, &CLOSE_BY))->listed = false;
}
FN(near_size) { WITH_NEAR; c->radius = real(arg, n, 0); return py_none(); }
FN(near_own_size) { WITH_NEAR; c->own_size = whole(arg, n, 0) != 0; return py_none(); }
FN(near_add)
{
    WITH_NEAR;
    const bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "whom");
    int i = near_place(c, s->id);
    if (i < 0 && c->count < NEAR_SHIPS) i = c->count++;
    if (i < 0) return py_raise(vm, "MemoryError", "too many ships to look at");
    c->on[i].ship = s->id;
    c->on[i].when = whole(arg, n, 1) == NEAR_OUTSIDE ? NEAR_OUTSIDE : NEAR_INSIDE;
    return py_none();
}
FN(near_has) { WITH_NEAR; return py_int(n && near_place(c, py_host_id(arg[0])) >= 0); }
FN(near_when)
{
    WITH_NEAR;
    const int i = n ? near_place(c, py_host_id(arg[0])) : -1;
    return py_int(i < 0 ? NEAR_INVALID : c->on[i].when);
}
FN(near_set_when)
{
    WITH_NEAR;
    const int i = n ? near_place(c, py_host_id(arg[0])) : -1;
    if (i >= 0) c->on[i].when = whole(arg, n, 1) == NEAR_OUTSIDE ? NEAR_OUTSIDE : NEAR_INSIDE;
    return py_none();
}
static void look_at(py_val v, int i)
{
    const near_data *c = py_data(v, &CLOSE_BY);
    const bc_script_ship_t *own = bc_script_ship_by_id(c->ship), *s = bc_script_ship_by_id(c->on[i].ship);
    if (!own || !s) return;
    const bc_ship_state_t *a = &g_peers.peers[own->slot].ship, *b = &g_peers.peers[s->slot].ship;
    if (!bc_same_place(a, b)) return;
    const f32 gap = bc_vec3_len(bc_vec3_sub(a->pos, b->pos)) - c->radius - (c->own_size ? 0.0f : s->radius);
    if ((gap < 0.0f && c->on[i].when == NEAR_INSIDE) || (gap > 0.0f && c->on[i].when == NEAR_OUTSIDE))
        wait_for_it(g_e.vm, new_event(g_e.vm, c->type, v, py_tied(v), bc_script_a_ship(g_e.vm, s)));
}
FN(near_look)
{
    WITH_NEAR;
    const int i = n ? near_place(c, py_host_id(arg[0])) : -1;
    if (i >= 0) look_at(self, i);
    return py_none();
}
/* The original says so as well, and the script lets go of it before it can hear that. */
FN(near_away)
{
    WITH_NEAR;
    (void)c;
    near_unlist(self);
    post("ET_DELETE_OBJECT_PUBLIC", py_none(), self, py_none(), NULL);
    return py_none();
}
FN(near_moves) { IDLE; return py_none(); }
static py_val near_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", thing_id }, { "SetRadius", near_size }, { "SetIgnoreObjectSize", near_own_size },
        { "AddObjectToCheckList", near_add }, { "IsObjectInCheckList", near_has },
        { "GetTriggerType", near_when }, { "SetTriggerType", near_set_when },
        { "CheckProximity", near_look }, { "RemoveAndDelete", near_away }, { "UpdateNodeOnly", near_moves },
    };
    return FIND(LIST);
}
static const py_type CLOSE_BY = { "ProximityCheck", near_attr };

py_val bc_script_near_by_id(i32 id)
{
    for (int i = 0; i < g_e.near_count; i++) if (py_host_id(g_e.close[i]) == id) return g_e.close[i];
    return nothing();
}
bool bc_script_near_attach(py_vm *vm, py_val v, i32 ship)
{
    near_data *c = py_data(v, &CLOSE_BY);
    if (!c) return true;                            /* something for the eye */
    c->ship = ship;
    if (c->listed) return true;
    if (too_many(vm, g_e.near_count, MANY_NEAR, "proximity checks")) return false;
    c->listed = true;
    g_e.close[g_e.near_count++] = v;
    return true;
}
/* So many a tick, in turn. */
static void look_around(void)
{
    const int count = g_e.near_count;
    for (int k = 0; k < count && k < CHECKS_A_TICK; k++) {
        const int at = g_e.near_next++ % count;
        const near_data *c = py_data(g_e.close[at], &CLOSE_BY);
        for (int i = 0; i < c->count; i++) look_at(g_e.close[at], i);
    }
}

/* --- in and out --- */

static bool drop_from(py_val *list, int *count, py_val v)
{
    for (int i = 0; i < *count; i++) {
        if (!py_same(list[i], v)) continue;
        (*count)--;
        memmove(&list[i], &list[i + 1], (size_t)(*count - i) * sizeof(list[0]));
        return true;
    }
    return false;
}
/* Whether bc_script_events_gone() drops the handlers about it when it is given back. A ship or a
 * part of one is only a name for it, made anew each time it is asked for, so its end says nothing. */
static bool ends_are_told(py_val v) { return py_data(v, &CLOSE_BY) || py_data(v, &LISTENER) || bc_script_group_of(v); }

void bc_script_events_gone(py_val v)
{
    if (py_data(v, &CHECK)) { drop_from(g_e.checks, &g_e.check_count, v); return; }
    if (py_data(v, &CLOSE_BY)) drop_from(g_e.close, &g_e.near_count, v);
    if (!ends_are_told(v)) return;
    for (int i = 0; i < g_e.handler_count; i++)
        if (py_same(g_e.handlers[i].who, v) || (g_e.handlers[i].about.kind && py_same(g_e.handlers[i].about, v)))
            drop_handler(&g_e.handlers[i]);
}
void bc_script_events_hold(py_vm *vm)
{
    for (int i = 0; i < g_e.waiting_count; i++) py_hold(vm, g_e.waiting[i]);
    for (int i = 0; i < g_e.clock_count; i++) py_hold(vm, g_e.clocks[i]);
    for (int i = 0; i < g_e.limit_count; i++) py_hold(vm, g_e.limits[i].event);
    for (int i = 0; i < g_e.handler_count; i++) {
        const handler *h = &g_e.handlers[i];
        if (h->about.kind && !ends_are_told(h->about)) py_hold(vm, h->about);     /* a dropped one has none */
    }
}

/* An object is over, whoever may still have it: nothing reaches it any more. */
void bc_script_forget_instance(py_val instance)
{
    for (int i = 0; i < g_e.handler_count; i++)
        if (g_e.handlers[i].type && py_same(py_tied(g_e.handlers[i].who), instance)) drop_handler(&g_e.handlers[i]);
    for (int i = g_e.check_count - 1; i >= 0; i--)
        if (py_same(py_tied(g_e.checks[i]), instance)) unlist_check(i);
    for (int i = g_e.clock_count - 1; i >= 0; i--)
        if (py_same(py_tied(py_at(py_tied(py_tied(g_e.clocks[i])), TO)), instance)) disarm(i);
    for (int i = g_e.limit_count - 1; i >= 0; i--)
        if (py_same(py_tied(py_at(py_tied(g_e.limits[i].event), TO)), instance)) g_e.limits[i] = g_e.limits[--g_e.limit_count];
    for (int i = g_e.near_count - 1; i >= 0; i--)
        if (py_same(py_tied(py_tied(g_e.close[i])), instance)) near_unlist(g_e.close[i]);
}

bool bc_script_events_start(py_vm *vm)
{
    handler *room = g_e.handlers ? g_e.handlers : malloc(MANY_HANDLERS * sizeof(*room));
    memset(&g_e, 0, sizeof(g_e));
    g_e.handlers = room;
    g_e.vm = room ? vm : NULL;
    return room != NULL;
}
void bc_script_events_stop(void)
{
    free(g_e.handlers);
    memset(&g_e, 0, sizeof(g_e));
}

static void tell_changes(void)
{
    const int type = bc_script_event_known("ET_OBJECT_GROUP_CHANGED");
    for (int i = 0; type && i < g_e.handler_count; i++) {
        bc_script_group_t *g = g_e.handlers[i].type == type ? bc_script_group_of(g_e.handlers[i].about) : NULL;
        if (!g || !g->changed) continue;
        g->changed = false;
        if (g->told & BC_GROUP_CHANGED) post("ET_OBJECT_GROUP_CHANGED", py_none(), g_e.handlers[i].about, py_none(), NULL);
    }
}

void bc_script_events_tick(void)
{
    if (!g_e.vm) return;
    ring();
    tell_changes();
    check_limits();
    look_around();
    bc_script_events_deliver();
    check_again();
    bc_script_events_deliver();
}

/* --- App --- */

FN(next_type) { IDLE; return py_int(OWN_EVENTS + g_e.own_events++); }
static py_val check_class_attr(py_vm *vm, py_val self, const char *name)
{
    return !strcmp(name, "__call__") ? py_native(vm, "PythonMethodProcess", check_new, self) : nothing();
}
static const py_type CHECK_CLASS = { "PythonMethodProcess", check_class_attr };
static py_val numbers_attr(py_vm *vm, py_val self, const char *name)
{
    static const number LIST[] = {
        { "TT_INSIDE", NEAR_INSIDE }, { "TT_OUTSIDE", NEAR_OUTSIDE }, { "TT_INVALID", NEAR_INVALID },
        { "FRW_NONE", 0 }, { "FRW_BELOW", 1 }, { "FRW_ABOVE", 2 }, { "FRW_BOTH", 3 },
        { "UNSTOPPABLE", 0 }, { "CRITICAL", 1 }, { "NORMAL", 2 }, { "LOW", 3 },
    };
    (void)vm; (void)self;
    return find_number(LIST, COUNT(LIST), name);
}
static const py_type NUMBERS = { "class", numbers_attr };

/* With the event manager's and the clocks' functions, which are asked of App.g_k... */
py_val bc_script_events_manager(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "AddBroadcastPythonMethodHandler", hear_all }, { "AddTimer", clock_arm },
        { "RemoveTimer", clock_stop }, { "DeleteTimer", clock_stop }, { "AddEvent", add_event },
        { "RemoveBroadcastHandler", hear_no_more },
    };
    const py_val self = py_none();
    return FIND(LIST);
}
py_val bc_script_events_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "TGEvent_Create", event_new }, { "TGFloatEvent_Create", event_new }, { "TGIntEvent_Create", event_new },
        { "TGStringEvent_Create", event_new }, { "TGObjPtrEvent_Create", event_new }, { "TGBoolEvent_Create", event_new },
        { "TGPythonInstanceWrapper", listener_new }, { "TGTimer_Create", clock_new },
        { "ProximityCheck_Create", near_new }, { "UtopiaModule_GetNextEventType", next_type },
    };
    const py_val self = py_none();
    if (!strcmp(name, "PythonMethodProcess")) return py_host_obj(vm, &CHECK_CLASS, 0, 0);
    if (!strcmp(name, "ProximityCheck") || !strcmp(name, "FloatRangeWatcher") || !strcmp(name, "TimeSliceProcess"))
        return py_host_obj(vm, &NUMBERS, 0, 0);
    if (!strncmp(name, "ET_", 3)) return bc_script_event_kind(name) > 0 ? py_int(bc_script_event_kind(name)) : nothing();
    return FIND(LIST);
}
