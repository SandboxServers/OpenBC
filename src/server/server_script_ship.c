/* The ships as a mission's script sees them, their one set, and groups of ships by name. */
#include "server_script_inside.h"
#include "server_script_mission.h"
#include "server_ships.h"

#include "openbc/collision.h"
#include "openbc/log.h"
#include "openbc/movement.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"

#include <stdio.h>

#define IN_GROUP 256

bc_script_ship_t g_script_ships[BC_SCRIPT_SHIPS];
static bool g_in_play;

static const py_type SHIP, SET, GROUP;

void bc_script_ships_clear(bool in_play)
{
    memset(g_script_ships, 0, sizeof(g_script_ships));
    g_in_play = in_play;
}
bool bc_script_ships_in_play(void) { return g_in_play; }
void bc_script_ships_hold(py_vm *vm)
{
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++)
        if (g_script_ships[i].state != FREE && g_script_ships[i].station) py_hold(vm, g_script_ships[i].targets);
}
bc_script_ship_t *bc_script_ship_new(void)
{
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        if (g_script_ships[i].state != FREE) continue;
        memset(&g_script_ships[i], 0, sizeof(g_script_ships[i]));
        g_script_ships[i].state = HERE;
        return &g_script_ships[i];
    }
    return NULL;
}
bc_script_ship_t *bc_script_ship_by_id(i32 id)
{
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++)
        if (g_script_ships[i].state != FREE && g_script_ships[i].id == id) return &g_script_ships[i];
    return NULL;
}
bc_script_ship_t *bc_script_ship_in(int slot)
{
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++)
        if (g_script_ships[i].state == HERE && g_script_ships[i].slot == slot) return &g_script_ships[i];
    return NULL;
}
/* A wreck keeps its name until it has burned out; one that is whole comes first. */
bc_script_ship_t *bc_script_ship_named(const char *name)
{
    bc_script_ship_t *wreck = NULL;
    for (int i = 0; name[0] && i < BC_SCRIPT_SHIPS; i++) {
        bc_script_ship_t *s = &g_script_ships[i];
        if (s->state == FREE || s->state == LEAVING || strcmp(s->name, name)) continue;
        if (s->state == HERE) return s;
        wreck = s;
    }
    return wreck;
}
bc_script_ship_t *bc_script_ship_of(py_vm *vm, py_val v)
{
    bc_script_ship_t *s = py_host_type(v) == &SHIP ? bc_script_ship_by_id(py_host_id(v)) : NULL;
    if (!s) py_raise(vm, "RuntimeError", "that ship is gone");
    return s;
}
py_val bc_script_a_ship(py_vm *vm, const bc_script_ship_t *s)
{
    return s ? py_host_obj(vm, &SHIP, s->id, 0) : py_none();
}
py_val bc_script_the_set(py_vm *vm) { return py_host_obj(vm, &SET, 0, 0); }

/* --- a ship --- */

FN(no_answer) { IDLE; return py_none(); }
FN(no) { IDLE; return py_int(0); }
FN(a_thing);
static py_val thing_attr(py_vm *vm, py_val self, const char *name)  /* for the eye, whatever it is */
{
    (void)self;
    return name[0] == '_' ? nothing() : py_native_named(vm, "of a picture or a sound", a_thing, py_none());
}
static const py_type THING = { "Effect", thing_attr };
FN(a_thing) { IDLE; return py_host_obj(vm, &THING, 0, 0); }

