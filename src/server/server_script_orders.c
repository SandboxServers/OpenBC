/* The orders a mission's scripts give the ships that are nobody's.
 *
 * What is asked when is orders.c's to say. Here is who answers: the script's own object behind
 * each order and condition, and what App has to put them together. A script that is asked may
 * change the tree it is in; but a ship's whole orders are changed only once nobody is asked,
 * and an object that has gone is told so then, too. */
#include "server_script_inside.h"
#include "openbc/log.h"
#include "openbc/server_state.h"

#include <stdio.h>
#include <stdlib.h>

enum { MANY_GIVEN = 64, MANY_RULES = 64, MANY_SETS = 32, MANY_CREATORS = 512, IN_A_TREE = 512,
       NAME_ROOM = 64, MODULE_ROOM = 96, ORDER_CALL = 100000 };

/* Which of its hooks an object has */
enum { ON_ACTIVATE = 1, ON_DEACTIVATE = 2, ON_FOCUS = 4, ON_NO_FOCUS = 8, ON_RESET = 16, SAYS_WHEN = 32 };
static const struct { u8 bit; const char *name; } HOOKS[] = {
    { ON_ACTIVATE, "Activate" }, { ON_DEACTIVATE, "Deactivate" }, { ON_FOCUS, "GotFocus" },
    { ON_NO_FOCUS, "LostFocus" }, { ON_RESET, "Reset" }, { SAYS_WHEN, "GetNextUpdateTime" },
};

typedef struct {
    i32    id;
    py_val script;                                  /* its object */
    py_val outside;                                 /* what others may call: (name, whose or None, method) */
    py_val blocks;                                  /* a builder's: [name, function, needs, things, result] */
    char   text[MODULE_ROOM];                       /* a builder's module, a preprocessor's method */
    u8     hooks;
    bool   said, dead;                              /* its error was told of; it is not asked again */
    bc_script_native_t native;
} row;

static struct {
    py_vm *vm;
    bc_orders_t *orders;
    row order[BC_MAX_ORDERS], condition[BC_MAX_CONDITIONS];
    py_val bury[BC_MAX_ORDERS + BC_MAX_CONDITIONS]; /* objects whose order has gone */
    int bury_count;
    struct { i32 ship, order; } given[MANY_GIVEN];  /* to be done when nobody is asked */
    int given_count;
    struct { py_val creator; i32 condition; } tells[MANY_CREATORS];
    int tell_count;
    u32 steps, may_take;                            /* in this tick */
    bool full_said;
} *g_o;

static const py_type ORDER, CONDITION, CREATOR, FUZZY;

/* --- rows --- */

static row *row_of(i32 id)
{
    const bool condition = (id & 0x40000000) != 0;
    row *r = condition ? &g_o->condition[id & (BC_MAX_CONDITIONS - 1)] : &g_o->order[id & (BC_MAX_ORDERS - 1)];
    return id && r->id == id ? r : NULL;
}
static row *new_row(i32 id)
{
    row *r = id & 0x40000000 ? &g_o->condition[id & (BC_MAX_CONDITIONS - 1)] : &g_o->order[id & (BC_MAX_ORDERS - 1)];
    memset(r, 0, sizeof(*r));
    r->id = id;
    return r;
}
/* Its last words come later, but it hears nothing more from now on, not even of what is
 * on its way: the game has done away with it at once. */
static void to_bury(py_val script)
{
    if (script.kind == PY_INSTANCE) bc_script_forget_instance(script);
    if (script.kind == PY_INSTANCE && g_o->bury_count < (int)COUNT(g_o->bury)) g_o->bury[g_o->bury_count++] = script;
}
static void has_script(row *r, py_val script)
{
    if (r->script.kind && !py_same(r->script, script)) to_bury(r->script);
    r->script = script;
    r->hooks = 0;
    r->dead = r->said = false;
    py_val fn;
    for (size_t i = 0; i < COUNT(HOOKS); i++) if (py_there(g_o->vm, script, HOOKS[i].name, &fn)) r->hooks |= HOOKS[i].bit;
}

/* --- what orders.c asks, always from outside a script --- */

static bool ask(row *r, const char *method, const py_val *arg, int n, py_val *result)
{
    const i32 id = r->id;
    bool said = r->said;
    const bool good = bc_script_call_method(r->script, method, arg, n, result, &said);
    g_o->steps += py_steps(g_o->vm);
    if ((r = row_of(id)) != NULL) r->said = said;   /* it may have gone meanwhile */
    return good;
}
static void hook(i32 id, u8 which)
{
    row *r = row_of(id);
    py_val result;
    if (!r || r->dead || !(r->hooks & which)) return;
    for (size_t i = 0; i < COUNT(HOOKS); i++)
        if (HOOKS[i].bit == which && !ask(r, HOOKS[i].name, NULL, 0, &result)) {
            r = row_of(id);
            if (r) r->hooks &= (u8)~which;          /* it fails the same way each time */
            return;
        }
}

static py_val an_order(py_vm *vm, i32 id);

