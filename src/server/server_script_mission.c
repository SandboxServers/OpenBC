/* What a mission's own script sees of the game, and when it is called.
 *
 * The script is the mod's, and it is run as the original's dedicated host runs it: that game
 * is the host and no player's. What it is given is in the tables below and nowhere else.
 *
 * Its own, from the mod's folder: the mission, its menus' numbers, its orders for ships and
 * the game's MissionShared. Ours, by the same names: App, and those of the game's scripts that
 * are only a way to App (MissionLib, loadspacehelper) or only for the eye and the ear. What is
 * for the eye does nothing here. Anything else a script asks for ends that call, as an error
 * of the script does, and is named once in the log. */
#include "server_script_mission.h"
#include "server_script_game.h"
#include "server_ships.h"

#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_mode.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A call may take, and in one tick all that players can cause as often as they like: hits
 * and choices of a team. See server_script_game.c for what that is in time. A new game walks
 * its starbase out of the middle step by step, and is no tick's. */
#define CALL_STEPS   100000u
#define HITS_STEPS   200000u
#define BEGIN_STEPS  4000000u
#define LOAD_STEPS   40000000u

/* What else a player's messages start (being told the rules, coming in, a ship, a team): so
 * many at once and then so many a second. Joining takes four of them. */
#define ASKS         8.0f
#define ASKS_A_SECOND 2.0f
#define RESTS        5.0f                           /* seconds of a new game nobody can end */

#define NAME_ROOM    64
#define PATH_ROOM    128
#define HOST_ID      1                              /* the players are numbered from 2 */
#define EPISODE_EVENTS 100000                       /* MakeEpisodeEventType(n) is this and n */
#define MISSION_EVENTS 50000                        /* GetNextEventType() counts from here */

enum { MANY_HANDLERS = 64, MANY_TIMERS = 32, MANY_GROUPS = 16, IN_GROUP = 256, MANY_REFS = 16,
       MANY_KINDS = 96, MANY_SHIPS = BC_SHIP_SLOTS * 2,
       /* made by scripts and soon let go; the oldest is used again, and one kept too long
        * is no longer what it was, which its number shows */
       RING = 32, MANY_POINTS = 64, STREAM_ROOM = 1024 };

typedef struct { int type; char fn[PATH_ROOM]; bool said, own; } handler;   /* own: the mission's */
typedef struct { bool on; i32 id; int type; f32 at, every, until; } timer;
typedef struct { char name[IN_GROUP][NAME_ROOM]; int count; } group;
typedef struct { char module[PATH_ROOM], name[NAME_ROOM]; } group_ref;
typedef enum { FREE, HERE, BURNING } ship_state;
typedef struct {
    ship_state state;
    i32  id, player;
    int  slot, species;
    char name[NAME_ROOM];
    f32  radius, burnt;                             /* game time at which it has burned out */
    bool station;                                   /* it fires at a group's ships */
    bool by_ref;
    int  at;                                        /* that group, or the way to it */
} ship;
typedef struct { i32 no; u8 data[STREAM_ROOM]; int len, at, room; } stream;
typedef struct { i32 no; bc_vec3_t v; } point;
typedef struct { i32 no, dest, by, player, message; int type; f32 damage; bool hull; } event;

static struct {
    py_vm *vm;
    py_host host;
    bool on, begun, renewed;
    char module[PATH_ROOM];                         /* Multiplayer.Episode.Mission6.Mission6 */
    char menus[PATH_ROOM + 8];

    handler handlers[MANY_HANDLERS];                /* said of a handler: it has failed */
    int handler_count;
    bool next_wanted;                               /* CallNextHandler was called */
    timer timers[MANY_TIMERS];
    group groups[MANY_GROUPS];                      /* the mission's enemies, friends, and others */
    int group_count;
    group_ref refs[MANY_REFS];
    int ref_count;
    ship ships[MANY_SHIPS];
    char kinds[MANY_KINDS][40];                     /* App.ET_...: its place here is its number */
    int kind_count, next_event;

    stream streams[RING], messages[RING];
    point points[MANY_POINTS];
    event events[RING];
    char texts[RING][NAME_ROOM * 2];
    i32 made;                                       /* counts all of these */
    i32 created[MANY_SHIPS];                        /* to be told to the script */
    int created_count;

    f32 began;
    struct { f32 used, at; } asks[BC_MAX_PLAYERS];
    u32 tick_steps;
    bool full_said, refused_said, call_said, asks_said;
    bool told_init;                                 /* what became of the start message */
    int telling;
    u32 dice;
} g_m;

bool bc_script_mission_on(void) { return g_m.on; }

/* --- small helpers --- */

#define FN(name) static py_val name(py_vm *vm, py_val self, const py_val *arg, int n)
#define IDLE (void)vm; (void)self; (void)arg; (void)n
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct { const char *name; py_fn fn; } entry;

static py_val nothing(void) { return (py_val){ .kind = PY_NULL }; }

static py_val find(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native_named(vm, list[i].name, list[i].fn, self);
    return nothing();
}
#define FIND(list) find(vm, list, COUNT(list), name, self)

static const py_type THING, TEXT, SHIP, SET, GROUP, GROUP_REF, STREAM, MESSAGE, XYZ, EVENT,
                     PLAYER, PLAYERS, NETWORK, GAME, MISSION, TIMER;

FN(a_thing) { IDLE; return py_host_obj(vm, &THING, 0, 0); }
FN(no_answer) { IDLE; return py_none(); }
FN(yes) { IDLE; return py_int(1); }
FN(no) { IDLE; return py_int(0); }

static i32 whole(const py_val *arg, int n, int i)
{
    return i < n ? (i32)fmax(-2147483648.0, fmin(2147483647.0, py_number(arg[i], 0.0))) : 0;
}
static f32 real(const py_val *arg, int n, int i)
{
    const double v = i < n ? py_number(arg[i], 0.0) : 0.0;
    return v > -1e9 && v < 1e9 ? (f32)v : 0.0f;
}
/* A string of the script's, or one of the game's own kind */
static const char *text(const py_val *arg, int n, int i)
{
    if (i >= n) return "";
    if (py_host_type(arg[i]) == &TEXT) return g_m.texts[py_host_id(arg[i]) % RING];
    return py_text(arg[i]);
}

/* For the eye and the ear, whatever it is and whatever is done with it. */
static py_val thing_attr(py_vm *vm, py_val self, const char *name)
{
    (void)self;
    return name[0] == '_' ? nothing() : py_native_named(vm, "of a picture or a sound", a_thing, py_none());
}
static const py_type THING = { "Effect", thing_attr };

FN(text_of) { IDLE; return py_str(vm, g_m.texts[py_host_id(self) % RING]); }
FN(text_set)
{
    IDLE;
    snprintf(g_m.texts[py_host_id(self) % RING], sizeof(g_m.texts[0]), "%s", text(arg, n, 0));
    return py_none();
}
static py_val text_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetCString", text_of }, { "SetString", text_set } };
    return FIND(LIST);
}
static const py_type TEXT = { "TGString", text_attr };
static py_val a_text(py_vm *vm, const char *s)
{
    const i32 no = g_m.made++;
    snprintf(g_m.texts[no % RING], sizeof(g_m.texts[0]), "%s", s);
    return py_host_obj(vm, &TEXT, no % RING, 0);
}
FN(new_text) { IDLE; return a_text(vm, text(arg, n, 0)); }

/* --- the ships it knows --- */

