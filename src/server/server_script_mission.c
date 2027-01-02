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
#include "server_script_inside.h"
#include "server_ships.h"

#include "openbc/game_builders.h"
#include "openbc/handshake.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_mode.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A call may take, and in one tick all that players can cause as often as they like: hits
 * and choices of a team. See server_script_game.c for what that is in time. A new game walks
 * its starbase out of the middle step by step, and is no tick's. */
#define CALL_STEPS   100000u
#define CLOCK_STEPS  500000u                        /* what its own clocks start: a wave with all its orders, and a
                                                     * new ship: a script may give all ships new ones */
#define DEAR_STEPS 20000u           /* what the clocks took: the rest of such a tick is kept short */
#define HITS_STEPS   200000u
#define ORDERS_STEPS 100000u                        /* no further ship's orders are asked after these */
#define BEGIN_STEPS  4000000u
#define LOAD_STEPS   40000000u

/* What else a player's messages start (being told the rules, coming in, a ship, a team): so
 * many at once and then so many a second. Joining takes four of them. */
#define ASKS         8.0f
#define ASKS_A_SECOND 2.0f
/* What a player's game says of its own ship (target, alert, tractor) comes with the keys: it
 * counts by itself, so that changing targets fast takes no team or ship from that player. */
#define TELLS        16.0f
#define TELLS_A_SECOND 8.0f
#define RESTS        5.0f                           /* seconds of a new game nobody can end */

#define NAME_ROOM    64
#define PATH_ROOM    128
#define HOST_ID      1                              /* the players are numbered from 2 */
#define EPISODE_EVENTS 100000                       /* MakeEpisodeEventType(n) is this and n */
#define MISSION_EVENTS 50000                        /* GetNextEventType() counts from here */

enum { MANY_HANDLERS = 64, MANY_TIMERS = 32, MANY_SHIPS = BC_SCRIPT_SHIPS,
       /* made by scripts and soon let go; the oldest is used again, and one kept too long
        * is no longer what it was, which its number shows */
       RING = 32, STREAM_ROOM = 1024 };

typedef struct { int type; char fn[PATH_ROOM]; bool said, own; i32 about; } handler;
/* own: the mission's, or with about, one ship's; else it hears them all */
typedef struct { bool on; i32 id; int type; f32 at, every, until; } timer;
typedef struct { i32 no; u8 data[STREAM_ROOM]; int len, at, room; } stream;
typedef struct { f32 used, at; } allowance;
typedef struct { i32 no, dest, by, player, message; int type; f32 damage; bool hull; i32 from; bc_vec3_t at; f32 force; } event;

static struct {
    py_vm *vm;
    py_host host;
    bool on, begun, renewed;
    bool waits;                                     /* a story, for its first captain */
    bool picks;                                     /* its host picks ships, see pick_ships() */
    bool adds;                                      /* its host adds them one by one, see add_ships() */
    bool menu_asks;                                 /* see bc_script_mission_menu_asks() */
    char module[PATH_ROOM];                         /* Multiplayer.Episode.Mission6.Mission6 */
    char menus[PATH_ROOM + 8];

    handler handlers[MANY_HANDLERS];                /* said of a handler: it has failed */
    int handler_count;
    bool next_wanted;                               /* CallNextHandler was called */
    timer timers[MANY_TIMERS];
    py_val enemies, friends, neutrals;              /* the mission's own groups */
    int next_event;

    stream streams[RING], messages[RING];
    event events[RING];
    char texts[RING][NAME_ROOM * 2];
    i32 made;                                       /* counts all of these */
    i32 created[MANY_SHIPS];                        /* to be told to the script */
    int created_count;

    f32 began, ticked;
    bool put_off;                               /* the last tick did much and left the rest for this one */
    allowance asks[BC_MAX_PLAYERS], tells[BC_MAX_PLAYERS];
    u32 tick_steps;
    u32 came_steps;                                 /* what this tick's new ships took */
    bool full_said, refused_said, call_said, asks_said;
    bool told_init;                                 /* what became of the start message */
    int telling;
    u32 dice;
} g_m;

bool bc_script_mission_on(void) { return g_m.on; }
bool bc_script_mission_menu_asks(void) { return g_m.on && g_m.menu_asks; }

/* The ships nobody flies on each side, for a mission whose host picks them. */
static struct { int count; u16 species[BC_SCRIPT_PICKED]; bool asked; } g_picked[2];
/* On the original the list is used up by the first round, as its host picks anew in the menus. A
 * server has nobody there to pick, so each round gets them; 0 leaves the later ones without. */
enum { SHIPS_EACH_ROUND = 1 };

bool bc_script_mission_pick(int side, const char *names, char *why, size_t room)
{
    static const char *const USUAL[2] = { "Galaxy,Sovereign", "Warbird,BirdOfPrey" };
    const bool asked = names && names[0];
    if (!asked) names = USUAL[side];
    g_picked[side].count = 0;
    g_picked[side].asked = asked;
    while (*names) {
        const size_t len = strcspn(names, ",");
        int idx = 0;
        while (idx < g_registry.ship_count && (strlen(g_registry.ships[idx].name) != len ||
                                               strncmp(g_registry.ships[idx].name, names, len))) idx++;
        if (idx < g_registry.ship_count && g_picked[side].count < BC_SCRIPT_PICKED) {
            g_picked[side].species[g_picked[side].count++] = g_registry.ships[idx].species_id;
        } else if (asked) {
            if (idx < g_registry.ship_count) snprintf(why, room, "team%d_ships holds more than %d ships", side + 1, BC_SCRIPT_PICKED);
            else snprintf(why, room, "team%d_ships names %.*s, and the game's data has no such ship", side + 1, (int)(len < 60 ? len : 60), names);
            return false;
        }
        names += len + (names[len] == ',');
    }
    return true;
}

/* --- small helpers --- */

static const py_type THING, TEXT, STREAM, MESSAGE, EVENT,
                     PLAYER, PLAYERS, NETWORK, GAME, MISSION, TIMER;

FN(a_thing) { IDLE; return py_host_obj(vm, &THING, 0, 0); }
FN(no_answer) { IDLE; return py_none(); }
py_val bc_script_for_the_eye(py_vm *vm) { return py_host_obj(vm, &THING, 0, 0); }
FN(yes) { IDLE; return py_int(1); }
FN(no) { IDLE; return py_int(0); }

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

/* --- the ships it calls for --- */