/* What the game does itself for a script; as if the script did it, for its limits and errors */
FN(native_run)
{
    IDLE;
    const i32 id = py_host_id(self);
    const row *r = row_of(id);
    return r ? bc_script_native_update(vm, id, bc_order_owner(g_o->orders, id), r->script) : py_int(BC_PS_DONE);
}

static bool order_update(void *ctx, i32 id, int *answer)
{
    row *r = row_of(id);
    const bool plain = bc_order_kind(g_o->orders, id) == BC_ORDER_PLAIN;
    py_val result = py_none();
    (void)ctx;
    if (!r || !r->script.kind) return false;
    if (r->native) {
        const py_val run = py_native(g_o->vm, "of the game's own", native_run, an_order(g_o->vm, id));
        const bool good = py_call(g_o->vm, run, NULL, 0, &result);
        g_o->steps += py_steps(g_o->vm);
        r = row_of(id);
        if (!good && r && !r->said) {
            LOG_WARN("script", "A ship's order failed (said once for each): %s", py_error(g_o->vm));
            r->said = true;
        }
        if (!good) return false;
    } else if (plain) {
        if (!ask(r, "Update", NULL, 0, &result)) return false;
    } else {
        const py_val until = py_float((double)g_game_time + 0.01);
        if (!ask(r, r->text, &until, 1, &result)) return false;
    }
    if (result.kind != PY_INT) return false;
    *answer = result.u.i;
    return true;
}
static f32 order_again_in(void *ctx, i32 id)
{
    row *r = row_of(id);
    py_val result;
    (void)ctx;
    if (!r) return 0.0f;
    if (r->native) return bc_script_native_again_in(id);
    if (!(r->hooks & SAYS_WHEN)) return -1.0f;
    if (!ask(r, "GetNextUpdateTime", NULL, 0, &result)) return 0.0f;
    const double v = py_number(result, 0.0);
    return v > -1.0 && v < 1e6 ? (f32)v : 0.0f;
}
static void order_news(void *ctx, i32 id, bc_order_news_t what)
{
    static const u8 WHICH[] = { [BC_ORDER_ACTIVE] = ON_ACTIVATE, [BC_ORDER_INACTIVE] = ON_DEACTIVATE,
                                [BC_ORDER_GOT_FOCUS] = ON_FOCUS, [BC_ORDER_LOST_FOCUS] = ON_NO_FOCUS,
                                [BC_ORDER_RESET] = ON_RESET };
    (void)ctx;
    hook(id, WHICH[what]);
}
static void condition_news(void *ctx, i32 id, bool active)
{
    (void)ctx;
    hook(id, active ? ON_ACTIVATE : ON_DEACTIVATE);
}
static int dice(void *ctx, int below) { (void)ctx; return bc_script_random(below); }

static void order_gone(void *ctx, i32 id)
{
    row *r = row_of(id);
    (void)ctx;
    if (!r) return;
    if (r->native) bc_script_native_gone(id);
    to_bury(r->script);
    memset(r, 0, sizeof(*r));
    for (int i = g_o->tell_count - 1; i >= 0; i--)
        if (g_o->tells[i].condition == id) g_o->tells[i] = g_o->tells[--g_o->tell_count];
}
static void order_over(void *ctx, i32 owner, i32 id, bool for_good)
{
    (void)ctx; (void)owner; (void)id; (void)for_good;
}
static bool may_go_on(void *ctx)
{
    (void)ctx;
    if (g_o->steps < g_o->may_take) return true;
    if (!g_o->full_said) LOG_WARN("script", "The ships' orders have used up their time in this tick: "
                                  "the rest get their turn later (said once)");
    g_o->full_said = true;
    return false;
}

/* --- a builder: functions of its module, each makes an order out of those before it --- */

enum { B_NAME, B_FUNCTION, B_NEEDS, B_THINGS, B_RESULT };

static int block_of(const row *r, const char *name)
{
    for (int i = 0; i < py_len(r->blocks); i++)
        if (!strcmp(py_text(py_at(py_at(r->blocks, i), B_NAME)), name)) return i;
    return -1;
}
static py_val result_of(const row *r, int block) { return py_at(py_at(r->blocks, block), B_RESULT); }