static ship *ship_by_id(i32 id)
{
    for (int i = 0; i < MANY_SHIPS; i++)
        if (g_m.ships[i].state != FREE && g_m.ships[i].id == id) return &g_m.ships[i];
    return NULL;
}
static ship *ship_in(int slot)                      /* the one that is no wreck */
{
    for (int i = 0; i < MANY_SHIPS; i++)
        if (g_m.ships[i].state == HERE && g_m.ships[i].slot == slot) return &g_m.ships[i];
    return NULL;
}
static ship *ship_of(py_vm *vm, py_val v)
{
    ship *s = py_host_type(v) == &SHIP ? ship_by_id(py_host_id(v)) : NULL;
    if (!s) py_raise(vm, "RuntimeError", "that ship is gone");
    return s;
}
static py_val a_ship(py_vm *vm, const ship *s) { return s ? py_host_obj(vm, &SHIP, s->id, 0) : py_none(); }

/* A row for the ship that is in this slot now */
static ship *new_ship(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    ship *s = ship_in(slot);                        /* it has another now */
    for (int i = 0; !s && i < MANY_SHIPS; i++) if (g_m.ships[i].state == FREE) s = &g_m.ships[i];
    if (!s || !cls) return NULL;
    memset(s, 0, sizeof(*s));
    s->state = HERE;
    s->id = p->ship.object_id;
    s->slot = slot;
    s->player = slot < BC_MAX_PLAYERS ? bc_player_id_of(&g_player_ids, slot) : 0;
    s->species = cls->species_id;
    s->radius = cls->radius;
    snprintf(s->name, sizeof(s->name), "%s", p->name);
    int i = 0;                                      /* it may wait there already */
    while (i < g_m.created_count && g_m.created[i] != s->id) i++;
    if (i == g_m.created_count && i < MANY_SHIPS) g_m.created[g_m.created_count++] = s->id;
    return s;
}

#define WITH_SHIP ship *s = ship_of(vm, self); IDLE; if (!s) return nothing()
FN(ship_id) { IDLE; return py_int(py_host_id(self)); }
FN(ship_name) { WITH_SHIP; return py_str(vm, s->name); }
FN(ship_kind) { WITH_SHIP; return py_int(s->species); }
FN(ship_player) { WITH_SHIP; return py_int(s->player); }
FN(ship_is_players) { WITH_SHIP; return py_int(s->player != 0); }
FN(ship_radius) { WITH_SHIP; return py_float(s->radius); }
FN(ship_dying) { WITH_SHIP; return py_int(s->state == BURNING); }
FN(ship_set) { IDLE; return py_host_obj(vm, &SET, 0, 0); }
FN(ship_is_a) { IDLE; return py_int(whole(arg, n, 0) == 1); }       /* CT_SHIP */
FN(ship_put)
{
    WITH_SHIP;
    if (n != 1 || py_host_type(arg[0]) != &XYZ) return py_raise(vm, "TypeError", "not a point");
    const point *p = &g_m.points[py_host_id(arg[0]) % MANY_POINTS];
    if (p->no != py_host_id(arg[0])) return py_raise(vm, "RuntimeError", "that point is gone");
    if (g_m.begun && s->slot >= BC_BASE_SLOT && s->state == HERE) bc_server_ships_put(s->slot, p->v);
    return py_none();
}
static py_val ship_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", ship_id }, { "GetName", ship_name }, { "GetNetType", ship_kind },
        { "GetNetPlayerID", ship_player }, { "IsPlayerShip", ship_is_players },
        { "GetRadius", ship_radius }, { "IsDying", ship_dying }, { "IsDead", no },
        { "IsTypeOf", ship_is_a }, { "GetContainingSet", ship_set }, { "SetTranslate", ship_put },
        { "UpdateNodeOnly", no_answer }, { "DisableCollisionDamage", no_answer },
        { "SetAI", no_answer }, { "CallNextHandler", no_answer },
    };
    return FIND(LIST);
}
static const py_type SHIP = { "ShipClass", ship_attr };

/* What is near is asked of ships only: no map has a body where the script puts one. A ship
 * the script is still moving stands where it was made, and is in its own way there. */
FN(set_is_empty)
{
    IDLE;
    if (n < 2 || py_host_type(arg[0]) != &XYZ) return py_raise(vm, "TypeError", "not a point");
    const point *p = &g_m.points[py_host_id(arg[0]) % MANY_POINTS];
    const f32 need = real(arg, n, 1);
    for (int i = 0; i < MANY_SHIPS; i++) {
        const ship *s = &g_m.ships[i];
        if (s->state != HERE || g_peers.peers[s->slot].ship.place != 0) continue;
        if (bc_vec3_len(bc_vec3_sub(g_peers.peers[s->slot].ship.pos, p->v)) <= need + s->radius)
            return py_int(0);
    }
    return py_int(1);
}
FN(set_name) { IDLE; return py_str(vm, g_world.name); }
static py_val set_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "IsLocationEmptyTG", set_is_empty }, { "GetName", set_name },
                                  { "GetProximityManager", a_thing } };
    return FIND(LIST);
}
static const py_type SET = { "SetClass", set_attr };

/* While the script is only tried out there is no game: a ship nobody has, in the middle. */
static ship *tried_ship(const bc_ship_class_t *cls)
{
    for (int i = 0; i < MANY_SHIPS; i++) {
        ship *s = &g_m.ships[i];
        if (s->state != FREE) continue;
        *s = (ship){ .state = HERE, .id = i + 1, .slot = BC_BASE_SLOT, .species = cls->species_id,
                     .radius = cls->radius };
        return s;
    }
    return NULL;
}

/* loadspacehelper.CreateShip(script, set, name, place, ...) */
FN(create_ship)
{
    IDLE;
    const char *kind = text(arg, n, 0), *name = text(arg, n, 2);
    int idx = 0;
    while (idx < g_registry.ship_count && strcmp(g_registry.ships[idx].name, kind)) idx++;
    if (idx == g_registry.ship_count) return py_raise(vm, "ImportError", "No module named ships.%.60s", kind);
    if (!g_m.begun) return a_ship(vm, tried_ship(&g_registry.ships[idx]));
    const int slot = bc_server_ships_call(g_registry.ships[idx].species_id, name);
    ship *s = slot >= 0 ? new_ship(slot) : NULL;
    if (!s) return py_raise(vm, "RuntimeError", "there is no room for another ship");
    if (name[0]) snprintf(s->name, sizeof(s->name), "%s", name);
    return a_ship(vm, s);
}

/* --- groups of ships, by name --- */

static group *group_at(i32 id) { return &g_m.groups[id % MANY_GROUPS]; }
static int in_group(const group *g, const char *name)
{
    for (int i = 0; i < g->count; i++) if (!strcmp(g->name[i], name)) return i;
    return -1;
}
FN(new_group)
{
    IDLE;
    if (g_m.group_count == MANY_GROUPS) return py_raise(vm, "MemoryError", "too many groups");
    group_at(g_m.group_count)->count = 0;
    return py_host_obj(vm, &GROUP, g_m.group_count++, 0);
}
FN(group_add)
{
    IDLE;
    group *g = group_at(py_host_id(self));
    const char *name = text(arg, n, 0);
    if (in_group(g, name) >= 0) return py_none();
    if (g->count == IN_GROUP) return py_raise(vm, "MemoryError", "too many names in a group");
    snprintf(g->name[g->count++], NAME_ROOM, "%s", name);
    return py_none();
}
FN(group_remove)
{
    IDLE;
    group *g = group_at(py_host_id(self));
    const int i = in_group(g, text(arg, n, 0));
    if (i < 0) return py_none();
    g->count--;
    memmove(g->name[i], g->name[i + 1], (size_t)(g->count - i) * sizeof(g->name[0]));
    return py_none();
}
FN(group_clear) { IDLE; group_at(py_host_id(self))->count = 0; return py_none(); }
FN(group_has) { IDLE; return py_int(in_group(group_at(py_host_id(self)), text(arg, n, 0)) >= 0); }
static py_val group_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "AddName", group_add }, { "RemoveName", group_remove },
                                  { "RemoveAllNames", group_clear }, { "IsNameInGroup", group_has } };
    return FIND(LIST);
}
static const py_type GROUP = { "ObjectGroup", group_attr };