/* A row for the ship that is in this slot now */
static bc_script_ship_t *new_ship(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_script_ship_t *s = cls ? bc_script_ship_in(slot) : NULL;
    if (s) s->state = LEAVING;                      /* it has another now */
    s = cls ? bc_script_ship_new() : NULL;
    if (!s) return NULL;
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

/* While the script is only tried out there is no game: a ship nobody has, in the middle. */
static bc_script_ship_t *tried_ship(const bc_ship_class_t *cls, const char *name)
{
    bc_script_ship_t *s = bc_script_ship_new();
    if (!s) return NULL;
    s->id = (i32)(s - g_script_ships) + 1;
    s->slot = BC_BASE_SLOT;
    s->species = cls->species_id;
    s->radius = cls->radius;
    snprintf(s->name, sizeof(s->name), "%s", name);
    return s;
}

/* The case of a script's name is nothing to the game. */
static bool same_script(const char *a, const char *b)
{
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

/* loadspacehelper.PreloadShip(script, count), in a campaign mission: said at its start, before
 * the ship is wanted. The campaign has ships of its own that multiplayer data does not. */
py_val bc_script_preload_ship(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self;
    const char *kind = text(arg, n, 0);
    int idx = 0;
    while (idx < g_registry.ship_count && !same_script(g_registry.ships[idx].name, kind)) idx++;
    static char said[256];                          /* the ships already named, once each */
    char tag[64];
    snprintf(tag, sizeof(tag), "|%.60s|", kind);
    if (kind[0] && idx == g_registry.ship_count && !strstr(said, tag)) {
        const size_t had = strlen(said);
        if (had + strlen(tag) < sizeof(said)) snprintf(said + had, sizeof(said) - had, "%s", tag);
        LOG_WARN("script", "The ship data has no %.60s, which this mission wants: make it from your own game with "
                 "tools/mod_data.py, which does not yet make variants of another ship (docs/host/campaign.md)", kind);
    }
    return py_none();
}
/* loadspacehelper.CreateShip(script, set, name, place, ...) */
FN(create_ship)
{
    IDLE;
    const char *kind = text(arg, n, 0), *name = text(arg, n, 2);
    const int place = n > 1 ? bc_script_story_place_of(arg[1]) : -2;
    if (place == -1) return py_none();      /* a story's region the server has no place for */
    int idx = 0;
    while (idx < g_registry.ship_count && !same_script(g_registry.ships[idx].name, kind)) idx++;
    if (idx == g_registry.ship_count) return py_raise(vm, "ImportError", "No module named ships.%.60s", kind);
    if (!g_m.begun) return bc_script_a_ship(vm, tried_ship(&g_registry.ships[idx], name));
    /* A name is in a set once: the game makes no second one. No player's, who could stop a wave so. */
    const bc_script_ship_t *has = name[0] ? bc_script_ship_named(name) : NULL;
    if (has && has->player <= 0) return py_none();
    /* A story's station may be one the map already has: that one is the mission's then. */
    for (int i = 0; bc_script_story_on() && name[0] && i < g_world.ship_count && BC_BASE_SLOT + 1 + i < bc_ship_slots(); i++) {
        const int at = BC_BASE_SLOT + 1 + i;
        const bc_peer_t *p = &g_peers.peers[at];
        if (strcmp(g_world.ships[i].name, name) || g_world.ships[i].species != g_registry.ships[idx].species_id ||
            !p->has_ship || (int)p->ship.place != place || bc_script_ship_in(at)) continue;
        bc_script_ship_t *was = new_ship(at);
        return was ? bc_script_a_ship(vm, was) : py_none();
    }
    const int slot = bc_server_ships_call(g_registry.ships[idx].species_id, name);
    bc_script_ship_t *s = slot >= 0 ? new_ship(slot) : NULL;
    if (!s) return py_raise(vm, "RuntimeError", "there is no room for another ship");
    if (name[0]) snprintf(s->name, sizeof(s->name), "%s", name);
    if (place >= 0) g_peers.peers[slot].ship.place = (u8)place;     /* before anybody is told */
    bc_vec3_t pos, fwd, up;
    if (n > 3 && bc_script_story_place(bc_script_story_region_of(arg[1]), text(arg, n, 3), &pos, &fwd, &up)) {
        bc_server_ships_put(slot, pos);
        g_peers.peers[slot].ship.fwd = fwd;
        g_peers.peers[slot].ship.up = up;
    }
    return bc_script_a_ship(vm, s);
}

/* AI.Compound.StarbaseAttack.CreateAI(ship, group): it fires at that group's ships. The
 * orders a ship flies by are not carried out yet: it stays where the script puts it. */
FN(station_orders)
{
    IDLE;
    bc_script_ship_t *s = n > 1 ? bc_script_ship_of(vm, arg[0]) : NULL;
    if (!s) return n > 1 ? nothing() : py_raise(vm, "TypeError", "a ship and a group");
    s->station = bc_script_group_of(arg[1]) != NULL;
    s->targets = arg[1];
    return a_thing(vm, self, arg, n);
}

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
    const bc_script_ship_t *found = NULL;
    for (int i = 0; player && i < MANY_SHIPS; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        if (s->player == player && (s->state == HERE || (s->state == BURNING && !found))) found = s;
    }
    return bc_script_a_ship(vm, found);
}
void bc_script_mission_delete(bc_script_ship_t *s)
{
    /* An old wreck's seat may be another ship's by now. */
    if (g_m.begun && s->slot >= BC_BASE_SLOT && g_peers.peers[s->slot].ship.object_id == s->id)
        bc_server_ships_drop(s->slot);
    bc_script_orders_ship_goes(s->id);
    s->state = g_m.begun ? LEAVING : FREE;          /* and see after_a_call() */
}
FN(game_delete)
{
    IDLE;
    bc_script_ship_t *s = n ? bc_script_ship_of(vm, arg[0]) : NULL;
    if (!s) return n ? nothing() : py_raise(vm, "TypeError", "which ship");
    bc_script_mission_delete(s);
    return py_none();
}
FN(game_mission) { IDLE; return py_host_obj(vm, &MISSION, 0, 0); }
py_val bc_script_the_mission(py_vm *vm) { return py_host_obj(vm, &MISSION, 0, 0); }
static py_val game_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetShipFromPlayerID", game_ship }, { "DeleteObjectFromGame", game_delete }, { "AddPersistentModule", no_answer },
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
static bool add_handler(py_vm *vm, int type, const char *fn, bool own, i32 about_ship)
{
    /* A story's may wait for what never comes here: that is said, or stops it. */
    if (bc_script_story_on() && !bc_script_story_hears(bc_script_event_name(type))) {
        py_raise(vm, "NotImplementedError", "the server never raises %.40s", bc_script_event_name(type));
        return false;
    }
    for (int i = g_m.handler_count - 1; own && i >= 0; i--) {
        if (!g_m.handlers[i].own || g_m.handlers[i].type != type || g_m.handlers[i].about != about_ship) continue;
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
    h->about = about_ship;
    snprintf(h->fn, sizeof(h->fn), "%s", fn);
    return true;
}
FN(mission_enemies) { IDLE; return g_m.enemies; }
FN(mission_friends) { IDLE; return g_m.friends; }
FN(mission_neutrals) { IDLE; return g_m.neutrals; }
py_val bc_script_mission_side(const char *name)
{
    return bc_script_group_of(g_m.friends) && bc_script_in_group(g_m.friends, name) ? g_m.friends
         : bc_script_group_of(g_m.enemies) && bc_script_in_group(g_m.enemies, name) ? g_m.enemies : nothing();
}
FN(mission_script) { IDLE; return py_str(vm, g_m.module); }
FN(mission_handler) { IDLE; return add_handler(vm, whole(arg, n, 0), text(arg, n, 1), true, 0) ? py_none() : nothing(); }
FN(mission_next) { IDLE; g_m.next_wanted = true; return py_none(); }
/* A ship's own handler, of a campaign mission */
FN(ship_handler)
{
    const bc_script_ship_t *s = bc_script_ship_of(vm, self);
    if (!s) return py_none();
    return add_handler(vm, whole(arg, n, 0), text(arg, n, 1), true, s->id) ? py_none() : nothing();
}
/* Its place stays, with no type: a run through the handlers may be under way */
FN(ship_handler_off)
{
    const bc_script_ship_t *s = bc_script_ship_of(vm, self);
    for (int i = 0; s && i < g_m.handler_count; i++) {
        handler *h = &g_m.handlers[i];
        if (h->own && h->about == s->id && h->type == whole(arg, n, 0) && !strcmp(h->fn, text(arg, n, 1)))
            h->type = 0;
    }
    return py_none();
}
py_val bc_script_mission_ship_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "RemoveHandlerForInstance", ship_handler_off },
                                  { "AddPythonFuncHandlerForInstance", ship_handler } };
    if (!bc_script_story_on() && strcmp(name, LIST[0].name)) return nothing();   /* orders take off what none put on */
    return FIND(LIST);
}
static py_val mission_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "GetEnemyGroup", mission_enemies }, { "GetFriendlyGroup", mission_friends },
        { "GetNeutralGroup", mission_neutrals },
        { "GetScript", mission_script }, { "AddPythonFuncHandlerForInstance", mission_handler },
        { "GetCurrentMission", game_mission }, { "CallNextHandler", mission_next },
        { "GetPrecreatedShip", no_answer }, { "AddPersistentModule", no_answer },
    };
    const py_val story = bc_script_story_mission(vm, name);
    return story.kind ? story : FIND(LIST);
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
FN(event_ship) { WITH_EVENT; return e->dest ? bc_script_a_ship(vm, bc_script_ship_by_id(e->dest)) : py_none(); }
FN(event_by) { WITH_EVENT; return py_int(e->by); }
FN(event_player) { WITH_EVENT; return py_int(e->player); }
FN(event_damage) { WITH_EVENT; return py_float(e->damage); }
FN(event_hull) { WITH_EVENT; return py_int(e->hull); }
FN(event_type) { WITH_EVENT; return py_int(e->type); }
FN(event_message) { WITH_EVENT; return e->message >= 0 ? py_host_obj(vm, &MESSAGE, e->message, 0) : py_none(); }
/* Only a campaign mission asks these: the ship that fired, and the region it happened in */
FN(event_firer)
{
    WITH_EVENT;
    const bc_script_ship_t *s = e->from ? bc_script_ship_by_id(e->from) : NULL;
    return s ? bc_script_a_ship(vm, s) : py_none();
}
FN(event_region) { WITH_EVENT; return py_str(vm, bc_script_story_players_region()); }
FN(event_force) { WITH_EVENT; return py_float(e->force); }
FN(event_points) { IDLE; return py_int(1); }
FN(event_point) { WITH_EVENT; return bc_script_point(vm, e->at); }
static py_val event_attr(py_vm *vm, py_val self, const char *name)
{
    /* These are a collision's */
    static const entry MEETING[] = {
        { "GetSource", event_firer }, { "GetCollisionForce", event_force }, { "GetNumPoints", event_points },
        { "GetPoint", event_point },
    };
    static const entry LIST[] = {
        { "GetDestination", event_ship }, { "GetFiringPlayerID", event_by },
        { "GetPlayerID", event_player }, { "GetDamage", event_damage }, { "IsHullHit", event_hull },
        { "GetMessage", event_message }, { "GetEventType", event_type },
    };
    static const entry STORY[] = { { "GetFiringObject", event_firer }, { "GetCString", event_region },
                                   { "GetSource", event_firer } };
    const event *e = &g_m.events[py_host_id(self) % RING];
    py_val v = FIND(LIST);
    if (!v.kind && e->no == py_host_id(self) && e->type && e->type == bc_script_event_known("ET_OBJECT_COLLISION")) v = FIND(MEETING);
    return v.kind || !bc_script_story_on() ? v : FIND(STORY);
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
    if (!add_handler(vm, whole(arg, n, 0), text(arg, n, 1), true, 0)) return nothing();
    const f32 start = real(arg, n, 2), lasts = real(arg, n, 4);
    g_m.timers[i] = (timer){ .on = true, .id = ++g_m.made, .type = whole(arg, n, 0), .at = start,
                             .every = real(arg, n, 3), .until = lasts < 0.0f ? -1.0f : start + lasts };
    return py_host_obj(vm, &TIMER, g_m.timers[i].id, 0);
}
FN(delete_timer)
{
    IDLE;
    for (int i = 0; i < MANY_TIMERS; i++) {
        if (!g_m.timers[i].on || g_m.timers[i].id != whole(arg, n, 0)) continue;
        g_m.timers[i].on = false;
        return py_none();
    }
    bc_script_clock_stop(whole(arg, n, 0));
    return py_none();
}
FN(get_mission) { IDLE; return py_host_obj(vm, &MISSION, 0, 0); }
/* MissionLib.GetShip(name, set, any): without a place to look in it is the player's own, and a
 * host without a player finds nothing. AI Deathmatch counts on it: else each new ship gives all
 * of them new orders, from a list of enemies that is not filled yet. */