static bool fails(row *r, const char *what)
{
    if (!r->said) LOG_WARN("script", "An order cannot be put together (said once for each): %s", what);
    r->said = true;
    return false;
}
static bool order_build(void *ctx, i32 id)
{
    enum { MOST = 32 };
    row *r = row_of(id);
    py_val arg[MOST], m, fn, made;
    char function[NAME_ROOM];
    int next = 0, n = 0;
    (void)ctx;
    if (!r) return false;
    const int blocks = py_len(r->blocks);
    while (next < blocks && result_of(r, next).kind != PY_NONE) next++;
    if (next == blocks) return fails(r, "it has no blocks");
    const bc_script_ship_t *ship = bc_script_ship_by_id(bc_order_owner(g_o->orders, id));
    if (!ship) return false;
    const py_val block = py_at(r->blocks, next), needs = py_at(block, B_NEEDS), things = py_at(block, B_THINGS);
    if (1 + py_len(needs) + py_len(things) > MOST) return fails(r, "a block needs too much");
    n = 1;
    for (int i = 0; i < py_len(needs); i++) {
        const int b = block_of(r, py_text(py_at(needs, i)));
        if (b < 0 || result_of(r, b).kind == PY_NONE) return fails(r, "a block needs one that isn't there yet");
        arg[n++] = result_of(r, b);
    }
    for (int i = 0; i < py_len(things); i++) arg[n++] = py_at(things, i);
    snprintf(function, sizeof(function), "%s", py_text(py_at(block, B_FUNCTION)));
    bool good = py_import(g_o->vm, r->text, &m) && py_get(g_o->vm, m, function, &fn);
    if (good) {
        arg[0] = bc_script_a_ship(g_o->vm, ship);   /* made now, as each call tidies up after it */
        good = py_call(g_o->vm, fn, arg, n, &made);
    }
    g_o->steps += py_steps(g_o->vm);
    r = row_of(id);
    if (!r) return false;
    if (!good) return fails(r, py_error(g_o->vm));
    if (py_host_type(made) != &ORDER) return fails(r, "a block is no order");
    py_cut(block, B_RESULT);
    py_append(g_o->vm, block, made);
    if (next + 1 < blocks) return true;
    return bc_order_put(g_o->orders, id, py_host_id(made), 0) || fails(r, "its order cannot be used");
}

/* --- an order, to a script --- */

#define WITH_ORDER row *r = row_of(py_host_id(self)); IDLE; \
    if (!r) return py_raise(vm, "RuntimeError", "that order is gone")

static py_val an_order(py_vm *vm, i32 id) { return id ? py_host_obj(vm, &ORDER, id, 0) : py_none(); }
static i32 order_in(const py_val *arg, int n, int i)
{
    return i < n && py_host_type(arg[i]) == &ORDER ? py_host_id(arg[i]) : 0;
}

FN(order_id) { IDLE; return py_int(py_host_id(self)); }
FN(order_ship)
{
    IDLE;
    return bc_script_a_ship(vm, bc_script_ship_by_id(bc_order_owner(g_o->orders, py_host_id(self))));
}
FN(order_script) { WITH_ORDER; return r->script.kind ? r->script : py_none(); }
FN(order_stop) { WITH_ORDER; r->hooks &= (u8)~ON_ACTIVATE; return py_none(); }
FN(order_interruptable)
{
    WITH_ORDER;
    bc_order_interruptable(g_o->orders, r->id, n && py_true(vm, arg[0]));
    return py_none();
}
FN(order_is_active) { IDLE; return py_int(bc_order_active(g_o->orders, py_host_id(self))); }
FN(order_has_focus) { IDLE; return py_int(bc_order_focus(g_o->orders, py_host_id(self))); }
FN(order_is_dormant) { WITH_ORDER; return py_int(bc_order_dormant(g_o->orders, r->id)); }
FN(order_now) { WITH_ORDER; bc_order_ask_now(g_o->orders, r->id); return py_none(); }
FN(order_force)
{
    WITH_ORDER;
    const i32 how = whole(arg, n, 0);
    if (how < BC_FDS_NORMAL || how > BC_FDS_FALSE) return py_raise(vm, "ValueError", "no such status");
    bc_order_force(g_o->orders, r->id, (bc_order_forced_t)how);
    return py_none();
}
static py_val tree(py_vm *vm, i32 id, bool focus)
{
    static i32 all[IN_A_TREE];                      /* too much for the stack */
    static py_val them[IN_A_TREE];
    const int count = bc_order_tree(g_o->orders, id, focus, all, IN_A_TREE);
    for (int i = 0; i < count; i++) them[i] = an_order(vm, all[i]);
    return py_list(vm, them, count);
}
FN(order_tree) { WITH_ORDER; return tree(vm, r->id, false); }
FN(order_tree_focus) { WITH_ORDER; return tree(vm, r->id, true); }

/* SetScriptModule("Stay"): AI.PlainAI.Stay has a class of that name, made with the order. */
FN(order_module)
{
    WITH_ORDER;
    const i32 id = r->id;
    const char *name = n ? py_text(arg[0]) : "";
    char module[MODULE_ROOM];
    py_val m, cls;
    snprintf(module, sizeof(module), "AI.PlainAI.%s", name);
    if (!py_import(vm, module, &m) || !py_get(vm, m, name, &cls)) return nothing();
    const py_val script = py_apply(vm, cls, &self, 1);
    if (!script.kind) return nothing();
    if (script.kind != PY_INSTANCE) return py_raise(vm, "TypeError", "%s is no class", name);
    if ((r = row_of(id)) != NULL) has_script(r, script);
    return py_int(1);
}
FN(order_instance)
{
    WITH_ORDER;
    if (!n || arg[0].kind != PY_INSTANCE) return py_raise(vm, "TypeError", "an object of a script's");
    has_script(r, arg[0]);
    return py_none();
}

/* --- what others may call of it --- */