#define WITH_SHIP bc_script_ship_t *s = bc_script_ship_of(vm, self); IDLE; if (!s) return nothing()
FN(ship_id) { IDLE; return py_int(py_host_id(self)); }
FN(ship_name) { WITH_SHIP; return py_str(vm, s->name); }
FN(ship_kind) { WITH_SHIP; return py_int(s->species); }
FN(ship_player) { WITH_SHIP; return py_int(s->player); }
FN(ship_script)
{
    WITH_SHIP;
    char name[80];
    const bc_ship_class_t *cls;
    if (s->script[0]) return py_str(vm, s->script);
    if (s->slot < BC_BASE_SLOT || !bc_script_ship_state(s, &cls)) return py_none();     /* a player's comes without */
    snprintf(name, sizeof(name), "ships.%s", cls->name);
    return py_str(vm, name);
}
FN(ship_set_script)
{
    WITH_SHIP;
    snprintf(s->script, sizeof(s->script), "%s", n ? py_text(arg[0]) : "");
    return py_none();
}
/* -1 and -2 are the sides of ships nobody flies; whose a player's is, the server knows. */
FN(ship_set_player)
{
    WITH_SHIP;
    const i32 id = whole(arg, n, 0);
    if (s->slot < BC_BASE_SLOT || id > 0 || id < -128) return py_none();
    s->player = id;
    bc_server_ships_side(s->slot, id);
    return py_none();
}
FN(ship_is_players) { WITH_SHIP; return py_int(s->player != 0); }
FN(ship_radius) { WITH_SHIP; return py_float(s->radius); }
FN(ship_dying) { WITH_SHIP; return py_int(s->state == BURNING); }
FN(ship_set)
{
    WITH_SHIP;
    return bc_script_story_on() ? bc_script_story_set_of(vm, g_peers.peers[s->slot].ship.place)
                                : bc_script_the_set(vm);
}
FN(ship_is_a) { IDLE; return py_int(whole(arg, n, 0) == 1); }       /* CT_SHIP */
FN(ship_put)
{
    WITH_SHIP;
    const bc_vec3_t *to = n == 1 ? bc_script_point_of(arg[0]) : NULL;
    if (!to) return py_raise(vm, "TypeError", "not a point");
    if (g_in_play && s->slot >= BC_BASE_SLOT && s->state == HERE) bc_server_ships_put(s->slot, *to);
    return py_none();
}
/* --- running into each other --- */

enum { MANY_THROUGH = (int)(sizeof(g_script_ships[0].through) / sizeof(i32)) };
static int through_at(const bc_script_ship_t *s, i32 id)        /* -1: it does run into that one */
{
    int i = 0;
    while (i < MANY_THROUGH && s->through[i] != id) i++;
    return i < MANY_THROUGH ? i : -1;
}
FN(ship_collides) { WITH_SHIP; s->passes = !whole(arg, n, 0); return py_none(); }
FN(ship_unhurt) { WITH_SHIP; s->unhurt = whole(arg, n, 0) != 0; return py_none(); }
FN(ship_collides_with)                              /* EnableCollisionsWith(other, yes): both agree */
{
    WITH_SHIP;
    bc_script_ship_t *other = n && py_host_type(arg[0]) == &SHIP ? bc_script_ship_by_id(py_host_id(arg[0])) : NULL;
    if (!other || other == s) return py_none();
    bc_script_ship_t *const both[2] = { s, other };
    for (int i = 0; i < 2; i++) {
        const i32 id = both[!i]->id;
        int at = through_at(both[i], id);
        if (whole(arg, n, 1)) { if (at >= 0) both[i]->through[at] = 0; }
        else if (at < 0 && (at = through_at(both[i], 0)) >= 0) both[i]->through[at] = id;
    }
    return py_none();
}

/* One the server flies, whole or burning. One with a number is a player's to the original's host,
 * which then does no damage itself: that player's game tells of it, or, where a mod gives a side's
 * number to ships nobody flies, the mod's own script sees to it. */
static bool runs_into_others(const bc_script_ship_t *s)
{
    const bc_peer_t *p = &g_peers.peers[s->slot];
    return (s->state == HERE || s->state == BURNING) && s->slot >= BC_BASE_SLOT && s->player <= 0 && !s->passes &&
           (!s->player || g_collision_dmg) &&
           p->ship.object_id == s->id && (p->has_ship ? p->ship.alive : p->ship.dying_time > 0.0f);
}
/* Those without a number also with collisions off: on the original that is about players' ships,
 * and it takes one with a number for such a ship. */