FN(get_ship)
{
    IDLE;
    const bool somewhere = (n > 1 && py_true(vm, arg[1])) || (n > 2 && py_true(vm, arg[2]));
    return somewhere ? bc_script_a_ship(vm, bc_script_ship_named(text(arg, n, 0))) : py_none();
}

/* --- App --- */

FN(same) { IDLE; return n ? arg[0] : py_none(); }
FN(is_null) { IDLE; return py_int(!n || arg[0].kind == PY_NONE); }
/* The game's: 15 bits, so a limit that does not divide them favours the low numbers, and one
 * below 0 is none at all. */
int bc_script_random(int below)
{
    g_m.dice = g_m.dice * 214013u + 2531011u;
    return below ? (int)((g_m.dice >> 16 & 0x7fffu) % (u32)below) : 0;
}
FN(random_number)
{
    IDLE;
    const i32 below = whole(arg, n, 0);         /* a fraction is cut off, as the game does */
    if (!below) return py_raise(vm, "ValueError", "a number other than 0");
    return py_int(bc_script_random(below));
}
FN(game_time) { IDLE; return py_float(g_game_time); }
FN(get_network) { IDLE; return py_host_obj(vm, &NETWORK, 0, 0); }
FN(get_game) { IDLE; return py_host_obj(vm, &GAME, 0, 0); }
FN(next_event) { IDLE; return py_int(MISSION_EVENTS + g_m.next_event++); }
FN(episode_event) { IDLE; return py_int(EPISODE_EVENTS + whole(arg, n, 0)); }
FN(add_broadcast) { IDLE; return add_handler(vm, whole(arg, n, 0), text(arg, n, 2), false, 0) ? py_none() : nothing(); }

/* What the game's text files say, where a script needs it. A name there stands for itself but
 * where something is filled in. The words are ours and no player reads them. */