/* One a script names by where it is kept: what is there when it is looked at counts. */
static py_val ref_attr(py_vm *vm, py_val self, const char *name) { (void)vm; (void)self; (void)name; return nothing(); }
static const py_type GROUP_REF = { "ObjectGroup", ref_attr };
FN(group_from_module)
{
    IDLE;
    int i = 0;
    while (i < g_m.ref_count && (strcmp(g_m.refs[i].module, text(arg, n, 0)) ||
                                 strcmp(g_m.refs[i].name, text(arg, n, 1)))) i++;
    if (i == MANY_REFS) return py_raise(vm, "MemoryError", "too many groups");
    if (i == g_m.ref_count) {
        snprintf(g_m.refs[i].module, PATH_ROOM, "%s", text(arg, n, 0));
        snprintf(g_m.refs[i].name, NAME_ROOM, "%s", text(arg, n, 1));
        g_m.ref_count++;
    }
    return py_host_obj(vm, &GROUP_REF, i, 0);
}

/* AI.Compound.StarbaseAttack.CreateAI(ship, group): it fires at that group's ships. The
 * orders a ship flies by are not carried out yet: it stays where the script puts it. */
FN(station_orders)
{
    IDLE;
    ship *s = n > 1 ? ship_of(vm, arg[0]) : NULL;
    if (!s) return n > 1 ? nothing() : py_raise(vm, "TypeError", "a ship and a group");
    s->by_ref = py_host_type(arg[1]) == &GROUP_REF;
    s->station = s->by_ref || py_host_type(arg[1]) == &GROUP;
    s->at = s->station ? py_host_id(arg[1]) : 0;
    return a_thing(vm, self, arg, n);
}

/* --- points --- */

static py_val a_point(py_vm *vm, bc_vec3_t v)
{
    const i32 no = g_m.made++;
    g_m.points[no % MANY_POINTS] = (point){ .no = no, .v = v };
    return py_host_obj(vm, &XYZ, no, 0);
}
static point *point_of(py_vm *vm, py_val v)
{
    point *p = py_host_type(v) == &XYZ ? &g_m.points[py_host_id(v) % MANY_POINTS] : NULL;
    if (p && p->no == py_host_id(v)) return p;
    py_raise(vm, "RuntimeError", "that point is gone");
    return NULL;
}
#define WITH_POINT point *p = point_of(vm, self); IDLE; if (!p) return nothing()
FN(new_point) { IDLE; return a_point(vm, (bc_vec3_t){ 0.0f, 0.0f, 0.0f }); }
FN(point_xyz) { WITH_POINT; p->v = (bc_vec3_t){ real(arg, n, 0), real(arg, n, 1), real(arg, n, 2) }; return py_none(); }
FN(point_set)
{
    WITH_POINT;
    const point *o = n ? point_of(vm, arg[0]) : NULL;
    if (!o) return nothing();
    p->v = o->v;
    return py_none();
}
FN(point_add)
{
    WITH_POINT;
    const point *o = n ? point_of(vm, arg[0]) : NULL;
    if (!o) return nothing();
    p->v = (bc_vec3_t){ p->v.x + o->v.x, p->v.y + o->v.y, p->v.z + o->v.z };
    return py_none();
}
FN(point_x) { WITH_POINT; return py_float(p->v.x); }
FN(point_y) { WITH_POINT; return py_float(p->v.y); }
FN(point_z) { WITH_POINT; return py_float(p->v.z); }
FN(point_to_x) { WITH_POINT; p->v.x = real(arg, n, 0); return py_none(); }
FN(point_to_y) { WITH_POINT; p->v.y = real(arg, n, 0); return py_none(); }
FN(point_to_z) { WITH_POINT; p->v.z = real(arg, n, 0); return py_none(); }
static py_val point_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetXYZ", point_xyz }, { "Set", point_set }, { "Add", point_add }, { "GetX", point_x },
        { "GetY", point_y }, { "GetZ", point_z }, { "SetX", point_to_x }, { "SetY", point_to_y },
        { "SetZ", point_to_z },
    };
    if (name[0] >= 'x' && name[0] <= 'z' && !name[1]) {
        const point *p = point_of(vm, self);
        return !p ? nothing() : py_float(name[0] == 'x' ? p->v.x : name[0] == 'y' ? p->v.y : p->v.z);
    }
    return FIND(LIST);
}
static const py_type XYZ = { "TGPoint3", point_attr };

/* --- messages, as the scripts write and read them --- */

static stream *stream_in(py_vm *vm, stream *list, py_val v, const py_type *type)
{
    stream *b = py_host_type(v) == type ? &list[py_host_id(v) % RING] : NULL;
    if (b && b->no == py_host_id(v)) return b;
    py_raise(vm, "RuntimeError", "that message is gone");
    return NULL;
}
static py_val a_stream(py_vm *vm, stream *list, const py_type *type, const stream *like)
{
    const i32 no = g_m.made++;
    stream *b = &list[no % RING];
    const int len = like ? like->len : 0;           /* it may be the one that is used again */
    if (like) memmove(b->data, like->data, (size_t)len);
    b->len = len;
    b->at = 0;
    b->room = STREAM_ROOM;
    b->no = no;
    return py_host_obj(vm, type, no, 0);
}
FN(new_stream) { IDLE; return a_stream(vm, g_m.streams, &STREAM, NULL); }
FN(new_message) { IDLE; return a_stream(vm, g_m.messages, &MESSAGE, NULL); }

#define WITH_STREAM stream *b = stream_in(vm, g_m.streams, self, &STREAM); IDLE; if (!b) return nothing()
FN(stream_open)
{
    WITH_STREAM;
    const i32 room = whole(arg, n, 0);
    b->len = b->at = 0;
    b->room = room > 0 && room < STREAM_ROOM ? room : STREAM_ROOM;
    return py_none();
}
static py_val put_bytes(py_vm *vm, stream *b, const void *data, int count)
{
    if (b->len + count > b->room) return py_raise(vm, "ValueError", "the message is full");
    memcpy(b->data + b->len, data, (size_t)count);
    b->len += count;
    return py_none();
}
FN(stream_char)
{
    WITH_STREAM;
    if (n != 1 || arg[0].kind != PY_STR) return py_raise(vm, "TypeError", "not a character");
    return put_bytes(vm, b, py_text(arg[0]), 1);    /* of nothing, the 0 at its end */
}
FN(stream_long)
{
    WITH_STREAM;
    if (n != 1 || (arg[0].kind != PY_INT && arg[0].kind != PY_FLOAT)) return py_raise(vm, "TypeError", "not a number");
    const u32 v = (u32)whole(arg, n, 0);
    const u8 bytes[4] = { (u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24) };
    return put_bytes(vm, b, bytes, 4);
}
FN(read_char)
{
    WITH_STREAM;
    if (b->at + 1 > b->len) return py_raise(vm, "ValueError", "the message is shorter");
    return py_strn(vm, (const char *)&b->data[b->at++], 1);
}
FN(read_long)
{
    WITH_STREAM;
    if (b->at + 4 > b->len) return py_raise(vm, "ValueError", "the message is shorter");
    const u8 *d = &b->data[b->at];
    b->at += 4;
    return py_int((i32)((u32)d[0] | (u32)d[1] << 8 | (u32)d[2] << 16 | (u32)d[3] << 24));
}
static py_val stream_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "OpenBuffer", stream_open }, { "CloseBuffer", no_answer }, { "Close", no_answer },
        { "WriteChar", stream_char }, { "WriteInt", stream_long }, { "WriteLong", stream_long },
        { "ReadChar", read_char }, { "ReadInt", read_long }, { "ReadLong", read_long },
    };
    return FIND(LIST);
}
static const py_type STREAM = { "TGBufferStream", stream_attr };