void bc_script_ships_collide(f32 dt)
{
    static bool touching[BC_SCRIPT_SHIPS][BC_SCRIPT_SHIPS];
    if (!g_in_play) return;
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *a = &g_script_ships[i];
        for (int j = i + 1; j < BC_SCRIPT_SHIPS; j++) {
            const bc_script_ship_t *b = &g_script_ships[j];
            bc_peer_t *pa = &g_peers.peers[a->slot], *pb = &g_peers.peers[b->slot];
            const bool meet = runs_into_others(a) && runs_into_others(b) && through_at(a, b->id) < 0 &&
                              bc_same_place(&pa->ship, &pb->ship);
            const bc_ship_class_t *ca = meet ? bc_registry_get_ship(&g_registry, pa->class_index) : NULL;
            const bc_ship_class_t *cb = meet ? bc_registry_get_ship(&g_registry, pb->class_index) : NULL;
            bc_contact_t hit;
            if (!ca || !cb) { touching[i][j] = false; continue; }
            const bool before = touching[i][j];
            const bc_vec3_t rest = { 0.0f, 0.0f, 0.0f };
            if (!bc_ships_collide(&pa->ship, ca, &pb->ship, cb, &touching[i][j], dt, &hit)) continue;
            /* a station stays where it is */
            if (ca->server_only) pa->ship.vel = pa->ship.spin = rest; else bc_script_helm_pushed(a);
            if (cb->server_only) pb->ship.vel = pb->ship.spin = rest; else bc_script_helm_pushed(b);
            if (!before) LOG_INFO("script", "%s runs into %s", a->name, b->name);
            if (!a->player && !b->player) {
                if (!a->unhurt) bc_ship_collided(a->slot, hit.force_a, hit.at, before);
                if (!b->unhurt) bc_ship_collided(b->slot, hit.force_b, hit.at, before);
            }
            /* Both hear of it, the older ship first, and what comes of that waits for the second. */
            bc_script_mission_collided(b->slot, a->slot, hit.force_a, hit.at);
            bc_script_mission_collided(a->slot, b->slot, hit.force_b, hit.at);
            bc_script_parts_settle();
        }
    }
}

FN(ship_attach)                                     /* what looks at who is near it */
{
    WITH_SHIP;
    return n && !bc_script_near_attach(vm, arg[0], s->id) ? nothing() : py_none();
}
static py_val ship_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetObjID", ship_id }, { "GetName", ship_name }, { "GetNetType", ship_kind },
        { "GetNetPlayerID", ship_player }, { "SetNetPlayerID", ship_set_player }, { "IsPlayerShip", ship_is_players },
        { "GetScript", ship_script }, { "SetScript", ship_set_script }, { "SetCollisionsOn", ship_collides }, { "SetTargetable", no_answer },
        { "GetRadius", ship_radius }, { "GetClonedModelRadius", ship_radius },
        { "IsDying", ship_dying }, { "IsDead", no },
        { "IsTypeOf", ship_is_a }, { "GetContainingSet", ship_set }, { "SetTranslate", ship_put },
        { "AttachObject", ship_attach }, { "UpdateNodeOnly", no_answer }, { "DisableCollisionDamage", ship_unhurt },
        { "EnableCollisionsWith", ship_collides_with },
        { "CallNextHandler", no_answer },
    };
    py_val v = FIND(LIST);
    if (!v.kind) v = bc_script_story_ship(vm, self, name);
    if (!v.kind) v = bc_script_mission_ship_attr(vm, self, name);
    if (!v.kind) v = bc_script_helm_attr(vm, self, name);
    return v.kind ? v : bc_script_parts_attr(vm, self, name);
}
static const py_type SHIP = { "ShipClass", ship_attr };

/* --- the set --- */