static py_val word(py_vm *vm, py_val dict, const char *key)     /* None: it is not there */
{
    py_val get;
    const py_val k = py_str(vm, key);
    if (dict.kind != PY_DICT) return py_raise(vm, "TypeError", "what is it called there");
    return py_get(vm, dict, "get", &get) ? py_apply(vm, get, &k, 1) : nothing();
}
/* An order has one function by a name, and each of its conditions has one more. */
FN(order_offers)
{
    WITH_ORDER;
    const i32 id = r->id;
    if (n < 2) return py_raise(vm, "TypeError", "a name, and what it is there");
    py_val method = word(vm, arg[1], "Name");
    const py_val whose = method.kind ? word(vm, arg[1], "CodeID") : nothing();
    if (method.kind == PY_NONE) method = word(vm, arg[1], "FunctionName");
    if (!method.kind || !whose.kind) return nothing();
    const py_val one[3] = { arg[0], whose, method };
    if ((r = row_of(id)) == NULL) return py_none();
    if (!r->outside.kind) r->outside = py_list(vm, NULL, 0);
    for (int i = py_len(r->outside) - 1; i >= 0; i--) {
        const py_val had = py_at(r->outside, i);
        if (!strcmp(py_text(py_at(had, 0)), py_text(arg[0])) && py_same(py_at(had, 1), whose)) py_cut_one(r->outside, i);
    }
    if (py_len(r->outside) >= 64) return py_raise(vm, "MemoryError", "too many functions");
    py_append(vm, r->outside, py_tuple(vm, one, 3));
    return py_none();
}
bool bc_script_order_calls(py_vm *vm, i32 id, const char *name, const py_val *arg, int n)
{
    const row *r = row_of(id);
    if (r && r->native) return n != 1 || strcmp(name, "SetTarget") || bc_script_native_at(vm, id, arg[0]);
    if (!r || !r->outside.kind) return true;
    const py_val all = r->outside;                  /* the row may go while they are called */
    for (int i = 0; i < py_len(all); i++) {
        const py_val one = py_at(all, i), whose = py_at(one, 1);
        if (strcmp(py_text(py_at(one, 0)), name)) continue;
        r = row_of(whose.kind == PY_INT ? whose.u.i : id);
        py_val fn;
        if (!r || !r->script.kind) continue;
        if (!py_there(vm, r->script, py_text(py_at(one, 2)), &fn)) {
            py_raise(vm, "AttributeError", "%s", py_text(py_at(one, 2)));
            return false;
        }
        if (!py_apply(vm, fn, arg, n).kind) return false;
    }
    return true;
}
FN(order_calls)
{
    WITH_ORDER;
    if (!n) return py_raise(vm, "TypeError", "which function");
    return bc_script_order_calls(vm, r->id, py_text(arg[0]), arg + 1, n - 1) ? py_none() : nothing();
}

/* --- putting them together --- */

static py_val put(py_vm *vm, i32 into, i32 id, int priority)
{
    if (bc_order_put(g_o->orders, into, id, priority)) return py_none();
    return py_raise(vm, "ValueError", "that order cannot go in there");
}
FN(order_add)
{
    WITH_ORDER;
    const i32 id = order_in(arg, n, 0);
    return id ? put(vm, r->id, id, whole(arg, n, 1)) : py_raise(vm, "TypeError", "which order");
}
FN(order_remove)
{
    WITH_ORDER;
    return py_int(bc_order_take(g_o->orders, r->id, order_in(arg, n, 0)));
}
/* What the server fires itself, and what is only for the eye, is no order: it holds nothing then. */
FN(order_holds)
{
    WITH_ORDER;
    const i32 id = order_in(arg, n, 0);
    return id ? put(vm, r->id, id, 0) : py_none();
}
FN(order_loops)
{
    WITH_ORDER;
    const int loops = whole(arg, n, 0);
    bc_order_sequence(g_o->orders, r->id, &loops, NULL, NULL, NULL);
    return py_none();
}
#define A_SWITCH(name, a, b, c) FN(name) { WITH_ORDER; const bool yes = n && py_true(vm, arg[0]); \
    bc_order_sequence(g_o->orders, r->id, NULL, a, b, c); return py_none(); }
A_SWITCH(order_resets, &yes, NULL, NULL)
A_SWITCH(order_double_check, NULL, &yes, NULL)
A_SWITCH(order_skips, NULL, NULL, &yes)

/* SetPreprocessingMethod(object, "Update"). The game's own few that would cost a script most of
 * its time are done here, by what their objects say; any other is asked. */
FN(order_before)
{
    WITH_ORDER;
    const i32 id = r->id;
    py_val fn;
    if (!n || arg[0].kind != PY_INSTANCE) return py_raise(vm, "TypeError", "an object of a script's");
    has_script(r, arg[0]);
    snprintf(r->text, sizeof(r->text), "%s", n > 1 ? py_text(arg[1]) : "Update");
    r->native = bc_script_native_kind(arg[0]);
    if (!py_put(vm, arg[0], "pCodeAI", self)) return nothing();
    if (r->native) {
        r->hooks = 0;
        return bc_script_native_set(vm, r->native, id, arg[0]) ? py_none() : nothing();
    }
    if (py_there(vm, arg[0], "CodeAISet", &fn) && !py_apply(vm, fn, NULL, 0).kind) return nothing();
    return py_none();
}