#define WITH_MESSAGE stream *m = stream_in(vm, g_m.messages, self, &MESSAGE); IDLE; if (!m) return nothing()
FN(message_take)
{
    WITH_MESSAGE;
    const stream *b = n ? stream_in(vm, g_m.streams, arg[0], &STREAM) : NULL;
    if (!b) return nothing();
    memcpy(m->data, b->data, (size_t)b->len);
    m->len = b->len;
    return py_none();
}
FN(message_stream) { WITH_MESSAGE; return a_stream(vm, g_m.streams, &STREAM, m); }
FN(message_copy) { WITH_MESSAGE; return a_stream(vm, g_m.messages, &MESSAGE, m); }
static py_val message_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "SetGuaranteed", no_answer }, { "SetDataFromStream", message_take },
                                  { "GetBufferStream", message_stream }, { "Copy", message_copy } };
    return FIND(LIST);
}
static const py_type MESSAGE = { "TGMessage", message_attr };

/* --- the network and who is there --- */

static i32 long_at(const u8 *d) { return (i32)((u32)d[0] | (u32)d[1] << 8 | (u32)d[2] << 16 | (u32)d[3] << 24); }

static void has_score(i32 player, const i32 *kills, const i32 *deaths, const i32 *score)
{
    const int slot = bc_player_slot_of(&g_player_ids, player);
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) {      /* who has left stays on the list */
        bc_gone_score_t *gone = bc_is_valid_player_id(player) ? &g_gone_scores[player] : NULL;
        if (!gone || !gone->listed) return;
        if (kills) gone->kills = *kills;
        if (deaths) gone->deaths = *deaths;
        if (score) gone->score = *score;
        return;
    }
    if (kills) g_peers.peers[slot].kills = g_player_kills[slot] = *kills;
    if (deaths) g_peers.peers[slot].deaths = g_player_deaths[slot] = *deaths;
    if (score) g_peers.peers[slot].score = g_player_scores[slot] = *score;
}
/* The script keeps the score. What it tells the players is what the server knows of it, for
 * its own list and for those who ask it. */
static void note_score(const u8 *d, int len)
{
    if (d[0] == BC_MSG_SCORE_CHANGE && len >= 14) {
        int at = 5;
        const i32 by = long_at(d + 1);
        if (by) {
            if (len < 22) return;
            const i32 kills = long_at(d + 5), score = long_at(d + 9);
            has_score(by, &kills, NULL, &score);
            at = 13;
        }
        const i32 deaths = long_at(d + at + 4);
        has_score(long_at(d + at), NULL, &deaths, NULL);
        int more = d[at + 8];
        for (at += 9; more-- > 0 && at + 8 <= len; at += 8) {
            const i32 score = long_at(d + at + 4);
            if (long_at(d + at)) has_score(long_at(d + at), NULL, NULL, &score);
            else at -= 4;                           /* nobody: no score follows */
        }
    } else if (d[0] == BC_MSG_TEAM_SCORE && len >= 10 && d[1] < 2) {
        g_team_kills[d[1]] = long_at(d + 2);
        g_team_scores[d[1]] = long_at(d + 6);
    }
}

/* A script says what scripts say to one another. The game's own messages are the server's. */
static py_val send_message(py_vm *vm, i32 to, const stream *m)
{
    if (!g_m.begun) return py_none();
    if (m->len < 1 || m->data[0] <= BC_MAX_MESSAGE_TYPES) {
        if (!g_m.refused_said) LOG_WARN("script", "The mission's script wants to send message 0x%02X, "
                                        "which is not a script's: not sent (said once)",
                                        m->len ? m->data[0] : 0);
        g_m.refused_said = true;
        return py_raise(vm, "ValueError", "not a script's message");
    }
    if (m->data[0] == BC_MSG_END_GAME) {
        bc_end_round(m->len >= 5 ? long_at(m->data + 1) : BC_END_REASON_OVER, "script");
        return py_none();
    }
    note_score(m->data, m->len);
    if (!to) {
        bc_send_to_all(m->data, m->len, true);
        return py_none();
    }
    const int slot = bc_player_slot_of(&g_player_ids, to);
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return py_none();
    const bool queued = bc_queue_reliable(slot, m->data, m->len);
    if (slot == g_m.telling && m->data[0] == BC_MSG_MISSION_INIT) g_m.told_init = queued;
    return py_none();
}
FN(net_send)
{
    IDLE;
    const stream *m = n > 1 ? stream_in(vm, g_m.messages, arg[1], &MESSAGE) : NULL;
    return m ? send_message(vm, whole(arg, n, 0), m) : n > 1 ? nothing() : py_raise(vm, "TypeError", "whom, and what");
}
FN(net_send_group)
{
    IDLE;
    const stream *m = n > 1 ? stream_in(vm, g_m.messages, arg[1], &MESSAGE) : NULL;
    if (!m) return n > 1 ? nothing() : py_raise(vm, "TypeError", "whom, and what");
    if (strcmp(text(arg, n, 0), "NoMe")) return py_raise(vm, "ValueError", "no such group");
    return send_message(vm, 0, m);                          /* everybody but the host */
}

static int player_slots(int slots[BC_MAX_PLAYERS])
{
    int count = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME) slots[count++] = i;
    return count;
}
FN(player_name)
{
    IDLE;
    const int slot = bc_player_slot_of(&g_player_ids, py_host_id(self));
    return a_text(vm, slot > 0 ? g_peers.peers[slot].name : "");
}
FN(player_id) { IDLE; return py_int(py_host_id(self)); }
static py_val player_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetName", player_name }, { "GetNetID", player_id },
                                  { "IsDisconnected", no } };
    return FIND(LIST);
}
static const py_type PLAYER = { "TGNetPlayer", player_attr };
FN(players_get)
{
    IDLE;
    const int slot = bc_player_slot_of(&g_player_ids, whole(arg, n, 0));
    return slot > 0 && g_peers.peers[slot].state >= PEER_IN_GAME
        ? py_host_obj(vm, &PLAYER, whole(arg, n, 0), 0) : py_none();
}
FN(players_count) { int slots[BC_MAX_PLAYERS]; IDLE; return py_int(player_slots(slots)); }
FN(players_at)
{
    int slots[BC_MAX_PLAYERS];
    IDLE;
    const int count = player_slots(slots), i = whole(arg, n, 0);
    return i >= 0 && i < count
        ? py_host_obj(vm, &PLAYER, bc_player_id_of(&g_player_ids, slots[i]), 0) : py_none();
}
static py_val players_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetPlayer", players_get }, { "GetNumPlayers", players_count },
                                  { "GetPlayerAtIndex", players_at } };
    return FIND(LIST);
}
static const py_type PLAYERS = { "TGPlayerList", players_attr };
FN(net_players) { IDLE; return py_host_obj(vm, &PLAYERS, 0, 0); }
FN(net_host) { IDLE; return py_int(HOST_ID); }
FN(net_status) { IDLE; return py_int(2); }           /* TGNETWORK_CONNECTED */
static py_val network_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SendTGMessage", net_send }, { "SendTGMessageToGroup", net_send_group },
        { "GetPlayerList", net_players }, { "GetHostID", net_host }, { "GetLocalID", net_host },
        { "GetConnectStatus", net_status },
    };
    return FIND(LIST);
}
static const py_type NETWORK = { "TGWinsockNetwork", network_attr };

/* --- the game and its mission --- */