/* A ship the script is still moving stands where it was made, and is in its own way there.
 * A planet, a sun with its glow and an asteroid count as on the original, a nebula never does.
 * A mod's script can look for ever where a sun covers all it would take (the original hangs in
 * that); the limit on its steps ends it here, and the log says what came of it. */
enum { MANY_TRIES = 1000 };
static int g_taken;
py_val bc_script_place_is_free(py_vm *vm, const py_val *arg, int n, int place)
{
    const bc_vec3_t *to = n > 1 ? bc_script_point_of(arg[0]) : NULL;
    if (!to) return py_raise(vm, "TypeError", "not a point");
    const f32 need = real(arg, n, 1);
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        if (s->state != HERE || g_peers.peers[s->slot].ship.place != place) continue;
        if (bc_vec3_len(bc_vec3_sub(g_peers.peers[s->slot].ship.pos, *to)) <= need + s->radius)
            return py_int(0);
    }
    const bool is_free = bc_world_is_free(&g_world, (u8)place, *to, need);
    g_taken = is_free ? 0 : g_taken + 1;
    if (g_taken == MANY_TRIES)
        LOG_WARN("script", "%d places in a row for a ship lie in a planet or sun of %s: the script finds none, and the "
                 "ship stays where it was made, in it perhaps. This mission doesn't suit the map", MANY_TRIES, g_world.name);
    return py_int(is_free);
}
/* The server's own set: the map's, and in a campaign mission where the players are. */
FN(set_is_empty)
{
    IDLE;
    return bc_script_place_is_free(vm, arg, n, bc_script_story_on() ? bc_script_story_players_place() : 0);
}
FN(set_space) { IDLE; return bc_script_space(vm); }
/* A campaign mission knows the set by the name it gave the players' region */
FN(set_name) { IDLE; return py_str(vm, bc_script_story_on() ? bc_script_story_players_region() : g_world.name); }
/* pSet.GetObject(name): a ship of that name, else None */
FN(set_object)
{
    IDLE;
    const bc_script_ship_t *s = n ? bc_script_ship_named(py_text(arg[0])) : NULL;
    /* a story's players' set: not one that has left for another region */
    if (s && bc_script_story_on() && !bc_script_story_in_players(g_peers.peers[s->slot].ship.place))
        return py_none();
    return s ? bc_script_a_ship(vm, s) : py_none();
}
FN(set_delete)
{
    IDLE;
    if (n) bc_script_story_delete_named(py_text(arg[0]), bc_script_story_players_place());
    return py_none();
}
static py_val set_attr(py_vm *vm, py_val self, const char *name)
{
    if (bc_script_story_on() && !strcmp(name, "DeleteObjectFromSet"))
        return py_native(vm, "DeleteObjectFromSet", set_delete, self);
    static const entry LIST[] = { { "IsLocationEmptyTG", set_is_empty }, { "GetName", set_name },
                                  { "GetProximityManager", set_space }, { "GetObject", set_object } };
    const py_val v = FIND(LIST);
    return v.kind ? v : bc_script_set_attr(vm, self, name);
}
static const py_type SET = { "SetClass", set_attr };

/* --- groups of ships, by name: a list of the names is tied to each --- */

py_val bc_script_group(py_vm *vm)
{
    const bc_script_group_t none = { 0, false, 0 };
    const py_val names = py_list(vm, NULL, 0), v = py_host_data(vm, &GROUP, &none, sizeof(none));
    py_tie(v, names);
    return v;
}
bc_script_group_t *bc_script_group_of(py_val v) { return py_data(v, &GROUP); }

static int place_in(py_val names, const char *name)
{
    for (int i = 0; i < py_len(names); i++) if (!strcmp(py_text(py_at(names, i)), name)) return i;
    return -1;
}
bool bc_script_in_group(py_val group, const char *name) { return place_in(py_tied(group), name) >= 0; }