FN(database_text)
{
    static const struct { const char *key, *says; } FILLED[] = {
        { "Team Killed By", "%s (%s) by %s (%s)" }, { "Team Was Killed", "%s (%s)" },
        { "Killed By", "%s by %s" }, { "Was Killed", "%s" }, { "Killed", "%s" }, { "Num Frags", "%s" },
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
FN(get_set) { IDLE; return !strcmp(text(arg, n, 0), g_world.name) ? bc_script_the_set(vm) : py_none(); }
FN(all_sets) { IDLE; const py_val set = bc_script_the_set(vm); return py_tuple(vm, &set, 1); }
FN(load_database) { IDLE; return py_host_obj(vm, &DATABASE, 0, 0); }

/* The game's managers, one thing with all their functions: their names do not meet. */
static py_val manager_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "IsHost", yes }, { "IsClient", no }, { "IsMultiplayer", yes }, { "GetNetwork", get_network },
        { "GetGameTime", game_time }, { "GetRealTime", game_time }, { "GetTestMenuState", no },
        { "SetFriendlyFireWarningPoints", no_answer },
        { "GetRandomNumber", random_number }, { "MakeEpisodeEventType", episode_event },
        { "AddBroadcastPythonFuncHandler", add_broadcast },
        { "Load", load_database }, { "Unload", no_answer },
        { "DeleteTimer", delete_timer }, { "GetSet", get_set }, { "GetAllSets", all_sets },
        { "GetIntValue", no },                      /* what the player of this game has set: nobody */
    };
    const py_val story = bc_script_story_manager(vm, name);
    if (story.kind) return story;
    const py_val v = FIND(LIST);
    return v.kind ? v : bc_script_events_manager(vm, name);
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

static py_val app_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "IsNull", is_null }, { "Mission_GetNextEventType", next_event }, { "Episode_GetNextEventType", next_event },
        { "TGMessage_Create", new_message }, { "TGBufferStream", new_stream },
        { "TGString", new_text },
        { "Game_GetCurrentGame", get_game },
        { "TopWindow_GetTopWindow", a_thing }, { "SortedRegionMenu_GetWarpButton", a_thing },
        { "Game_SetDifficultyMultipliers", no_answer },
        { "STTargetMenu_GetTargetMenu", no_answer }, { "SubtitleAction_CreateC", a_thing },
        { "Game_GetDifficulty", yes },              /* medium, as nobody can set it in this game */
        { "Game_GetCurrentPlayer", no_answer }, { "TGProfilingInfo", a_thing }, { "TGProfilingInfo_SetTimingData", a_thing },
        { "TGProfilingInfo_StartTiming", a_thing }, { "TGProfilingInfo_StopTiming", a_thing },
    };
    static const struct { const char *name; i32 value; } NUMBERS[] = {
        { "NULL_ID", 0 }, { "MAX_MESSAGE_TYPES", BC_MAX_MESSAGE_TYPES }, { "CT_SHIP", 1 },
        { "TGNETWORK_CONNECTED", 2 }, { "TGNETWORK_CONNECT_IN_PROGRESS", 3 },
        { "SPECIES_FEDERATION_START", 100 }, { "SPECIES_CARDASSIAN_START", 200 },       /* as the ships' data has them */
        { "CT_NEBULA", 122 }, { "CT_ASTEROID_FIELD", 123 }, { "CT_DEBRIS", 124 }, { "CT_PROXIMITY_CHECK", 125 },
    };
    static const char *const MANAGERS[] = {
        "g_kUtopiaModule", "g_kSystemWrapper", "g_kVarManager", "g_kEventManager",
        "g_kLocalizationManager", "g_kTimerManager", "g_kRealtimeTimerManager", "g_kSetManager",
        "g_kConfigMapping",
    };
    for (size_t i = 0; i < COUNT(NUMBERS); i++)
        if (!strcmp(NUMBERS[i].name, name)) return py_int(NUMBERS[i].value);
    for (size_t i = 0; i < COUNT(MANAGERS); i++)
        if (!strcmp(MANAGERS[i], name)) return py_host_obj(vm, &MANAGER, 0, 0);
    if (!strcmp(name, "g_kIconManager")) return py_host_obj(vm, &THING, 0, 0);      /* only for the eye */
    if (!strcmp(name, "TGNetwork")) return py_host_obj(vm, &NETWORK_NUMBERS, 0, 0);
    py_val its = bc_script_math(vm, name);
    if (!its.kind) its = bc_script_orders_app(vm, name);
    if (!its.kind) its = bc_script_helm_app(vm, name);
    if (!its.kind) its = bc_script_ship_app(vm, name);
    if (!its.kind) its = bc_script_parts_app(vm, name);
    if (!its.kind) its = bc_script_events_app(vm, name);
    if (!its.kind) its = bc_script_story_app(vm, name);
    if (its.kind) return its;
    /* A story's menus of regions, which its players' games have: nothing here warps. */
    if (bc_script_story_on() && (begins(name, "SortedRegionMenu") || begins(name, "STButton") ||
                                  begins(name, "TacticalControlWindow") || begins(name, "STMenu") ||
                                  begins(name, "STCharacterMenu")))
        return py_native_named(vm, "of the menus", a_thing, self);
    if (begins(name, "SPECIES_") || begins(name, "MWT_")) return py_int(0);  /* a picture's, a window's */
    if (finishes(name, "_Cast")) return py_native_named(vm, "a cast", same, self);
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
static py_val bridge_attr(py_vm *vm, py_val self, const char *name)
{
    const py_val story = bc_script_story_bridge(vm, name);
    return story.kind ? story : windows_attr(vm, self, name);
}
static const py_type BRIDGE_UTILS = { "module", bridge_attr };
/* where a script goes on to use what it was given: a menu it builds for an officer */
static py_val menus_attr(py_vm *vm, py_val self, const char *name)
{
    (void)self;
    return name[0] == '_' ? nothing() : py_native_named(vm, "of the menus", a_thing, py_none());
}
static const py_type OFFICER_MENUS = { "module", menus_attr };
static py_val mission_lib_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "CreateTimer", create_timer }, { "GetMission", get_mission }, { "TextBanner", no_answer },
        { "GetEnemyGroup", mission_enemies }, { "GetFriendlyGroup", mission_friends },
        { "GetNeutralGroup", mission_neutrals }, { "GetShip", get_ship }, { "GetPlayer", no_answer },
        { "SetupFriendlyFireNoGameOver", no_answer }, { "ShutdownFriendlyFireNoGameOver", no_answer },
    };
    const py_val story = bc_script_story_mission_lib(vm, name);
    return story.kind ? story : FIND(LIST);
}
static const py_type MISSION_LIB = { "module", mission_lib_attr };
static py_val helper_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "CreateShip", create_ship } };
    const py_val story = bc_script_story_helper(vm, name);
    return story.kind ? story : FIND(LIST);
}
static const py_type HELPER = { "module", helper_attr };
static py_val station_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = { { "CreateAI", station_orders } };
    return FIND(LIST);
}
static const py_type STATION = { "module", station_attr };
/* A mod's host without a player takes its settings from this module: here they are the server's. */
static py_val settings_attr(py_vm *vm, py_val self, const char *name)
{
    const struct { const char *name; i32 value; } LIST[] = {
        { "PlayerLimit", g_max_players }, { "System", g_system_index }, { "UseScoreLimit", g_use_score_limit },
        { "FragLimit", g_frag_limit > 0 ? g_frag_limit : -1 }, { "TimeLimit", g_time_limit > 0 ? g_time_limit : -1 },
    };
    (void)vm; (void)self;
    for (size_t i = 0; i < COUNT(LIST); i++) if (!strcmp(LIST[i].name, name)) return py_int(LIST[i].value);
    return nothing();
}
static const py_type SETTINGS = { "module", settings_attr };