FN(game_ship)
{
    IDLE;
    const i32 player = whole(arg, n, 0);
    const ship *found = NULL;
    for (int i = 0; player && i < MANY_SHIPS; i++) {
        const ship *s = &g_m.ships[i];
        if (s->player == player && (s->state == HERE || (s->state == BURNING && !found))) found = s;
    }
    return a_ship(vm, found);
}
FN(game_delete)
{
    IDLE;
    ship *s = n ? ship_of(vm, arg[0]) : NULL;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "which ship");
    /* An old wreck's seat may be another ship's by now. */
    if (g_m.begun && s->slot >= BC_BASE_SLOT && g_peers.peers[s->slot].ship.object_id == s->id)
        bc_server_ships_drop(s->slot);
    s->state = FREE;
    return py_none();
}
FN(game_mission) { IDLE; return py_host_obj(vm, &MISSION, 0, 0); }
static py_val game_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetShipFromPlayerID", game_ship }, { "DeleteObjectFromGame", game_delete },
        { "SetReadyForNewPlayers", no_answer }, { "IsReadyForNewPlayers", yes },
        { "GetCurrentEpisode", game_mission }, { "GetPlayer", no_answer },
        { "LoadDatabaseSoundInGroup", no_answer },
    };
    return FIND(LIST);
}
static const py_type GAME = { "MultiplayerGame", game_attr };

/* All handlers of an event are called, in the order they came. Of those a mission has itself
 * for one that is sent to it, only the newest is, and the one before if that asks for it: so
 * the same again changes nothing. */
static bool add_handler(py_vm *vm, int type, const char *fn, bool own)
{
    for (int i = g_m.handler_count - 1; own && i >= 0; i--) {
        if (!g_m.handlers[i].own || g_m.handlers[i].type != type) continue;
        if (!strcmp(g_m.handlers[i].fn, fn)) return true;
        break;
    }
    if (g_m.handler_count == MANY_HANDLERS) {
        py_raise(vm, "MemoryError", "too many handlers");
        return false;
    }
    handler *h = &g_m.handlers[g_m.handler_count++];
    h->type = type;
    h->said = false;
    h->own = own;
    snprintf(h->fn, sizeof(h->fn), "%s", fn);
    return true;
}
FN(mission_enemies) { IDLE; return py_host_obj(vm, &GROUP, 0, 0); }
FN(mission_friends) { IDLE; return py_host_obj(vm, &GROUP, 1, 0); }
FN(mission_script) { IDLE; return py_str(vm, g_m.module); }
FN(mission_handler) { IDLE; return add_handler(vm, whole(arg, n, 0), text(arg, n, 1), true) ? py_none() : nothing(); }
FN(mission_next) { IDLE; g_m.next_wanted = true; return py_none(); }
static py_val mission_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetEnemyGroup", mission_enemies }, { "GetFriendlyGroup", mission_friends },
        { "GetScript", mission_script }, { "AddPythonFuncHandlerForInstance", mission_handler },
        { "GetCurrentMission", game_mission }, { "CallNextHandler", mission_next },
        { "GetPrecreatedShip", no_answer },
    };
    return FIND(LIST);
}
static const py_type MISSION = { "Mission", mission_attr };

/* --- events and the clock --- */

static py_val an_event(py_vm *vm, event e)
{
    e.no = g_m.made++;
    g_m.events[e.no % RING] = e;
    return py_host_obj(vm, &EVENT, e.no, 0);
}
static const event *event_of(py_vm *vm, py_val v)
{
    const event *e = &g_m.events[py_host_id(v) % RING];
    if (e->no == py_host_id(v)) return e;
    py_raise(vm, "RuntimeError", "that event is over");
    return NULL;
}
#define WITH_EVENT const event *e = event_of(vm, self); IDLE; if (!e) return nothing()
FN(event_ship) { WITH_EVENT; return e->dest ? a_ship(vm, ship_by_id(e->dest)) : py_none(); }
FN(event_by) { WITH_EVENT; return py_int(e->by); }
FN(event_player) { WITH_EVENT; return py_int(e->player); }
FN(event_damage) { WITH_EVENT; return py_float(e->damage); }
FN(event_hull) { WITH_EVENT; return py_int(e->hull); }
FN(event_type) { WITH_EVENT; return py_int(e->type); }
FN(event_message) { WITH_EVENT; return e->message >= 0 ? py_host_obj(vm, &MESSAGE, e->message, 0) : py_none(); }
static py_val event_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetDestination", event_ship }, { "GetFiringPlayerID", event_by },
        { "GetPlayerID", event_player }, { "GetDamage", event_damage }, { "IsHullHit", event_hull },
        { "GetMessage", event_message }, { "GetEventType", event_type },
    };
    return FIND(LIST);
}
static const py_type EVENT = { "TGEvent", event_attr };

static py_val timer_id(py_vm *vm, py_val self, const py_val *arg, int n) { IDLE; return py_int(py_host_id(self)); }
static py_val timer_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetObjID", timer_id } };
    return FIND(LIST);
}
static const py_type TIMER = { "TGTimer", timer_attr };

/* MissionLib.CreateTimer(type, function, start, delay, duration, ...): at that game time, and
 * if there is a delay again after each, until the duration is over; below 0 for good. */
FN(create_timer)
{
    IDLE;
    int i = 0;
    while (i < MANY_TIMERS && g_m.timers[i].on) i++;
    if (i == MANY_TIMERS) return py_raise(vm, "MemoryError", "too many timers");
    if (!add_handler(vm, whole(arg, n, 0), text(arg, n, 1), true)) return nothing();
    const f32 start = real(arg, n, 2), lasts = real(arg, n, 4);
    g_m.timers[i] = (timer){ .on = true, .id = ++g_m.made, .type = whole(arg, n, 0), .at = start,
                             .every = real(arg, n, 3), .until = lasts < 0.0f ? -1.0f : start + lasts };
    return py_host_obj(vm, &TIMER, g_m.timers[i].id, 0);
}
FN(delete_timer)
{
    IDLE;
    for (int i = 0; i < MANY_TIMERS; i++) if (g_m.timers[i].id == whole(arg, n, 0)) g_m.timers[i].on = false;
    return py_none();
}
FN(get_mission) { IDLE; return py_host_obj(vm, &MISSION, 0, 0); }

/* --- App --- */

FN(same) { IDLE; return n ? arg[0] : py_none(); }
FN(is_null) { IDLE; return py_int(!n || arg[0].kind == PY_NONE); }
FN(random_number)
{
    IDLE;
    if (n < 1 || arg[0].kind != PY_INT || arg[0].u.i <= 0) return py_raise(vm, "ValueError", "a number above 0");
    /* The game's: 15 bits, so a limit that does not divide them favours the low numbers. */
    g_m.dice = g_m.dice * 214013u + 2531011u;
    return py_int((i32)(g_m.dice >> 16 & 0x7fffu) % arg[0].u.i);
}
FN(game_time) { IDLE; return py_float(g_game_time); }
FN(get_network) { IDLE; return py_host_obj(vm, &NETWORK, 0, 0); }
FN(get_game) { IDLE; return py_host_obj(vm, &GAME, 0, 0); }
FN(next_event) { IDLE; return py_int(MISSION_EVENTS + g_m.next_event++); }
FN(episode_event) { IDLE; return py_int(EPISODE_EVENTS + whole(arg, n, 0)); }
FN(add_broadcast) { IDLE; return add_handler(vm, whole(arg, n, 0), text(arg, n, 2), false) ? py_none() : nothing(); }

/* What the game's text files say, where a script needs it. A name there stands for itself but
 * where something is filled in. The words are ours and no player reads them. */
FN(database_text)
{
    static const struct { const char *key, *says; } FILLED[] = {
        { "Team Killed By", "%s (%s) by %s (%s)" }, { "Team Was Killed", "%s (%s)" },
        { "Killed By", "%s by %s" }, { "Was Killed", "%s" }, { "Num Frags", "%s" },
        { "Ships Left", "%s" }, { "Frag Limit", "%s" },
    };
    IDLE;
    const char *key = text(arg, n, 0);
    for (size_t i = 0; i < COUNT(FILLED); i++) if (!strcmp(FILLED[i].key, key)) return a_text(vm, FILLED[i].says);
    return a_text(vm, key);
}
static py_val database_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "GetString", database_text } };
    return FIND(LIST);
}
static const py_type DATABASE = { "TGLocalizationDatabase", database_attr };
FN(load_database) { IDLE; return py_host_obj(vm, &DATABASE, 0, 0); }

