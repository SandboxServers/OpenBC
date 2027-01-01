/* What the script of a hit has put off. Some weapons do their work for a while only: the
 * script halves a system, and sets a clock that gives it back. In the game that is a timer
 * with an event for the ship, and a handler of the ship's for events of that number. Here
 * both are plain numbers and names, so nothing keeps a ship or a script alive that is gone. */
#include "server_script_inside.h"
#include "server_script_later.h"

#include "openbc/log.h"
#include "openbc/server_state.h"

#include <stdio.h>

enum { CLOCKS = 256, WAITERS = 1024, NAME_ROOM = 96 };
#define OWN_EVENTS 200000                       /* UtopiaModule_GetNextEventType() counts from here */

typedef struct { i32 ship; int type; } event_data;
typedef struct { f32 at, every, until; bool set; } clock_data;
typedef struct { f32 at, every, until; i32 ship; int type; } clock_row;
typedef struct { i32 ship; int type; char fn[NAME_ROOM]; } waiter;
typedef struct { clock_row clock[CLOCKS]; waiter wait[WAITERS]; int clocks, waiters; } rows;

static rows g_now, g_marked;
static int g_types;
static bool g_full_said;

void bc_script_later_forget(void)
{
    g_now.clocks = g_now.waiters = g_marked.clocks = g_marked.waiters = g_types = 0;
    g_full_said = false;
}
static void copy_rows(rows *to, const rows *from)
{
    memcpy(to->clock, from->clock, (size_t)from->clocks * sizeof(from->clock[0]));
    memcpy(to->wait, from->wait, (size_t)from->waiters * sizeof(from->wait[0]));
    to->clocks = from->clocks;
    to->waiters = from->waiters;
}
void bc_script_later_mark(void) { copy_rows(&g_marked, &g_now); }
void bc_script_later_undo(void) { copy_rows(&g_now, &g_marked); }

/* --- an event, and the clock that sends it --- */

static const py_type EVENT, CLOCK;

FN(event_new)
{
    IDLE;
    const event_data e = { -1, 0 };
    return py_host_data(vm, &EVENT, &e, sizeof(e));
}
#define WITH_EVENT event_data *e = py_data(self, &EVENT); IDLE; \
    if (!e) return py_raise(vm, "TypeError", "not an event")
FN(event_type) { WITH_EVENT; return py_int(e->type); }
FN(event_set_type) { WITH_EVENT; e->type = whole(arg, n, 0); return py_none(); }
FN(event_set_to)
{
    WITH_EVENT;
    const py_type *t = n ? py_host_type(arg[0]) : NULL;
    e->ship = t && !strcmp(t->name, "ShipClass") ? py_host_id(arg[0]) : -1;
    return py_none();
}
static py_val event_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetEventType", event_type }, { "SetEventType", event_set_type }, { "SetDestination", event_set_to },
    };
    return FIND(LIST);
}
static const py_type EVENT = { "TGEvent", event_attr };

FN(clock_new)
{
    IDLE;
    const clock_data c = { 0.0f, 0.0f, 0.0f, false };
    return py_host_data(vm, &CLOCK, &c, sizeof(c));
}
#define WITH_CLOCK clock_data *c = py_data(self, &CLOCK); IDLE; \
    if (!c) return py_raise(vm, "TypeError", "not a clock")
FN(clock_event) { WITH_CLOCK; (void)c; py_tie(self, n ? arg[0] : py_none()); return py_none(); }
FN(clock_start) { WITH_CLOCK; c->at = real(arg, n, 0); return py_none(); }
FN(clock_every) { WITH_CLOCK; c->every = real(arg, n, 0); return py_none(); }
FN(clock_lasts) { WITH_CLOCK; c->until = real(arg, n, 0); return py_none(); }
static py_val clock_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetEvent", clock_event }, { "SetTimerStart", clock_start }, { "SetDelay", clock_every },
        { "SetDuration", clock_lasts },
    };
    return FIND(LIST);
}
static const py_type CLOCK = { "TGTimer", clock_attr };

/* What the clock is to send is written down now; one without an event for a ship sends nothing. */
FN(add_timer)
{
    IDLE;
    clock_data *c = n ? py_data(arg[0], &CLOCK) : NULL;
    if (!c) return py_raise(vm, "TypeError", "not a clock");
    const event_data *e = py_data(py_tied(arg[0]), &EVENT);
    if (c->set || !e || e->ship < 0) return py_none();
    if (g_now.clocks == CLOCKS) return py_raise(vm, "MemoryError", "too many timers");
    c->set = true;
    g_now.clock[g_now.clocks++] = (clock_row){ c->at, c->every, c->until, e->ship, e->type };
    return py_none();
}
static py_val timers_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "AddTimer", add_timer } };
    return FIND(LIST);
}
static const py_type TIMERS = { "TGTimerManager", timers_attr };