/* A module and those it is in; a package that is the mod's own is read. */
static const struct { const char *name; const py_type *type; } MODULES[] = {
    { "App", &APP }, { "MissionLib", &MISSION_LIB }, { "loadspacehelper", &HELPER },
    { "bcdebug", &WINDOWS }, { "DynamicMusic", &WINDOWS },
    { "LoadBridge", &WINDOWS }, { "UIHelpers", &WINDOWS },
    { "Bridge", &WINDOWS }, { "Bridge.BridgeUtils", &BRIDGE_UTILS },
    /* a campaign mission's officers: what they do and their menus are for the eye */
    { "Bridge.Characters", &WINDOWS }, { "Bridge.Characters.CommonAnimations", &WINDOWS },
    { "Bridge.HelmMenuHandlers", &WINDOWS }, { "Bridge.ScienceMenuHandlers", &WINDOWS },
    { "Bridge.EngineerMenuHandlers", &WINDOWS }, { "Bridge.TacticalMenuHandlers", &WINDOWS },
    { "Bridge.XOMenuHandlers", &WINDOWS }, { "Bridge.BridgeMenus", &OFFICER_MENUS },
    { "Bridge.ScienceCharacterHandlers", &WINDOWS },
    { "Bridge.EngineerCharacterHandlers", &WINDOWS }, { "Bridge.TacticalCharacterHandlers", &WINDOWS },
    { "Bridge.XOCharacterHandlers", &WINDOWS }, { "Bridge.HelmCharacterHandlers", &WINDOWS },
    { "Bridge.Characters.Data", &WINDOWS },
    { "Fixes20030217", &WINDOWS },                  /* a mod's view of the bridge */
    { "struct", &WINDOWS },                         /* for a sum over files, in menus only */
    { "MainMenu", &WINDOWS }, { "MainMenu.mainmenu", &WINDOWS },
    { "Tactical", &WINDOWS }, { "Tactical.Interface", &WINDOWS },
    { "Tactical.Interface.ShieldPercentages", &WINDOWS }, { "Tactical.Interface.ShipDisplay", &WINDOWS },
    { "Tactical.Interface.TacticalControlWindow", &WINDOWS },
    { "AI.Compound.StarbaseAttack", &STATION },     /* the server's own gunnery */
    { "DedicatedServer", &SETTINGS },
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
    if (!ok && g_m.begun) bc_script_story_failed(py_error(g_m.vm));      /* a story only */
    if (!ok && !*said) {
        LOG_WARN("script", "The mission's %s failed (said once): %s", path, py_error(g_m.vm));
        *said = true;
    }
    return ok;
}

static bool handle(handler *h, event e)
{
    const bc_script_ship_t *s = h->about ? bc_script_ship_by_id(h->about) : NULL;
    const py_val arg[2] = { s ? bc_script_a_ship(g_m.vm, s) : py_host_obj(g_m.vm, &MISSION, 0, 0),
                            an_event(g_m.vm, e) };
    return call(h->fn, arg, 2, &h->said);
}
static bool fire(event e)
{
    const int count = g_m.handler_count;            /* one that is added now waits its turn */
    bool good = true;
    g_m.next_wanted = true;
    for (int i = count - 1; i >= 0 && g_m.next_wanted; i--) {
        if (!g_m.handlers[i].own || g_m.handlers[i].type != e.type) continue;
        if (g_m.handlers[i].about && g_m.handlers[i].about != e.dest) continue;
        g_m.next_wanted = false;
        good = handle(&g_m.handlers[i], e) && good;
    }
    for (int i = 0; i < count; i++)
        if (!g_m.handlers[i].own && g_m.handlers[i].type == e.type) good = handle(&g_m.handlers[i], e) && good;
    return good;
}
static void happens(const char *kind, event e)
{
    e.type = bc_script_event_known(kind);
    if (e.type) fire(e);
}
static event about(i32 ship_id) { return (event){ .dest = ship_id, .message = -1 }; }
void bc_script_mission_news(const char *kind, i32 ship_id)
{
    event e = about(ship_id);
    e.from = ship_id;                   /* a warp's end names the ship as its source */
    if (g_m.vm && g_m.begun) happens(kind, e);
}

/* It is out of the game: whoever waits for that hears of it while its row is still there. */
static void lets_go(bc_script_ship_t *s)
{
    const i32 id = s->id;
    bc_script_ship_goes(s);
    bc_script_events_deliver();
    bc_script_orders_ship_goes(id);
    if (s->id == id) s->state = FREE;               /* or it is another's now */
}

/* Whether a player may start the script once more now, out of one of the two allowances. */
static bool within(allowance *all, int slot, f32 most, f32 a_second)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return true;       /* one of the server's */
    allowance *a = &all[slot];
    a->used = fmaxf(0.0f, a->used - fmaxf(0.0f, g_game_time - a->at) * a_second);
    a->at = g_game_time;
    if (a->used + 1.0f <= most) {
        a->used += 1.0f;
        return true;
    }
    if (!g_m.asks_said) LOG_WARN("script", "slot=%d: sends more than a player can mean, and the "
                                 "mission's script does not hear all of it (said once)", slot);
    g_m.asks_said = true;
    return false;
}
static bool may_ask(int slot) { return within(g_m.asks, slot, ASKS, ASKS_A_SECOND); }

/* A ship's making is an event that waits until the call that made it is over, and nobody
 * hears of the ship before it has its place. A player's waits, too, until that player may
 * start the script again; what happens to the ship meanwhile is told all the same. */
static void let_go_who_leaves(void)
{
    for (int i = 0; i < MANY_SHIPS; i++) if (g_script_ships[i].state == LEAVING) lets_go(&g_script_ships[i]);
}
static void after_a_call(void)
{
    int kept = 0;
    bc_script_parts_settle();
    let_go_who_leaves();
    for (int i = 0; i < g_m.created_count; i++) {
        const i32 id = g_m.created[i];
        const bc_script_ship_t *s = bc_script_ship_by_id(id);
        if (!s) continue;                           /* gone again */
        /* What a new ship takes is no part of the time for hits. The rest wait for the next tick. */
        if (g_m.came_steps > CALL_STEPS || (s->player > 0 && !may_ask(s->slot))) {
            g_m.created[kept++] = id;
            continue;
        }
        bc_script_ship_came(s);
        bc_script_natives_ship_came(s);
        const u32 before = g_m.tick_steps;
        if (g_m.begun) py_budget(g_m.vm, CLOCK_STEPS);
        happens("ET_OBJECT_CREATED_NOTIFY", about(id));
        if (g_m.begun) {
            py_budget(g_m.vm, CALL_STEPS);
            g_m.came_steps += g_m.tick_steps - before;
            g_m.tick_steps = before;
        }
    }
    g_m.created_count = kept;
    bc_script_events_deliver();
    bc_script_orders_settle();
    let_go_who_leaves();
    g_m.tick_steps += bc_script_events_steps();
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
                                           "RebuildShipSelectWindow", "UpdateStartButton",
                                           "RebuildEnemyMenu", "RebuildFriendlyMenu", "LoadQBautostart",
                                           "StartMission" };      /* the server does that itself */