/* The game's managers, one thing with all their functions: their names do not meet. */
static py_val manager_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "IsHost", yes }, { "IsClient", no }, { "IsMultiplayer", yes }, { "GetNetwork", get_network },
        { "GetGameTime", game_time }, { "GetRealTime", game_time }, { "GetTestMenuState", no },
        { "SetFriendlyFireWarningPoints", no_answer },
        { "GetRandomNumber", random_number }, { "MakeEpisodeEventType", episode_event },
        { "AddBroadcastPythonFuncHandler", add_broadcast }, { "RemoveBroadcastHandler", no_answer },
        { "AddEvent", no_answer }, { "Load", load_database }, { "Unload", no_answer },
        { "DeleteTimer", delete_timer },
    };
    return FIND(LIST);
}
static const py_type MANAGER = { "Manager", manager_attr };

static py_val constants_attr(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self;
    return !strcmp(name, "TGNETWORK_INVALID_ID") ? py_int(-1) : nothing();
}
static const py_type NETWORK_NUMBERS = { "TGNetwork", constants_attr };

static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static bool finishes(const char *s, const char *with)
{
    const size_t a = strlen(s), b = strlen(with);
    return a >= b && !strcmp(s + a - b, with);
}

static int event_kind(const char *name)
{
    int i = 0;
    while (i < g_m.kind_count && strcmp(g_m.kinds[i], name)) i++;
    if (i == MANY_KINDS) return -1;
    if (i == g_m.kind_count) snprintf(g_m.kinds[g_m.kind_count++], sizeof(g_m.kinds[0]), "%.39s", name);
    return i + 1;
}

static py_val app_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "IsNull", is_null }, { "Mission_GetNextEventType", next_event },
        { "TGMessage_Create", new_message }, { "TGBufferStream", new_stream },
        { "TGPoint3", new_point }, { "TGString", new_text },
        { "ObjectGroup", new_group }, { "ObjectGroupWithInfo", new_group },
        { "ObjectGroup_FromModule", group_from_module }, { "Game_GetCurrentGame", get_game },
        { "TopWindow_GetTopWindow", a_thing }, { "SortedRegionMenu_GetWarpButton", a_thing },
        { "STTargetMenu_GetTargetMenu", no_answer }, { "SubtitleAction_CreateC", a_thing },
    };
    static const struct { const char *name; i32 value; } NUMBERS[] = {
        { "NULL_ID", 0 }, { "MAX_MESSAGE_TYPES", BC_MAX_MESSAGE_TYPES }, { "CT_SHIP", 1 },
        { "TGNETWORK_CONNECTED", 2 }, { "TGNETWORK_CONNECT_IN_PROGRESS", 3 },
    };
    static const char *const MANAGERS[] = {
        "g_kUtopiaModule", "g_kSystemWrapper", "g_kVarManager", "g_kEventManager",
        "g_kLocalizationManager", "g_kTimerManager", "g_kRealtimeTimerManager",
    };
    for (size_t i = 0; i < COUNT(NUMBERS); i++)
        if (!strcmp(NUMBERS[i].name, name)) return py_int(NUMBERS[i].value);
    for (size_t i = 0; i < COUNT(MANAGERS); i++)
        if (!strcmp(MANAGERS[i], name)) return py_host_obj(vm, &MANAGER, 0, 0);
    if (!strcmp(name, "TGNetwork")) return py_host_obj(vm, &NETWORK_NUMBERS, 0, 0);
    if (begins(name, "ET_") && event_kind(name) > 0) return py_int(event_kind(name));
    if (begins(name, "SPECIES_") || begins(name, "MWT_")) return py_int(0);  /* a picture's, a window's */
    if (finishes(name, "_Cast")) return py_native_named(vm, "a cast", same, self);
    if (finishes(name, "AI_Create") || begins(name, "TGPoint3_GetModel") || !strcmp(name, "TGSequence_Create") ||
        !strcmp(name, "TGScriptAction_Create") || !strcmp(name, "ConditionScript_Create"))
        return py_native_named(vm, "of an order or a scene", a_thing, py_none());
    if (!strcmp(name, "ArtificialIntelligence")) return py_host_obj(vm, &THING, 0, 0);
    return FIND(LIST);
}
static const py_type APP = { "App", app_attr };

/* --- the game's own scripts, as far as a mission calls them on a host without a player --- */

/* Only for the eye: a pane is a thing, a function does nothing. */
static py_val windows_attr(py_vm *vm, py_val self, const char *name)
{
    (void)self;
    if (name[0] == '_') return nothing();
    return begins(name, "g_p") ? py_host_obj(vm, &THING, 0, 0)
                               : py_native_named(vm, "of the windows", no_answer, py_none());
}
static const py_type WINDOWS = { "module", windows_attr };
static py_val things_attr(py_vm *vm, py_val self, const char *name) { return thing_attr(vm, self, name); }
static const py_type THINGS = { "module", things_attr };
static py_val mission_lib_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "CreateTimer", create_timer }, { "GetMission", get_mission }, { "TextBanner", no_answer },
        { "SetupFriendlyFireNoGameOver", no_answer }, { "ShutdownFriendlyFireNoGameOver", no_answer },
    };
    return FIND(LIST);
}
static const py_type MISSION_LIB = { "module", mission_lib_attr };
static py_val helper_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "CreateShip", create_ship } };
    return FIND(LIST);
}
static const py_type HELPER = { "module", helper_attr };
static py_val station_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "CreateAI", station_orders } };
    return FIND(LIST);
}
static const py_type STATION = { "module", station_attr };

/* A module and those it is in; a package that is the mod's own is read. */
static const struct { const char *name; const py_type *type; } MODULES[] = {
    { "App", &APP }, { "MissionLib", &MISSION_LIB }, { "loadspacehelper", &HELPER },
    { "bcdebug", &WINDOWS }, { "DynamicMusic", &WINDOWS }, { "Foundation", &WINDOWS },
    { "LoadBridge", &WINDOWS }, { "UIHelpers", &WINDOWS },
    { "MainMenu", &WINDOWS }, { "MainMenu.mainmenu", &WINDOWS },
    { "Tactical", &WINDOWS }, { "Tactical.Interface", &WINDOWS },
    { "Tactical.Interface.ShieldPercentages", &WINDOWS },
    { "AI", &WINDOWS }, { "AI.Compound", &WINDOWS }, { "AI.Compound.StarbaseAttack", &STATION },
    { "AI.Compound.BasicAttack", &THINGS }, { "AI.Preprocessors", &THINGS },
    { "Multiplayer.MissionMenusShared", &WINDOWS }, { "Multiplayer.MultiplayerMenus", &WINDOWS },
};

static bool our_modules(void)
{
    py_val top;
    for (size_t i = 0; i < COUNT(MODULES); i++) {
        const char *name = MODULES[i].name, *dot = strrchr(name, '.');
        py_val own = py_module(g_m.vm, name, MODULES[i].type), in;
        py_keep(g_m.vm, name, own);
        if (!dot) continue;
        char package[NAME_ROOM];
        snprintf(package, sizeof(package), "%.*s", (int)(dot - name), name);
        if (!py_import(g_m.vm, package, &in)) return false;
        py_set(g_m.vm, in, dot + 1, own);
    }
    return py_import(g_m.vm, "Multiplayer", &top);
}

/* --- calling it --- */