static void changes(py_val group)
{
    bc_script_group_t *g = bc_script_group_of(group);
    g->changed = true;
    g->version++;
}
static py_val add_name(py_vm *vm, py_val group, py_val name)
{
    const py_val names = py_tied(group);
    if (place_in(names, py_text(name)) >= 0) return py_none();
    if (py_len(names) == IN_GROUP) return py_raise(vm, "MemoryError", "too many names in a group");
    if (strlen(py_text(name)) >= BC_SCRIPT_NAME) name = py_strn(vm, py_text(name), BC_SCRIPT_NAME - 1);
    py_append(vm, names, name);
    changes(group);
    return py_none();
}

FN(new_group) { IDLE; return bc_script_group(vm); }
FN(group_add)
{
    IDLE;
    return n && arg[0].kind == PY_STR ? add_name(vm, self, arg[0]) : py_raise(vm, "TypeError", "a name");
}
FN(group_remove)
{
    IDLE;
    const int i = n ? place_in(py_tied(self), py_text(arg[0])) : -1;
    if (i >= 0) py_cut_one(py_tied(self), i);
    changes(self);
    return py_int(i >= 0);
}
FN(group_clear)
{
    IDLE;
    py_cut(py_tied(self), 0);
    changes(self);
    return py_int(1);
}
FN(group_has) { IDLE; return py_int(n && bc_script_in_group(self, py_text(arg[0]))); }
FN(group_names)
{
    IDLE;
    static py_val name[IN_GROUP];                   /* too much for the stack */
    const py_val names = py_tied(self);
    for (int i = 0; i < py_len(names); i++) name[i] = py_at(names, i);
    return py_tuple(vm, name, py_len(names));
}
/* The ships there are of it, burning ones too */
FN(group_ships)
{
    IDLE;
    static py_val there[BC_SCRIPT_SHIPS];
    const py_val names = py_tied(self);
    int count = 0;
    for (int i = 0; i < py_len(names) && count < BC_SCRIPT_SHIPS; i++) {
        const bc_script_ship_t *s = bc_script_ship_named(py_text(py_at(names, i)));
        if (s) there[count++] = bc_script_a_ship(vm, s);
    }
    return py_tuple(vm, there, count);
}
FN(group_count) { const py_val there = group_ships(vm, self, arg, n); return py_int(py_len(there)); }
FN(group_ships_in)
{
    return n && py_host_type(arg[0]) == &SET ? group_ships(vm, self, arg, n) : py_tuple(vm, NULL, 0);
}
FN(group_tell) { IDLE; bc_script_group_of(self)->told |= (u8)whole(arg, n, 0); return py_none(); }
FN(group_tell_not) { IDLE; bc_script_group_of(self)->told &= (u8)~whole(arg, n, 0); return py_none(); }
/* group["name"] = {"Priority": 1.0}, of a campaign's ObjectGroupWithInfo: the name is taken */
FN(group_put)
{
    IDLE;
    if (n < 1 || arg[0].kind != PY_STR) return py_raise(vm, "TypeError", "a name");
    bc_script_story_left_out(STORY_PRIORITY);
    return add_name(vm, self, arg[0]);
}
static py_val group_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "AddName", group_add }, { "RemoveName", group_remove }, { "RemoveAllNames", group_clear },
        { "IsNameInGroup", group_has }, { "GetNameTuple", group_names },
        { "GetActiveObjectTuple", group_ships }, { "GetActiveObjectTupleInSet", group_ships_in },
        { "GetNumActiveObjects", group_count },
        { "SetEventFlag", group_tell }, { "ClearEventFlag", group_tell_not },
    };
    if (bc_script_story_on() && !strcmp(name, "__setitem__"))
        return py_native(vm, "__setitem__", group_put, self);
    return FIND(LIST);
}
static const py_type GROUP = { "ObjectGroup", group_attr };