FN(order_block)                                     /* AddAIBlock(name, function) */
{
    WITH_ORDER;
    if (n < 2 || arg[0].kind != PY_STR) return py_raise(vm, "TypeError", "a name and a function");
    if (py_len(r->blocks) >= 128) return py_raise(vm, "MemoryError", "too many blocks");
    if (!r->blocks.kind) r->blocks = py_list(vm, NULL, 0);
    const py_val five[5] = { arg[0], arg[1], py_list(vm, NULL, 0), py_list(vm, NULL, 0), py_none() };
    py_append(vm, r->blocks, py_list(vm, five, 5));
    return py_none();
}
static py_val needs(py_vm *vm, const row *r, const py_val *arg, int n, int which, int from)
{
    const int b = n > from ? block_of(r, py_text(arg[0])) : -1;
    if (b < 0) return py_raise(vm, "ValueError", "no such block");
    const py_val list = py_at(py_at(r->blocks, b), which);
    if (py_len(list) >= 32) return py_raise(vm, "MemoryError", "a block needs too much");
    py_append(vm, list, arg[from]);
    return py_none();
}
FN(order_needs) { WITH_ORDER; return needs(vm, r, arg, n, B_NEEDS, 1); }
FN(order_needs_thing) { WITH_ORDER; return needs(vm, r, arg, n, B_THINGS, 2); }

FN(order_condition)
{
    WITH_ORDER;
    const i32 id = r->id, condition = n && py_host_type(arg[0]) == &CONDITION ? py_host_id(arg[0]) : 0;
    if (!condition) return py_raise(vm, "TypeError", "which condition");
    if (!bc_order_condition(g_o->orders, id, condition)) return py_raise(vm, "ValueError", "that condition cannot go in there");
    const row *c = row_of(condition);
    py_val fn;
    if (c && c->script.kind && py_there(vm, c->script, "RegisterExternalFunctions", &fn) &&
        !py_apply(vm, fn, &self, 1).kind) return nothing();
    return py_none();
}
/* The function is asked once for every way its conditions can be, not each time. */
FN(order_judges)
{
    WITH_ORDER;
    u8 table[1 << BC_ORDER_CONDITIONS];
    py_val is[BC_ORDER_CONDITIONS];
    const i32 id = r->id;
    const int count = bc_order_condition_count(g_o->orders, id);
    if (!n) return py_raise(vm, "TypeError", "which function");
    for (int way = 0; way < 1 << count; way++) {
        for (int i = 0; i < count; i++) is[i] = py_int(way >> i & 1);
        const py_val says = py_apply(vm, arg[0], is, count);
        if (!says.kind) return nothing();
        table[way] = says.kind == PY_INT && says.u.i >= 0 && says.u.i < BC_US_INVALID ? (u8)says.u.i : BC_US_INVALID;
    }
    bc_order_table(g_o->orders, id, table, count);
    return py_none();
}

static py_val order_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetID", order_id }, { "GetObjID", order_id }, { "GetShip", order_ship }, { "GetObject", order_ship },
        { "GetScriptInstance", order_script }, { "GetPreprocessingInstance", order_script },
        { "SetScriptModule", order_module }, { "SetScriptInstance", order_instance },
        { "StopCallingActivate", order_stop }, { "SetInterruptable", order_interruptable },
        { "IsActive", order_is_active }, { "HasFocus", order_has_focus }, { "IsDormant", order_is_dormant },
        { "ForceUpdate", order_now }, { "ForceDormantStatus", order_force },
        { "GetAllAIsInTree", order_tree }, { "GetFocusAIs", order_tree_focus },
        { "RegisterExternalFunction", order_offers }, { "CallExternalFunction", order_calls },
        { "AddAI", order_add }, { "RemoveAI", order_remove }, { "SetContainedAI", order_holds },
        { "SetLoopCount", order_loops }, { "SetResetIfInterrupted", order_resets },
        { "SetDoubleCheckAllDone", order_double_check }, { "SetSkipDormant", order_skips },
        { "SetPreprocessingMethod", order_before }, { "AddAIBlock", order_block },
        { "AddDependency", order_needs }, { "AddDependencyObject", order_needs_thing },
        { "AddCondition", order_condition }, { "SetEvaluationFunction", order_judges },
    };
    return FIND(LIST);
}
static const py_type ORDER = { "ArtificialIntelligence", order_attr };