FN(game_time) { IDLE; return py_float(g_game_time); }
static py_val utopia_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetGameTime", game_time } };
    return FIND(LIST);
}
static const py_type UTOPIA = { "UtopiaModule", utopia_attr };

FN(next_type) { IDLE; return py_int(OWN_EVENTS + g_types++); }

py_val bc_script_later_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "TGEvent_Create", event_new }, { "TGIntEvent_Create", event_new }, { "TGTimer_Create", clock_new },
        { "UtopiaModule_GetNextEventType", next_type },
    };
    const py_val self = nothing();
    if (!strcmp(name, "g_kUtopiaModule")) return py_host_obj(vm, &UTOPIA, 0, 0);
    if (!strcmp(name, "g_kTimerManager")) return py_host_obj(vm, &TIMERS, 0, 0);
    return FIND(LIST);
}

/* --- who waits at a ship --- */

static void drop_waiter(int i)
{
    g_now.waiters--;
    memmove(&g_now.wait[i], &g_now.wait[i + 1], (size_t)(g_now.waiters - i) * sizeof(g_now.wait[0]));
}
/* A mod forgets some of its own for good, as when two ships are hit at once. The oldest goes
 * when there is no more room: its event was sent long ago. */
FN(add_handler)
{
    IDLE;
    const char *fn = n > 1 ? py_text(arg[1]) : "";
    if (!fn[0] || strlen(fn) >= NAME_ROOM) return py_raise(vm, "ValueError", "not the name of a function");
    if (g_now.waiters == WAITERS) {
        drop_waiter(0);
        if (!g_full_said) LOG_WARN("script", "The scripts of the hits wait for %d things at once: the oldest "
                                   "are forgotten (said once)", WAITERS);
        g_full_said = true;
    }
    waiter *w = &g_now.wait[g_now.waiters++];
    w->ship = py_host_id(self);
    w->type = whole(arg, n, 0);
    snprintf(w->fn, sizeof(w->fn), "%s", fn);
    return py_none();
}
FN(remove_handler)
{
    IDLE;
    const char *fn = n > 1 ? py_text(arg[1]) : "";
    for (int i = 0; i < g_now.waiters; i++) {
        const waiter *w = &g_now.wait[i];
        if (w->ship != py_host_id(self) || w->type != whole(arg, n, 0) || strcmp(w->fn, fn)) continue;
        drop_waiter(i);
        break;
    }
    return py_none();
}
py_val bc_script_later_ship(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "AddPythonFuncHandlerForInstance", add_handler }, { "RemoveHandlerForInstance", remove_handler },
    };
    return FIND(LIST);
}

bool bc_script_later_due(f32 now, bool all, i32 *ship, int *type)
{
    for (int i = 0; i < g_now.clocks; i++) {
        clock_row *c = &g_now.clock[i];
        if (!all && c->at > now) continue;
        *ship = c->ship;
        *type = c->type;
        /* One that goes on never rings twice in a tick, however short its time. */
        const f32 next = c->at + c->every > now ? c->at + c->every : now + 0.001f;
        if (!all && c->every > 0.0f && (c->until < 0.0f || next <= c->until)) {
            c->at = next;
            return true;
        }
        g_now.clocks--;
        memmove(c, c + 1, (size_t)(g_now.clocks - i) * sizeof(*c));
        return true;
    }
    return false;
}
const char *bc_script_later_waits(i32 ship, int type, int i)
{
    for (int k = 0; k < g_now.waiters; k++)
        if (g_now.wait[k].ship == ship && g_now.wait[k].type == type && i-- == 0) return g_now.wait[k].fn;
    return NULL;
}
bool bc_script_later_any(void) { return g_now.clocks || g_now.waiters; }

void bc_script_later_tidy(bool (*there)(i32 ship))
{
    int kept = 0;
    for (int i = 0; i < g_now.clocks; i++) if (there(g_now.clock[i].ship)) g_now.clock[kept++] = g_now.clock[i];
    g_now.clocks = kept;
    kept = 0;
    for (int i = 0; i < g_now.waiters; i++) if (there(g_now.wait[i].ship)) {
        if (kept != i) g_now.wait[kept] = g_now.wait[i];
        kept++;
    }
    g_now.waiters = kept;
}