static bool function(const char *path, py_val *fn)
{
    char module[PATH_ROOM];
    const char *dot = strrchr(path, '.');
    py_val m;
    if (!dot) return false;
    snprintf(module, sizeof(module), "%.*s", (int)(dot - path), path);
    return py_import(g_m.vm, module, &m) && py_get(g_m.vm, m, dot + 1, fn);
}

static void set_in(const char *module, const char *name, py_val v)
{
    py_val m;
    py_keep(g_m.vm, "value", v);
    if (py_import(g_m.vm, module, &m)) py_set(g_m.vm, m, name, v);
}

/* True: it came to its end. What it did before an error stays, as in the game. */
static bool call(const char *path, const py_val *arg, int n, bool *said)
{
    py_val fn, result;
    for (int i = 0; i < n; i++) {
        char as[8];
        snprintf(as, sizeof(as), "arg%d", i % 10);
        py_keep(g_m.vm, as, arg[i]);
    }
    const u64 began = bc_us_now();
    const bool ok = function(path, &fn) && py_call(g_m.vm, fn, arg, n, &result);
    const u32 steps = py_steps(g_m.vm);
    TEL("script.call", -1, TEL_S("hook", strrchr(path, '.') + 1), TEL_N("us", bc_us_now() - began),
        TEL_N("steps", steps), TEL_N("memory", py_memory(g_m.vm)), TEL_N("ok", ok),
        TEL_N("trial", !g_m.begun), TEL_S("why", ok ? "" : "error"));
    g_m.tick_steps += steps;
    if (!ok && !*said) {
        LOG_WARN("script", "The mission's %s failed (said once): %s", path, py_error(g_m.vm));
        *said = true;
    }
    return ok;
}

static bool handle(handler *h, event e)
{
    const py_val arg[2] = { py_host_obj(g_m.vm, &MISSION, 0, 0), an_event(g_m.vm, e) };
    return call(h->fn, arg, 2, &h->said);
}
static bool fire(event e)
{
    const int count = g_m.handler_count;            /* one that is added now waits its turn */
    bool good = true;
    g_m.next_wanted = true;
    for (int i = count - 1; i >= 0 && g_m.next_wanted; i--) {
        if (!g_m.handlers[i].own || g_m.handlers[i].type != e.type) continue;
        g_m.next_wanted = false;
        good = handle(&g_m.handlers[i], e) && good;
    }
    for (int i = 0; i < count; i++)
        if (!g_m.handlers[i].own && g_m.handlers[i].type == e.type) good = handle(&g_m.handlers[i], e) && good;
    return good;
}
static void happens(const char *kind, event e)
{
    for (int i = 0; i < g_m.kind_count; i++)
        if (!strcmp(g_m.kinds[i], kind)) {
            e.type = i + 1;
            fire(e);
            return;
        }
}
static event about(i32 ship_id) { return (event){ .dest = ship_id, .message = -1 }; }

/* Whether a player may start the script once more now. */
static bool may_ask(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return true;       /* one of the server's */
    f32 *used = &g_m.asks[slot].used, *at = &g_m.asks[slot].at;
    *used = fmaxf(0.0f, *used - fmaxf(0.0f, g_game_time - *at) * ASKS_A_SECOND);
    *at = g_game_time;
    if (*used + 1.0f <= ASKS) {
        *used += 1.0f;
        return true;
    }
    if (!g_m.asks_said) LOG_WARN("script", "slot=%d: sends more than a player can mean, and the "
                                 "mission's script does not hear all of it (said once)", slot);
    g_m.asks_said = true;
    return false;
}

/* A ship's making is an event that waits until the call that made it is over, and nobody
 * hears of the ship before it has its place. A player's waits, too, until that player may
 * start the script again; what happens to the ship meanwhile is told all the same. */
static void after_a_call(void)
{
    int kept = 0;
    for (int i = 0; i < g_m.created_count; i++) {
        const i32 id = g_m.created[i];
        const ship *s = ship_by_id(id);
        if (!s) continue;                           /* gone again */
        if (s->player && !may_ask(s->slot)) g_m.created[kept++] = id;
        else happens("ET_OBJECT_CREATED_NOTIFY", about(id));
    }
    g_m.created_count = kept;
    bc_server_ships_tell_new();
}

/* Whether this tick has time left for what comes as often as players like. */
static bool has_time(void)
{
    if (g_m.tick_steps <= HITS_STEPS) return true;
    if (!g_m.full_said) LOG_WARN("script", "The mission's script has used up its time in this tick: "
                                 "it does not hear of the hits and teams left in it (said once)");
    g_m.full_said = true;
    return false;
}

/* The windows of the mission's own: they are built and filled for a host without eyes. */
static const char *const FOR_THE_EYE[] = { "RebuildPlayerList", "RebuildInfoPane", "ResetLimitInfo",
                                           "RebuildShipSelectWindow", "UpdateStartButton" };

static bool load(bool first, char *why, size_t room)
{
    static const char *const NEEDED[] = { "Multiplayer.MissionShared", "Multiplayer.SpeciesToShip",
                                          "Multiplayer.Modifier" };
    char build[NAME_ROOM + 16];
    py_val m;
    py_free(g_m.vm);
    const py_host host = g_m.host;
    const u32 dice = g_m.dice;
    char module[PATH_ROOM], menus[sizeof(g_m.menus)];
    memcpy(module, g_m.module, sizeof(module));
    memcpy(menus, g_m.menus, sizeof(menus));
    memset(&g_m, 0, sizeof(g_m));
    g_m.host = host;
    g_m.host.steps = LOAD_STEPS;
    g_m.dice = dice;
    memcpy(g_m.module, module, sizeof(module));
    memcpy(g_m.menus, menus, sizeof(menus));
    g_m.group_count = 2;
    g_m.telling = -1;
    g_m.made = RING * 4;                            /* no number is one of an empty place */
    g_m.vm = py_new(&g_m.host);
    if (!g_m.vm) {
        snprintf(why, room, "there is no memory for the scripts");
        return false;
    }
    bool good = our_modules() && py_import(g_m.vm, g_m.module, &m) && py_import(g_m.vm, g_m.menus, &m);
    for (size_t i = 0; good && i < COUNT(NEEDED); i++) good = py_import(g_m.vm, NEEDED[i], &m);
    if (!good) {
        snprintf(why, room, "The script %s does not run here: %.300s", g_m.module, py_error(g_m.vm));
        return false;
    }
    if (first) py_import_ahead(g_m.vm);             /* later no file is read any more */
    for (size_t i = 0; i < COUNT(FOR_THE_EYE); i++)
        set_in(g_m.menus, FOR_THE_EYE[i], py_native_named(g_m.vm, FOR_THE_EYE[i], no_answer, py_none()));
    const char *mission = strrchr(g_m.module, '.');
    snprintf(build, sizeof(build), "Build%.60sMenus", mission ? mission + 1 : g_m.module);
    set_in(g_m.menus, build, py_native_named(g_m.vm, "of the menus", no_answer, py_none()));
    set_in("Multiplayer.MissionShared", "g_pStartingSet", py_host_obj(g_m.vm, &SET, 0, 0));
    if (g_frag_limit > 0) set_in(g_m.menus, "g_iFragLimit", py_int(g_frag_limit));
    return true;
}

/* As the host's StartMission does once its menus are through: the mission is told of, and
 * then it makes its starbase, which starts everything else. */
static bool initialize(void)
{
    char path[PATH_ROOM + 32];
    const py_val mission = py_host_obj(g_m.vm, &MISSION, 0, 0);
    bool said = false;
    snprintf(path, sizeof(path), "%.*s.Initialize", PATH_ROOM, g_m.module);
    return call(path, &mission, 1, &said);
}
static bool make_starbase(void)
{
    char path[PATH_ROOM + 32];
    bool said = false;
    snprintf(path, sizeof(path), "%.*s.CreateStarbase", PATH_ROOM, g_m.module);
    return call(path, NULL, 0, &said);
}