static py_val make(py_vm *vm, const py_val *arg, int n, bc_order_kind_t kind)
{
    const bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "whose order");
    const i32 id = bc_order_make(g_o->orders, kind, s->id);
    if (!id) return py_raise(vm, "MemoryError", "too many orders");
    row *r = new_row(id);
    if (kind == BC_ORDER_BUILDER) snprintf(r->text, sizeof(r->text), "%s", n > 2 ? py_text(arg[2]) : "");
    return an_order(vm, id);
}
FN(make_plain) { IDLE; return make(vm, arg, n, BC_ORDER_PLAIN); }
FN(make_priorities) { IDLE; return make(vm, arg, n, BC_ORDER_PRIORITIES); }
FN(make_sequence) { IDLE; return make(vm, arg, n, BC_ORDER_SEQUENCE); }
FN(make_random) { IDLE; return make(vm, arg, n, BC_ORDER_RANDOM); }
FN(make_conditional) { IDLE; return make(vm, arg, n, BC_ORDER_CONDITIONAL); }
FN(make_before) { IDLE; return make(vm, arg, n, BC_ORDER_PREPROCESSING); }
FN(make_builder) { IDLE; return make(vm, arg, n, BC_ORDER_BUILDER); }
FN(order_by_id) { IDLE; const i32 id = whole(arg, n, 0); return an_order(vm, bc_order_kind(g_o->orders, id) ? id : 0); }

/* --- conditions --- */

#define WITH_CONDITION const i32 id = py_host_id(self); IDLE; \
    if (!bc_condition_there(g_o->orders, id)) return py_raise(vm, "RuntimeError", "that condition is gone")

FN(condition_set)
{
    WITH_CONDITION;
    const bool was = bc_condition_status(g_o->orders, id), now = n && py_true(vm, arg[0]);
    bc_condition_set(g_o->orders, id, now);
    if (was == now) return py_none();
    for (int i = 0; i < g_o->tell_count; i++)
        if (g_o->tells[i].condition == id && g_o->tells[i].creator.kind) bc_script_event_again(vm, py_tied(g_o->tells[i].creator));
    return py_none();
}
FN(condition_status) { WITH_CONDITION; return py_int(bc_condition_status(g_o->orders, id)); }
FN(condition_active) { IDLE; return py_int(bc_condition_active(g_o->orders, py_host_id(self))); }
static py_val condition_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetStatus", condition_set }, { "GetStatus", condition_status },
        { "GetObjID", order_id }, { "IsActive", condition_active }, { "GetConditionScript", order_script },
    };
    return FIND(LIST);
}
static const py_type CONDITION = { "ConditionScript", condition_attr };

FN(make_condition)                                  /* (module, class, what the class wants) */
{
    enum { MOST = 16 };
    IDLE;
    py_val m, cls, its[MOST];
    char module[MODULE_ROOM];
    if (n < 2 || n - 1 > MOST) return py_raise(vm, "TypeError", "where, which, and what it needs");
    const i32 id = bc_condition_make(g_o->orders, 0);
    if (!id) return py_raise(vm, "MemoryError", "too many conditions");
    new_row(id);
    its[0] = py_host_obj(vm, &CONDITION, id, 0);
    for (int i = 2; i < n; i++) its[i - 1] = arg[i];
    snprintf(module, sizeof(module), "%s", py_text(arg[0]));
    const py_val script = py_import(vm, module, &m) && py_get(vm, m, py_text(arg[1]), &cls)
                        ? py_apply(vm, cls, its, n - 1) : nothing();
    if (!script.kind) {
        bc_condition_drop(g_o->orders, id);
        return nothing();
    }
    row *r = row_of(id);
    if (r) has_script(r, script);
    return its[0];
}

/* It sends its event whenever one of its conditions changes. */
FN(creator_new)
{
    IDLE;
    const i32 one = 1;
    return py_host_data(vm, &CREATOR, &one, sizeof(one));
}
FN(creator_event) { IDLE; py_tie(self, n ? arg[0] : py_none()); return py_none(); }
FN(creator_add)
{
    IDLE;
    if (!n || py_host_type(arg[0]) != &CONDITION) return py_raise(vm, "TypeError", "which condition");
    if (g_o->tell_count == MANY_CREATORS) return py_raise(vm, "MemoryError", "too many conditions of conditions");
    const i32 condition = py_host_id(arg[0]);
    if (!bc_condition_there(g_o->orders, condition)) return py_raise(vm, "RuntimeError", "that condition is gone");
    g_o->tells[g_o->tell_count].creator = self;
    g_o->tells[g_o->tell_count++].condition = condition;
    bc_condition_used(g_o->orders, condition, true);
    return py_none();
}
static py_val creator_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "SetEvent", creator_event }, { "AddCondition", creator_add } };
    return FIND(LIST);
}
static const py_type CREATOR = { "ConditionEventCreator", creator_attr };

/* --- fuzzy logic: rules "if it is so, then that, this surely" --- */

typedef struct {
    int most, rules;
    struct { int if_in, then; f32 surely; } rule[MANY_RULES];
    f32 in[MANY_SETS];
} fuzzy_data;

#define WITH_FUZZY fuzzy_data *f = py_data(self, &FUZZY); IDLE; \
    if (!f) return py_raise(vm, "TypeError", "no such logic")