/* The class, which is called for a new one and has numbers. */
static py_val group_class_attr(py_vm *vm, py_val self, const char *name)
{
    static const number LIST[] = {
        { "ENTERED_SET", BC_GROUP_ENTERED }, { "EXITED_SET", BC_GROUP_EXITED },
        { "DESTROYED", BC_GROUP_DESTROYED }, { "GROUP_CHANGED", BC_GROUP_CHANGED },
    };
    if (!strcmp(name, "__call__")) return py_native(vm, "ObjectGroup", new_group, self);
    return find_number(LIST, COUNT(LIST), name);
}
static const py_type GROUP_CLASS = { "ObjectGroup", group_class_attr };

/* A group is itself; a name, or a list of names and groups, makes a new one. */
static py_val force_to_group(py_vm *vm, py_val v, int depth)
{
    if (bc_script_group_of(v)) return v;
    if (v.kind == PY_STR) {
        const py_val g = bc_script_group(vm);
        return add_name(vm, g, v).kind ? g : nothing();
    }
    if ((v.kind != PY_TUPLE && v.kind != PY_LIST) || depth > 8) return py_none();
    if (py_len(v) == 1) return force_to_group(vm, py_at(v, 0), depth + 1);
    const py_val g = bc_script_group(vm);
    for (int i = 0; i < py_len(v); i++) {
        const py_val one = force_to_group(vm, py_at(v, i), depth + 1), names = py_tied(one);
        if (!one.kind) return nothing();
        for (int k = 0; k < py_len(names); k++) if (!add_name(vm, g, py_at(names, k)).kind) return nothing();
    }
    return g;
}
FN(group_from) { IDLE; return n ? force_to_group(vm, arg[0], 0) : py_none(); }
FN(group_from_module)
{
    IDLE;
    py_val m, v = nothing();
    if (n < 2 || !py_import(vm, py_text(arg[0]), &m)) return n < 2 ? py_raise(vm, "TypeError", "where, and its name") : nothing();
    if (!py_get(vm, m, py_text(arg[1]), &v)) return nothing();
    return bc_script_group_of(v) ? v : py_none();
}

/* The set doesn't matter: there is one. */
FN(find_by_name) { IDLE; return bc_script_a_ship(vm, n > 1 ? bc_script_ship_named(py_text(arg[1])) : NULL); }
FN(find_by_id) { IDLE; return bc_script_a_ship(vm, bc_script_ship_by_id(whole(arg, n, 1))); }
FN(find_any)
{
    IDLE;
    const i32 id = whole(arg, n, 0);
    const py_val close = bc_script_near_by_id(id);
    const bc_script_ship_t *s = bc_script_ship_by_id(id);
    return s ? bc_script_a_ship(vm, s) : close.kind ? close : bc_script_part_by_id(vm, id);
}
FN(cast_ship) { IDLE; return n && py_host_type(arg[0]) == &SHIP ? arg[0] : py_none(); }
FN(cast_object) { IDLE; return n && (py_host_type(arg[0]) == &SHIP || bc_script_is_thing(arg[0])) ? arg[0] : py_none(); }

py_val bc_script_ship_app(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "ObjectGroupWithInfo", new_group }, { "ObjectGroup_FromModule", group_from_module },
        { "ObjectGroup_ForceToGroup", group_from },
        { "ShipClass_GetObject", find_by_name }, { "ObjectClass_GetObject", find_by_name },
        { "ShipClass_GetObjectByID", find_by_id }, { "ObjectClass_GetObjectByID", find_by_id },
        { "TGObject_GetTGObjectPtr", find_any }, { "SetClass_GetNull", no_answer },
        { "ShipClass_Cast", cast_ship }, { "ObjectClass_Cast", cast_object },
        { "PhysicsObjectClass_Cast", cast_ship }, { "DamageableObject_Cast", cast_ship },
    };
    const py_val self = py_none();
    if (!strcmp(name, "ObjectGroup")) return py_host_obj(vm, &GROUP_CLASS, 0, 0);
    return FIND(LIST);
}