static void held(py_vm *vm)
{
    py_hold(vm, g_m.enemies);
    py_hold(vm, g_m.friends);
    py_hold(vm, g_m.neutrals);
    bc_script_ships_hold(vm);
    bc_script_events_hold(vm);
    bc_script_orders_hold(vm);
    bc_script_story_hold(vm);
}
static void gone(py_val v)
{
    bc_script_events_gone(v);
    bc_script_orders_gone(v);
}

/* The scripts of a ship's orders name one another in texts, so what they need is looked for
 * there, while files are still read. And a ship's own file names the one it attacks with. */
static void load_orders(void)
{
    static const char *const FOLDERS[] = { "AI.Compound", "AI.PlainAI", "Conditions" };
    for (int i = 0; i < g_registry.ship_count; i++) {
        char name[NAME_ROOM];
        if (!g_registry.ships[i].attack_script[0]) continue;
        snprintf(name, sizeof(name), "AI.Compound.%s", g_registry.ships[i].attack_script);
        (void)py_import(g_m.vm, name, NULL);        /* one that isn't there is missed when a ship wants it */
    }
    py_import_named(g_m.vm, FOLDERS, COUNT(FOLDERS));
}

/* The mod's own list of its ships, filled as its loadspacehelper does. A game without one has
 * nothing there but the name, which does nothing. */
static void load_ship_list(void)
{
    py_val list, fill, result;
    if (!py_import(g_m.vm, "Foundation", &list)) {
        if (!strstr(py_error(g_m.vm), "No module named Foundation"))
            LOG_WARN("script", "The mod's list of ships does not run here, so what it adds is missing: %s", py_error(g_m.vm));
        list = py_module(g_m.vm, "Foundation", &WINDOWS);
        py_keep(g_m.vm, "Foundation", list);
        return;
    }
    if (!py_import(g_m.vm, "StaticDefs", NULL) || !py_get(g_m.vm, list, "LoadExtraShips", &fill) ||
        !py_call(g_m.vm, fill, NULL, 0, &result))
        LOG_WARN("script", "The list of the mod's ships is not complete: %s", py_error(g_m.vm));
}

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
    bc_script_ships_clear(false);
    g_m.telling = -1;
    g_m.made = RING * 4;                            /* no number is one of an empty place */
    g_m.vm = py_new(&g_m.host);
    if (!g_m.vm || !bc_script_events_start(g_m.vm) || !bc_script_orders_start(g_m.vm)) {
        snprintf(why, room, "there is no memory for the scripts");
        return false;
    }
    bc_script_parts_clear();
    bc_script_helm_clear();
    bc_script_guns_clear();
    py_watch(g_m.vm, held, gone);
    bc_script_story_start(g_m.vm, g_m.module);
    g_m.enemies = bc_script_group(g_m.vm);
    g_m.friends = bc_script_group(g_m.vm);
    g_m.neutrals = bc_script_group(g_m.vm);
    bool good = our_modules();
    /* A story mission has no menus and none of the multiplayer's scripts beside it. */
    if (bc_script_story_on()) {
        /* Its menus of regions are the players' to have; nothing here warps. */
        bc_script_story_left_out(STORY_WARP);
        if (good && py_import(g_m.vm, g_m.module, &m)) {
            if (first) load_orders();
            return true;
        }
        snprintf(why, room, "The script %s does not run here: %.300s", g_m.module, py_error(g_m.vm));
        return false;
    }
    if (good) load_ship_list();
    good = good && py_import(g_m.vm, g_m.module, &m) && py_import(g_m.vm, g_m.menus, &m);
    py_val asks;
    g_m.menu_asks = good && py_get(g_m.vm, m, "myObjectDestroyedHandler", &asks);
    for (size_t i = 0; good && i < COUNT(NEEDED); i++) good = py_import(g_m.vm, NEEDED[i], &m);
    if (!good) {
        snprintf(why, room, "The script %s does not run here: %.300s", g_m.module, py_error(g_m.vm));
        return false;
    }
    if (first) load_orders();                       /* later no file is read any more */
    for (size_t i = 0; i < COUNT(FOR_THE_EYE); i++)
        set_in(g_m.menus, FOR_THE_EYE[i], py_native_named(g_m.vm, FOR_THE_EYE[i], no_answer, py_none()));
    const char *mission = strrchr(g_m.module, '.');
    snprintf(build, sizeof(build), "Build%.60sMenus", mission ? mission + 1 : g_m.module);
    set_in(g_m.menus, build, py_native_named(g_m.vm, "of the menus", no_answer, py_none()));
    set_in("Multiplayer.MissionShared", "g_pStartingSet", bc_script_the_set(g_m.vm));
    if (g_frag_limit > 0) set_in(g_m.menus, "g_iFragLimit", py_int(g_frag_limit));
    set_in("Multiplayer.MissionMenusShared", "g_iFragLimit", py_int(g_frag_limit > 0 ? g_frag_limit : -1));
    set_in("Multiplayer.MissionMenusShared", "g_SpecMode", py_int(0));      /* nobody just watches */
    return true;
}

/* What the host picks in the menus before a game: its maps (one here), and the computer's ships
 * on each side by their species, for a mission that has them. */
static void pick_map(int system)
{
    const py_val one = py_int(system);
    set_in(g_m.menus, "g_iSystem", py_list(g_m.vm, &one, 1));
    set_in(g_m.menus, "lastSystem", one);
}
static void pick_ships(void)
{
    static const char *const SIDES[2] = { "groupTeam1", "groupTeam2" };
    for (int side = 0; side < 2; side++) {
        py_val pair[2 * BC_SCRIPT_PICKED];
        for (int i = 0; i < g_picked[side].count; i++) {
            pair[2 * i] = py_int(i);
            pair[2 * i + 1] = py_int(g_picked[side].species[i]);
        }
        set_in(g_m.menus, SIDES[side], py_pairs(g_m.vm, pair, g_picked[side].count));
    }
}

/* A host who adds the computer's ships during the game chooses one and presses the button of a
 * side. The server does so for each that its owner named, and adds none of its own accord, like
 * the mod's own host without a player. */
static bool add_ships(void)
{
    bool good = true, said = false;
    for (int side = 0; side < 2; side++) {
        char path[PATH_ROOM + 32];
        snprintf(path, sizeof(path), "%.*s.AddToTeam%d", PATH_ROOM, g_m.module, side + 1);
        for (int i = 0; good && g_picked[side].asked && i < g_picked[side].count; i++) {
            set_in(g_m.module, "g_iSpecies", py_int(g_picked[side].species[i]));
            good = call(path, NULL, 0, &said);
        }
    }
    return good;
}