FN(fuzzy_new)
{
    IDLE;
    static const fuzzy_data NONE = { .most = MANY_RULES };
    return py_host_data(vm, &FUZZY, &NONE, sizeof(NONE));
}
FN(fuzzy_most)
{
    WITH_FUZZY;
    const i32 most = whole(arg, n, 0);
    if (most > MANY_RULES) return py_raise(vm, "MemoryError", "too many rules");
    f->most = most;
    f->rules = 0;
    return py_none();
}
FN(fuzzy_rule)
{
    WITH_FUZZY;
    const int in = whole(arg, n, 0);
    if (f->rules >= f->most || f->rules >= MANY_RULES || in < 0 || in >= MANY_SETS) return py_int(-1);
    f->rule[f->rules].if_in = in;
    f->rule[f->rules].then = whole(arg, n, 1);
    f->rule[f->rules].surely = n > 2 ? real(arg, n, 2) : 1.0f;
    return py_int(f->rules++);
}
FN(fuzzy_in)
{
    WITH_FUZZY;
    const int in = whole(arg, n, 0);
    if (in >= 0 && in < MANY_SETS) f->in[in] = real(arg, n, 1);
    return py_none();
}
FN(fuzzy_result)
{
    WITH_FUZZY;
    f32 sum = 0.0f;
    for (int i = 0; i < f->rules; i++)
        if (f->rule[i].then == whole(arg, n, 0)) sum += f->rule[i].surely * f->in[f->rule[i].if_in];
    return py_float(sum);
}
static py_val fuzzy_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetMaxRules", fuzzy_most }, { "AddRule", fuzzy_rule }, { "SetPercentageInSet", fuzzy_in },
        { "GetResultBySet", fuzzy_result },
    };
    return FIND(LIST);
}
static const py_type FUZZY = { "FuzzyLogic", fuzzy_attr };

/* How much a value belongs to each of its bounds: wholly to the first below it and the last
 * above it, between two of them to both. */
FN(fuzzy_break)
{
    IDLE;
    py_val share[MANY_SETS];
    const int count = n > 1 ? py_len(arg[1]) : 0;
    const double v = n ? py_number(arg[0], 0.0) : 0.0;
    if (count < 1 || count > MANY_SETS) return py_raise(vm, "ValueError", "between what");
    for (int i = 0; i < count; i++) {
        const double at = py_number(py_at(arg[1], i), 0.0);
        const double before = i ? py_number(py_at(arg[1], i - 1), 0.0) : at;
        const double after = i + 1 < count ? py_number(py_at(arg[1], i + 1), 0.0) : at;
        double is = 0.0;
        if (v == at || (!i && v < at) || (i + 1 == count && v > at)) is = 1.0;
        else if (v > before && v < at) is = (v - before) / (at - before);
        else if (v > at && v < after) is = (after - v) / (after - at);
        share[i] = py_float(is);
    }
    return py_tuple(vm, share, count);
}

/* --- App --- */

static py_val numbers_attr(py_vm *vm, py_val self, const char *name)
{
    static const number LIST[] = {
        { "US_ACTIVE", BC_US_ACTIVE }, { "US_DORMANT", BC_US_DORMANT }, { "US_DONE", BC_US_DONE },
        { "US_INVALID", BC_US_INVALID }, { "PS_NORMAL", BC_PS_NORMAL }, { "PS_SKIP_ACTIVE", BC_PS_SKIP_ACTIVE },
        { "PS_SKIP_DORMANT", BC_PS_SKIP_DORMANT }, { "PS_DONE", BC_PS_DONE },
        { "FDS_NORMAL", BC_FDS_NORMAL }, { "FDS_TRUE", BC_FDS_TRUE }, { "FDS_FALSE", BC_FDS_FALSE },
    };
    (void)vm; (void)self;
    return find_number(LIST, COUNT(LIST), name);
}
static const py_type NUMBERS = { "class", numbers_attr };
static py_val called_attr(py_vm *vm, py_val self, const char *name)
{
    if (strcmp(name, "__call__")) return nothing();
    return py_host_id(self) ? py_native(vm, "FuzzyLogic", fuzzy_new, self)
                            : py_native(vm, "ConditionEventCreator", creator_new, self);
}
static const py_type CALLED = { "class", called_attr };

py_val bc_script_orders_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "PlainAI_Create", make_plain }, { "PriorityListAI_Create", make_priorities },
        { "SequenceAI_Create", make_sequence }, { "RandomAI_Create", make_random },
        { "ConditionalAI_Create", make_conditional }, { "PreprocessingAI_Create", make_before },
        { "BuilderAI_Create", make_builder }, { "ArtificialIntelligence_GetAIByID", order_by_id },
        { "ConditionScript_Create", make_condition }, { "FuzzyLogic_BreakIntoSets", fuzzy_break },
    };
    const py_val self = py_none();
    if (!strcmp(name, "ArtificialIntelligence") || !strcmp(name, "PreprocessingAI"))
        return py_host_obj(vm, &NUMBERS, 0, 0);
    if (!strcmp(name, "ConditionEventCreator")) return py_host_obj(vm, &CALLED, 0, 0);
    if (!strcmp(name, "FuzzyLogic")) return py_host_obj(vm, &CALLED, 1, 0);
    return FIND(LIST);
}

/* --- whose turn it is --- */