/* What the clock has come to. With `all`, as if every timer were due. */
static bool ring_timers(bool all)
{
    bool good = true;
    for (int i = 0; i < MANY_TIMERS; i++) {
        timer *t = &g_m.timers[i];
        if (!t->on || (!all && t->at > g_game_time)) continue;
        const int type = t->type;
        t->at += t->every;
        t->on = !all && t->every > 0.0f && (t->until < 0.0f || t->at <= t->until);
        good = fire((event){ .type = type, .message = -1 }) && good;
    }
    return good;
}

bool bc_script_mission_start(const py_host *host, char *why, size_t room)
{
    bc_script_mission_stop();
    if (!bc_mode()->by_script) return true;
    const char *last = strrchr(g_map_name, '.');
    snprintf(g_m.module, sizeof(g_m.module), "%s", g_map_name);
    snprintf(g_m.menus, sizeof(g_m.menus), "%sMenus", g_m.module);
    if (!last) {
        snprintf(why, room, "%s is not a mission's script", g_map_name);
        return false;
    }
    g_m.host = *host;
    g_m.dice = bc_ms_now();
    if (!load(true, why, room)) return false;
    if (!initialize() || !make_starbase() || !ring_timers(true)) {           /* for its files: nothing comes of it yet */
        snprintf(why, room, "The script %s does not run here: %.300s", g_m.module, py_error(g_m.vm));
        return false;
    }
    g_m.on = true;
    LOG_INFO("init", "The rules of this mission are run from the script %s", g_m.module);
    return true;
}

void bc_script_mission_stop(void)
{
    py_free(g_m.vm);
    memset(&g_m, 0, sizeof(g_m));
}

void bc_script_mission_renew(void)
{
    char why[400];
    if (!g_m.on) return;
    if (!load(false, why, sizeof(why))) {
        LOG_ERROR("script", "%s", why);
        g_m.on = true;                              /* a round without its rules, and it was said */
        return;
    }
    g_m.on = g_m.begun = g_m.renewed = true;
    g_m.began = g_game_time;
    initialize();
    py_settle(g_m.vm);
}

bool bc_script_mission_rests(void)
{
    const f32 age = g_game_time - g_m.began;
    return g_m.begun && age >= 0.0f && age < RESTS;
}

void bc_script_mission_begin(void)
{
    if (!g_m.on) return;
    if (!g_m.renewed) bc_script_mission_renew();
    g_m.renewed = false;
    if (!g_m.begun) return;
    py_budget(g_m.vm, BEGIN_STEPS);
    make_starbase();
    py_budget(g_m.vm, CALL_STEPS);
    after_a_call();
}

void bc_script_mission_tick(void)
{
    if (!g_m.begun) return;
    g_m.tick_steps = 0;
    if (!g_game_ended) ring_timers(false);          /* the round is over: nothing more comes */
    for (int i = 0; i < MANY_SHIPS; i++) {
        ship *s = &g_m.ships[i];
        if (s->state != BURNING || s->burnt > g_game_time) continue;
        const i32 id = s->id;
        happens("ET_OBJECT_DESTROYED", about(id));
        if (s->state == BURNING && s->id == id) s->state = FREE;    /* or it is another's now */
    }
    after_a_call();
}

bool bc_script_mission_may_ask(int slot) { return !g_m.begun || may_ask(slot); }

bool bc_script_mission_tell(int slot, int system, int player_limit, int time_limit, i32 end_time)
{
    static const char SHARED[] = "Multiplayer.MissionMenusShared";
    if (!g_m.begun) return false;
    set_in(SHARED, "g_iSystem", py_int(system));
    set_in(SHARED, "g_iPlayerLimit", py_int(player_limit));
    set_in(SHARED, "g_iTimeLimit", py_int(time_limit < 0 ? -1 : time_limit));
    set_in("Multiplayer.MissionShared", "g_iTimeLeft", py_int(end_time - (i32)g_game_time));
    char path[PATH_ROOM + 32];
    snprintf(path, sizeof(path), "%.*s.InitNetwork", PATH_ROOM, g_m.module);
    const py_val player = py_int(bc_player_id_of(&g_player_ids, slot));
    g_m.telling = slot;
    g_m.told_init = false;
    call(path, &player, 1, &g_m.call_said);
    g_m.telling = -1;
    return g_m.told_init;
}

void bc_script_mission_joined(i32 player)
{
    if (!g_m.begun || !may_ask(bc_player_slot_of(&g_player_ids, player))) return;
    happens("ET_NEW_PLAYER_IN_GAME", (event){ .player = player, .message = -1 });
    after_a_call();
}

/* What a player may ask of the script goes with the connection, not to the next one there. */
void bc_script_mission_seat_free(int slot)
{
    if (slot > 0 && slot < BC_MAX_PLAYERS) memset(&g_m.asks[slot], 0, sizeof(g_m.asks[slot]));
}

void bc_script_mission_left(i32 player)
{
    if (!g_m.begun) return;
    happens("ET_NETWORK_DELETE_PLAYER", (event){ .player = player, .message = -1 });
    after_a_call();
}

void bc_script_mission_ship(int slot)
{
    if (!g_m.begun) return;
    if (!new_ship(slot)) LOG_WARN("script", "slot=%d: the mission's script cannot be told of this ship", slot);
    after_a_call();
}

void bc_script_mission_team(int slot, const u8 *payload, int len)
{
    if (!g_m.begun || len <= 0 || len > STREAM_ROOM || !has_time() || !may_ask(slot)) return;
    stream said = { .len = len };
    memcpy(said.data, payload, (size_t)len);
    const py_val m = a_stream(g_m.vm, g_m.messages, &MESSAGE, &said);
    happens("ET_NETWORK_MESSAGE_EVENT", (event){ .player = bc_player_id_of(&g_player_ids, slot),
                                                 .message = py_host_id(m) });
    after_a_call();
}

/* A hit is an event for the shields and one for the hull. */
void bc_script_mission_hurt(i32 by, int slot, f32 shields, f32 hull)
{
    const ship *s = g_m.begun ? ship_in(slot) : NULL;
    if (!s || !has_time()) return;
    event e = about(s->id);
    e.by = by;
    e.damage = shields;
    if (shields > 0.0f) happens("ET_WEAPON_HIT", e);
    e.damage = hull;
    e.hull = true;
    if (hull > 0.0f) happens("ET_WEAPON_HIT", e);
}

void bc_script_mission_lost(i32 by, int slot, f32 burns)
{
    ship *s = g_m.begun ? ship_in(slot) : NULL;
    if (!s) return;
    s->state = BURNING;
    s->burnt = g_game_time + burns;
    event e = about(s->id);
    e.by = by;
    happens("ET_OBJECT_EXPLODING", e);
    after_a_call();
}

void bc_script_mission_took_away(int slot)
{
    ship *s = g_m.begun ? ship_in(slot) : NULL;
    if (s) s->state = FREE;
}

int bc_script_mission_enemies(i32 id, i32 *out, int room)
{
    const ship *own = g_m.begun ? ship_by_id(id) : NULL;
    int count = 0;
    if (!own || !own->station) return 0;
    const group *g = group_at(own->at);
    if (own->by_ref) {
        const group_ref *way = &g_m.refs[own->at];
        py_val m, v;
        if (!py_import(g_m.vm, way->module, &m) || !py_get(g_m.vm, m, way->name, &v) ||
            py_host_type(v) != &GROUP) return 0;
        g = group_at(py_host_id(v));
    }
    for (int i = 0; i < MANY_SHIPS && count < room; i++)
        if (g_m.ships[i].state == HERE && g_m.ships[i].id != id && in_group(g, g_m.ships[i].name) >= 0)
            out[count++] = g_m.ships[i].id;
    return count;
}