/* As the host's StartMission does once its menus are through: the mission is told of, and
 * then it makes its starbase, which starts everything else, or the ships that were picked. */
static bool initialize(void)
{
    char path[PATH_ROOM + 32];
    const py_val mission = py_host_obj(g_m.vm, &MISSION, 0, 0);
    bool said = false;
    py_val m, fn;
    if (bc_script_story_on() && py_import(g_m.vm, g_m.module, &m) && py_get(g_m.vm, m, "PreLoadAssets", &fn)) {
        snprintf(path, sizeof(path), "%.*s.PreLoadAssets", PATH_ROOM, g_m.module);
        if (!call(path, &mission, 1, &said)) return false;
    }
    snprintf(path, sizeof(path), "%.*s.Initialize", PATH_ROOM, g_m.module);
    return call(path, &mission, 1, &said);
}
static bool make_ships(void)
{
    char path[PATH_ROOM + 32];
    bool said = false;
    if (bc_script_story_on()) return true;          /* its Initialize makes them */
    py_val m, fn;
    const bool starbase = py_import(g_m.vm, g_m.module, &m) && py_get(g_m.vm, m, "CreateStarbase", &fn);
    if (!starbase && !py_get(g_m.vm, m, "CreateShips", &fn)) {
        g_m.adds = py_get(g_m.vm, m, "AddToTeam1", &fn) && py_get(g_m.vm, m, "AddToTeam2", &fn);
        return !g_m.adds || add_ships();
    }
    g_m.picks = !starbase;
    if (g_m.picks) pick_ships();
    snprintf(path, sizeof(path), "%.*s.%s", PATH_ROOM, g_m.module, starbase ? "CreateStarbase" : "CreateShips");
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
    g_m.host.stands = bc_script_story_stands;
    g_m.dice = bc_ms_now();
    if (!load(true, why, room)) return false;
    /* A story is not tried out: it expects its first captain to be there. */
    if (!bc_script_story_on() &&
        (!initialize() || !make_ships() || !ring_timers(true))) {  /* for its files: nothing comes of it yet */
        snprintf(why, room, "The script %s does not run here: %.300s", g_m.module, py_error(g_m.vm));
        return false;
    }
    if (!g_m.picks && !g_m.adds && (g_picked[0].asked || g_picked[1].asked))
        LOG_WARN("script", "team1_ships and team2_ships are not used: %s makes its own ships", g_m.module);
    g_m.on = true;
    LOG_INFO("init", "The rules of this mission are run from the script %s", g_m.module);
    return true;
}

void bc_script_mission_stop(void)
{
    bc_script_story_stop();
    bc_script_orders_stop();
    bc_script_events_stop();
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
    bc_script_ships_clear(true);
    g_m.began = g_game_time;
    g_m.waits = bc_script_story_on();               /* for the first captain's ship */
    if (!g_m.waits) initialize();
    py_settle(g_m.vm);
}

bool bc_script_mission_is_story(void) { return bc_script_mission_on() && bc_script_story_on(); }

void bc_script_mission_try(void) { bc_story_try = true; }

/* A story that began, and nobody is left to play it. */
bool bc_script_mission_deserted(void)
{
    if (!bc_script_mission_is_story() || !g_m.begun || g_m.waits) return false;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != BC_BASE_SLOT && g_peers.peers[i].state >= PEER_IN_GAME) return false;
    return true;
}

/* Any on either side: without one there is nothing that could be lost. */
bool bc_script_mission_has_picked(void)
{
    if (g_m.adds) return g_m.begun && (g_picked[0].asked || g_picked[1].asked);
    return g_m.begun && g_m.picks && (g_picked[0].count || g_picked[1].count);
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
    make_ships();
    if (!SHIPS_EACH_ROUND) memset(g_picked, 0, sizeof(g_picked));
    py_budget(g_m.vm, CALL_STEPS);
    after_a_call();
}

/* Its explosion goes on: the blast it ends in comes before the script hears that it is gone. */
static bool burns_still(const bc_script_ship_t *s)
{
    const bc_peer_t *p = &g_peers.peers[s->slot];
    return p->state == PEER_IN_GAME && !p->has_ship && p->ship.object_id == s->id &&
           p->ship.dying_time > 0.0f;
}

void bc_script_mission_tick(void)
{
    if (!g_m.begun) return;
    g_m.tick_steps = g_m.came_steps = 0;
    u32 clocks = 0;
    py_tidy_later(g_m.vm, true);                /* once a tick is enough, and not in one that did much */
    if (!g_game_ended) {                            /* the round is over: nothing more comes */
        /* No player can hurry these, and they come once in a while: a budget of their own, that
         * takes nothing from what the hits of this tick have. */
        py_budget(g_m.vm, CLOCK_STEPS);
        ring_timers(false);
        bc_script_story_tick();
        g_m.tick_steps += bc_script_story_steps();
        py_budget(g_m.vm, CALL_STEPS);
        clocks = g_m.tick_steps;
        g_m.tick_steps = g_m.tick_steps > CLOCK_STEPS ? g_m.tick_steps - CLOCK_STEPS : 0;
    }
    const u32 before = g_m.tick_steps;
    /* One a tick, the one that has waited longest: much hangs on each. Not in one that has the
     * orders of the last to see to. */
    bc_script_ship_t *gone = NULL;
    for (int i = 0; i < MANY_SHIPS && !g_m.put_off; i++) {
        bc_script_ship_t *s = &g_script_ships[i];
        if (s->state == BURNING && s->burnt <= g_game_time && !burns_still(s) &&
            (!gone || s->burnt < gone->burnt))
            gone = s;
    }
    if (gone) {
        const i32 id = gone->id;
        happens("ET_OBJECT_DESTROYED", about(id));
        if (gone->state == BURNING && gone->id == id) lets_go(gone);        /* or it is another's now */
    }
    bc_script_parts_look(g_m.vm);
    bc_script_torpedoes_look(g_m.vm);
    bc_script_natives_look(g_m.vm);
    bc_script_guns_tick();
    bc_script_events_tick();
    after_a_call();
    /* A wave has come, say, or a ship is gone: the orders get the time of both next tick. Never
     * twice in a row, or a mission that always does much would leave its ships without any. */
    g_m.put_off = !g_m.put_off && (gone || clocks + g_m.came_steps + (g_m.tick_steps - before) > DEAR_STEPS);
    if (g_m.put_off) return;
    py_tidy_later(g_m.vm, false);
    /* Then the ships' orders, which have a time of their own; what they cause is told at once. */
    const f32 dt = g_m.ticked > 0.0f ? g_game_time - g_m.ticked : 0.0f;
    g_m.ticked = g_game_time;
    bc_script_orders_tick(dt, ORDERS_STEPS);
    bc_script_events_steps();                       /* the orders' own count has them */
    after_a_call();
}

bool bc_script_mission_flies(int slot, f32 dt)
{
    if (!g_m.begun) return false;
    /* nobody steers one in warp, and bc_world_step() brings it through */
    if (bc_script_story_on() && g_peers.peers[slot].ship.place == BC_PLACE_WARPING) return true;
    return bc_script_helm_step(slot, dt);
}