void bc_script_orders_give(i32 ship, py_val order)
{
    if (!g_o || (order.kind != PY_NONE && py_host_type(order) != &ORDER)) return;
    if (g_o->given_count == MANY_GIVEN) memmove(&g_o->given[0], &g_o->given[1], sizeof(g_o->given[0]) * --g_o->given_count);
    g_o->given[g_o->given_count].ship = ship;
    g_o->given[g_o->given_count++].order = order.kind == PY_NONE ? 0 : py_host_id(order);
}

py_val bc_script_orders_it_has(py_vm *vm, i32 ship)
{
    if (!g_o) return py_none();
    for (int i = g_o->given_count; i-- > 0;)
        if (g_o->given[i].ship == ship) return an_order(vm, g_o->given[i].order);
    return an_order(vm, bc_orders_of(g_o->orders, ship));
}

/* A condition nobody else has goes with who waited for it. */
static void forget_creators(void)
{
    for (int i = 0; i < g_o->tell_count;) {
        if (g_o->tells[i].creator.kind) { i++; continue; }
        const i32 condition = g_o->tells[i].condition;
        g_o->tells[i] = g_o->tells[--g_o->tell_count];
        bc_condition_used(g_o->orders, condition, false);     /* which may take others out of the list */
        i = 0;
    }
}
void bc_script_orders_settle(void)
{
    if (!g_o) return;
    forget_creators();
    for (int turn = 0; (g_o->given_count || g_o->bury_count) && turn < 1000; turn++) {
        if (g_o->given_count) {
            const i32 ship = g_o->given[0].ship, id = g_o->given[0].order;
            memmove(&g_o->given[0], &g_o->given[1], sizeof(g_o->given[0]) * --g_o->given_count);
            if (!id) bc_orders_forget(g_o->orders, ship);
            else if (bc_order_owner(g_o->orders, id) == ship) bc_orders_give(g_o->orders, id);
            continue;
        }
        const py_val it = g_o->bury[--g_o->bury_count];
        bool said = false;
        py_val fn, result;
        py_keep(g_o->vm, "buried", it);
        if (py_there(g_o->vm, it, "__del__", &fn)) bc_script_call_method(it, "__del__", NULL, 0, &result, &said);
        bc_script_forget_instance(it);
    }
    py_keep(g_o->vm, "buried", nothing());
}

void bc_script_orders_ship_goes(i32 ship)
{
    if (g_o) bc_orders_forget(g_o->orders, ship);
}

void bc_script_orders_tick(f32 dt, u32 steps)
{
    if (!g_o) return;
    bc_script_orders_settle();
    g_o->steps = 0;
    g_o->may_take = steps;
    bc_orders_tick(g_o->orders, (f64)g_game_time, dt);
    bc_script_orders_settle();
}
u32 bc_script_orders_steps(void) { return g_o ? g_o->steps : 0; }
bc_orders_t *bc_script_orders(void) { return g_o ? g_o->orders : NULL; }
py_vm *bc_script_orders_vm(void) { return g_o ? g_o->vm : NULL; }
py_val bc_script_order_script(i32 id)
{
    const row *r = g_o ? row_of(id) : NULL;
    return r ? r->script : nothing();
}

void bc_script_orders_hold(py_vm *vm)
{
    if (!g_o) return;
    for (int i = 0; i < BC_MAX_ORDERS + BC_MAX_CONDITIONS; i++) {
        const row *r = i < BC_MAX_ORDERS ? &g_o->order[i] : &g_o->condition[i - BC_MAX_ORDERS];
        if (!r->id) continue;
        if (r->script.kind) py_hold(vm, r->script);
        if (r->outside.kind) py_hold(vm, r->outside);
        if (r->blocks.kind) py_hold(vm, r->blocks);
    }
    for (int i = 0; i < g_o->bury_count; i++) py_hold(vm, g_o->bury[i]);
}
void bc_script_orders_gone(py_val v)
{
    if (!g_o || !py_data(v, &CREATOR)) return;
    /* In the middle of tidying up: what else is over may be half gone. See forget_creators(). */
    for (int i = 0; i < g_o->tell_count; i++)
        if (g_o->tells[i].creator.kind && py_same(g_o->tells[i].creator, v)) g_o->tells[i].creator = nothing();
}

bool bc_script_orders_start(py_vm *vm)
{
    static const bc_order_host_t HOST = {
        .update = order_update, .again_in = order_again_in, .news = order_news, .condition = condition_news,
        .random = dice, .build = order_build, .gone = order_gone, .over = order_over, .may_go_on = may_go_on,
    };
    bc_script_orders_stop();
    g_o = calloc(1, sizeof(*g_o));
    if (!g_o) return false;
    g_o->vm = vm;
    g_o->may_take = ORDER_CALL;
    g_o->orders = bc_orders_new(&HOST);
    if (g_o->orders && bc_script_natives_start()) return true;
    bc_script_orders_stop();
    return false;
}
/* The scripts are gone already, or go now: nobody is told. */
void bc_script_orders_stop(void)
{
    if (g_o) bc_orders_free(g_o->orders);
    bc_script_natives_stop();
    free(g_o);
    g_o = NULL;
}