bool bc_script_mission_may_ask(int slot) { return !g_m.begun || may_ask(slot); }

bool bc_script_mission_tell(int slot, int system, int player_limit, int time_limit, i32 end_time)
{
    static const char SHARED[] = "Multiplayer.MissionMenusShared";
    if (!g_m.begun) return false;
    if (bc_script_story_on()) {             /* a campaign mission has no message of its own for it */
        u8 msg[32];
        int len = bc_mission_init_build(msg, sizeof(msg), system, player_limit, time_limit, end_time,
                                        g_frag_limit);
        if (len <= 0) return false;
        if (bc_mode()->spectators) msg[len++] = 0;
        return bc_queue_reliable(slot, msg, len);
    }
    set_in(SHARED, "g_iSystem", py_int(system));
    pick_map(system);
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
    bc_script_story_joined(bc_player_slot_of(&g_player_ids, player));
    happens("ET_NEW_PLAYER_IN_GAME", (event){ .player = player, .message = -1 });
    after_a_call();
}

/* What a player may ask of the script goes with the connection, not to the next one there. */
void bc_script_mission_seat_free(int slot)
{
    if (slot > 0 && slot < BC_MAX_PLAYERS) g_m.asks[slot] = g_m.tells[slot] = (allowance){ 0 };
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
    bc_script_mission_took_away(slot);              /* the one before it; most are gone already */
    if (!new_ship(slot)) LOG_WARN("script", "slot=%d: the mission's script cannot be told of this ship", slot);
    else if (g_m.waits && slot < BC_MAX_PLAYERS) {
        g_m.waits = false;
        LOG_INFO("script", "The story begins: %s has a ship", g_peers.peers[slot].name);
        py_budget(g_m.vm, BEGIN_STEPS);
        bc_script_story_starting(true);
        initialize();
        bc_script_story_starting(false);
        py_budget(g_m.vm, CALL_STEPS);
    }
    after_a_call();
}

static void hear(int slot, const u8 *payload, int len)
{
    if (len <= 0 || len > STREAM_ROOM) return;
    stream said = { .len = len };
    memcpy(said.data, payload, (size_t)len);
    const py_val m = a_stream(g_m.vm, g_m.messages, &MESSAGE, &said);
    happens("ET_NETWORK_MESSAGE_EVENT", (event){ .player = bc_player_id_of(&g_player_ids, slot),
                                                 .message = py_host_id(m) });
    after_a_call();
}

/* What a game with the mod says to its host in a mission with ships that were picked. */
enum { SAYS_SIDE = 66, SAYS_LOST = 97, SAYS_CONDITION = 194, SAYS_SCRIPT = 196, SAYS_ALERT = 210, SAYS_TRACTOR = 215, SAYS_TARGET = 216 };

bool bc_script_mission_said(int slot, const u8 *payload, int len)
{
    if (!g_m.begun || !g_m.picks || len < 1) return false;
    const u8 what = payload[0];
    /* The server knows these better. And who says a ship is lost is not the end of it: a host
     * without a player looks for that ship in vain, too. */
    if (what == SAYS_SIDE || what == SAYS_CONDITION || what == SAYS_LOST) return true;
    if (what != SAYS_SCRIPT && what != SAYS_ALERT && what != SAYS_TRACTOR && what != SAYS_TARGET) return false;
    const bc_script_ship_t *own = bc_script_ship_in(slot);
    if (len < 6 || !own || long_at(payload + 1) != own->id) return true;    /* each game tells of every ship it sees */
    if (what == SAYS_SCRIPT ? len > 5 + BC_SCRIPT_NAME || memchr(payload + 5, 0, (size_t)len - 5) != payload + len - 1 : len != 9)
        return true;
    if (what == SAYS_ALERT && (long_at(payload + 5) < 0 || long_at(payload + 5) > 2)) return true;
    if (has_time() && within(g_m.tells, slot, TELLS, TELLS_A_SECOND)) hear(slot, payload, len);
    return true;
}

void bc_script_mission_team(int slot, const u8 *payload, int len)
{
    if (!g_m.begun || len <= 0 || len > STREAM_ROOM || !has_time() || !may_ask(slot)) return;
    hear(slot, payload, len);
}

/* Whom the script holds for the one who did it: ships nobody flies have the number of their side. */
static i32 who_did_it(i32 by, const bc_script_ship_t *who) { return !by && who && who->player < 0 ? who->player : by; }

/* A hit is an event for the shields and one for the hull. */
void bc_script_mission_hurt(i32 by, int from, int slot, f32 shields, f32 hull)
{
    const bc_script_ship_t *s = g_m.begun ? bc_script_ship_in(slot) : NULL;
    if (!s) return;
    const bc_ship_class_t *cls;
    const bc_script_ship_t *who = from > 0 ? bc_script_ship_in(from) : NULL;
    if (who && bc_script_ship_state(s, &cls) && cls->hull_hp > 0.0f)
        bc_script_natives_hurt(s->id, who->id, (shields + hull) / cls->hull_hp);
    if (!has_time()) return;
    event e = about(s->id);
    e.by = who_did_it(by, who);
    e.from = who ? who->id : 0;
    e.damage = shields;
    if (shields > 0.0f) happens("ET_WEAPON_HIT", e);
    e.damage = hull;
    e.hull = true;
    if (hull > 0.0f) happens("ET_WEAPON_HIT", e);
}

void bc_script_mission_collided(int from, int to, f32 force, bc_vec3_t at)
{
    const bc_script_ship_t *who = g_m.begun ? bc_script_ship_in(from) : NULL, *whom = g_m.begun ? bc_script_ship_in(to) : NULL;
    if (!who || !whom || !bc_script_event_known("ET_OBJECT_COLLISION") || !has_time()) return;
    event e = about(whom->id);
    e.from = who->id;
    e.force = force;
    e.at = at;
    happens("ET_OBJECT_COLLISION", e);
}

void bc_script_mission_lost(i32 by, int from, int slot, f32 burns)
{
    bc_script_ship_t *s = g_m.begun ? bc_script_ship_in(slot) : NULL;
    if (!s) return;
    s->state = BURNING;
    s->burnt = g_game_time + burns;
    event e = about(s->id);
    e.by = who_did_it(by, from > 0 ? bc_script_ship_in(from) : NULL);
    happens("ET_OBJECT_EXPLODING", e);
    after_a_call();
}

void bc_script_mission_took_away(int slot)
{
    bc_script_ship_t *s = g_m.begun ? bc_script_ship_in(slot) : NULL;
    if (s) lets_go(s);
}

bool bc_script_mission_station(int slot)
{
    const bc_script_ship_t *s = g_m.begun ? bc_script_ship_in(slot) : NULL;
    return s && s->station;
}

int bc_script_mission_enemies(i32 id, i32 *out, int room)
{
    const bc_script_ship_t *own = g_m.begun ? bc_script_ship_by_id(id) : NULL;
    int count = 0;
    for (int i = 0; own && own->station && i < MANY_SHIPS && count < room; i++) {
        const bc_script_ship_t *s = &g_script_ships[i];
        if (s->state == HERE && s->id != id && bc_script_in_group(own->targets, s->name)) out[count++] = s->id;
    }
    return count;
}
