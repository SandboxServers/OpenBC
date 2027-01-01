#ifndef OPENBC_BOT_WORLD_VIEW_H
#define OPENBC_BOT_WORLD_VIEW_H

/* World view: the game as a client sees it, rebuilt from received messages
 * alone. The bots fly by it and the tests check the server with it.
 *
 * Decoding here is written from docs/wire-formats/ and deliberately does not
 * call the server's parsers or builders. If both sides shared code, a wrong
 * reading of the format would cancel out and the tests would still pass.
 *
 * In tests, feed it with
 * test_client_connect_observed(..., rc_on_message, &world). */

#include <math.h>
#include <string.h>
#include "openbc/types.h"
#include "openbc/world.h"

/* Header-only, so a file that uses only part of it must not warn. */
#ifdef __GNUC__
#  define RC_FN static __attribute__((unused))
#else
#  define RC_FN static
#endif

#define RC_MAX_SHIPS   24      /* 16 players and a starbase, with room */
#define RC_MAX_PLAYERS 128      /* the numbers go up to 126 before one is used again */
#define RC_MAX_ENTRIES 32      /* a stock ship has 13 at most, with 8 in one; mods have more */
#define RC_MAX_CHILDREN 64

#define RC_CLOAK_UNKNOWN (-1)

typedef struct {
    bool present;
    i32  id;
    u8   owner;
    u8   team;                    /* 0xFF when created by 0x02 (no team byte) */
    u8   species;
    char name[34];                /* player name from the spawn message */
    char region[BC_MAP_NAME];     /* where on the map: the spawn's, later 0x1F's */
    char bound[BC_MAP_NAME];      /* in warp: the region it goes to, */
    f32  arrives[3];              /* and where it comes out there */
    f32  pos[3];
    f32  base[3];                 /* last absolute position; 0x02 offsets from it */
    f32  max_x;                   /* furthest +X ever shown, to catch overshoot */
    f32  fwd[3];
    f32  up[3];
    f32  speed;
    int  cloak_bit;               /* 0x40: 0 = visible, 1 = cloaked */
    /* Subsystem health, by top-level system. [0] is the system itself, the
     * rest are its children in order. */
    bool entry_seen[RC_MAX_ENTRIES];
    u8   entry_cond[RC_MAX_ENTRIES][1 + RC_MAX_CHILDREN];
    u8   batteries[2];            /* main and backup, with the entry that has them */
    bool shields_seen;
    u8   shields[6];              /* front, rear, top, bottom, left, right */
    bool exploding;               /* death event seen; the wreck may linger */
    u32  burn_ms;                 /* for this long after that */
    i32  killer;                  /* player number the death event gave; 0 = none */
    int  health_updates;
    int  transform_updates;
    int  made;                    /* which creation this is, counted over all ships */
} rc_ship_t;

typedef struct {
    rc_ship_t ships[RC_MAX_SHIPS];
    /* How the ships of a mod tell their health, as rc_layout() has it for the stock
     * ships, which are used where this is not set. */
    const char *(*layout)(u8 species);
    u8        team_of[256];       /* by player number: team + 1, 0 = not told */
    bool      player[RC_MAX_PLAYERS];  /* indexed by wire peer id */
    int       malformed;               /* messages that did not decode */
    u8        bad_msg[64];             /* first one that did not, for the report */
    int       bad_len;
    int       undocumented_events;     /* 0x17 codes the spec page does not list */
    int       orphan_updates;          /* 0x1C for a ship not in this world */
    int       destroys;
    int       creations;
} rc_world_t;

/* --- Bounds-checked little-endian reader --- */

typedef struct {
    const u8 *p; int len; int pos; bool bad;
    u8 bits; int bit_next, bit_total;   /* current packed-boolean byte */
} rc_rd_t;

RC_FN u8 rc_u8(rc_rd_t *r)
{
    if (r->pos >= r->len) { r->bad = true; return 0; }
    return r->p[r->pos++];
}

RC_FN u16 rc_u16(rc_rd_t *r)
{
    u16 lo = rc_u8(r);
    return (u16)(lo | ((u16)rc_u8(r) << 8));
}

RC_FN u32 rc_u32(rc_rd_t *r)
{
    u32 lo = rc_u16(r);
    return lo | ((u32)rc_u16(r) << 16);
}

RC_FN f32 rc_f32(rc_rd_t *r)
{
    u32 raw = rc_u32(r);
    f32 v;
    memcpy(&v, &raw, sizeof(v));
    return v;
}

/* Packed boolean, [count:3][bits:5]. A byte serves count bits, whatever other
 * fields are read in between; the next bit after that starts a new byte. */
RC_FN int rc_bit(rc_rd_t *r)
{
    if (r->bit_next == r->bit_total) {
        r->bits = rc_u8(r);
        r->bit_total = r->bits >> 5;
        r->bit_next = 0;
        if (r->bit_total < 1 || r->bit_total > 5) {
            r->bad = true;
            r->bit_total = 0;
            return 0;
        }
    }
    return (r->bits >> r->bit_next++) & 1;
}

/* Compressed float: sign(1) scale(3) mantissa(12). Decade ranges from 0.001. */
RC_FN f32 rc_cf16(rc_rd_t *r)
{
    u16 raw = rc_u16(r);
    f32 lo = 0.0f, hi = 0.001f;
    for (int s = (raw >> 12) & 7; s > 0; s--) { lo = hi; hi *= 10.0f; }
    f32 v = lo + (hi - lo) * (f32)(raw & 0x0FFF) / 4095.0f;
    return (raw & 0x8000) ? -v : v;
}

/* Three bytes of 127ths, as they are: the game uses a vector that brings its
 * own length like this. */
RC_FN void rc_axes(rc_rd_t *r, f32 out[3])
{
    for (int i = 0; i < 3; i++) {
        int b = rc_u8(r);
        out[i] = (f32)(b > 127 ? b - 256 : b) / 127.0f;
    }
}

/* A direction without a length, stretched back to 1 as the game reads it. */
RC_FN void rc_dir(rc_rd_t *r, f32 out[3])
{
    rc_axes(r, out);
    f32 len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    for (int i = 0; len > 0.0f && i < 3; i++) out[i] /= len;
}

/* --- Ship layouts ---
 *
 * A stock client knows these from its own ship files. Copied from
 * docs/wire-formats/per-ship-subsystem-wire-format, not from the server's data.
 * One "<format><children>" pair per top-level system: B base, P powered,
 * R reactor, S shield generator. */
RC_FN const char *rc_layout(u8 species)
{
    switch (species) {
    case 1: return "B0S0P0R0P2P8P2P6P0P2B0";        /* Akira */
    case 2: return "B0S0P0R0P2P8P2P4P0B0P2";        /* Ambassador */
    case 3: return "B0R0S0P0P6P8P3P2P4B0P0";        /* Galaxy */
    case 4: return "B0S0P0R0P2P8P2P6P0P2B0";        /* Nebula */
    case 5: return "B0S0P0R0P2P6P0P8P4P2B0";        /* Sovereign */
    case 6: return "B0S0R0P2P1P1P2P0P0P0";          /* Bird of Prey */
    case 7: return "B0S0R0P1P2P3P2P2P0P0P0P2";      /* Vor'cha */
    case 8: return "B0S0R0P1P4P2P2P2P0P0P0B0P2";    /* Warbird */
    case 9: return "B0S0R0P1P2P2P2P0P0P2";          /* Marauder */
    case 10: return "B0S0R0P4P1P2P1P0P0";           /* Galor */
    case 11: return "B0S0R0P4P2P4P1P0P0P2";         /* Keldon */
    case 12: return "B0R0P3P0S0P0P2P3P7P1P2";       /* Cardassian Hybrid */
    case 13: return "B0R0P2P2P8P2P0S0P0P0";         /* Kessok Heavy */
    case 14: return "B0R0P1P0S0P0P2P2P8P0";         /* Kessok Light */
    case 15: return "B0P2R0P0S0P1P0P2P1";           /* Shuttle */
    case 16: return "B0P2P1P0P1P0S0R0";             /* Cardassian Freighter: from our ship data, not in the spec page */
    case 30: return "B0S0P0R0P8P0";                 /* Starbase: from recordings of the original */
    default: return NULL;
    }
}

/* --- World --- */

RC_FN rc_ship_t *rc_find_ship(rc_world_t *w, i32 id)
{
    for (int i = 0; i < RC_MAX_SHIPS; i++)
        if (w->ships[i].present && w->ships[i].id == id) return &w->ships[i];
    return NULL;
}

RC_FN int rc_ship_count(const rc_world_t *w)
{
    int n = 0;
    for (int i = 0; i < RC_MAX_SHIPS; i++) n += w->ships[i].present ? 1 : 0;
    return n;
}

RC_FN int rc_player_count(const rc_world_t *w)
{
    int n = 0;
    for (int i = 0; i < RC_MAX_PLAYERS; i++) n += w->player[i] ? 1 : 0;
    return n;
}

RC_FN void rc_create(rc_world_t *w, rc_rd_t *r, bool has_team)
{
    rc_ship_t s;
    memset(&s, 0, sizeof(s));
    s.present = true;
    s.cloak_bit = RC_CLOAK_UNKNOWN;
    s.owner = rc_u8(r);
    s.team = has_team ? rc_u8(r) : 0xFF;
    if (rc_u32(r) != 0x8008u) return;        /* not a ship */
    s.id = (i32)rc_u32(r);
    s.species = rc_u8(r);
    for (int i = 0; i < 3; i++) s.pos[i] = s.base[i] = rc_f32(r);
    s.max_x = s.pos[0];
    if (r->bad) return;

    /* The rest is wanted but a message cut short here still places the ship. */
    f32 q[4];
    for (int i = 0; i < 4; i++) q[i] = rc_f32(r);
    /* The velocity: a direction in three bytes, then its length. */
    for (int i = 0; i < 3; i++) (void)rc_u8(r);
    s.speed = rc_f32(r);
    if (!isfinite(s.speed)) s.speed = 0.0f;
    int name_len = rc_u8(r);
    for (int i = 0; i < name_len; i++) {
        char ch = (char)rc_u8(r);
        if (i < (int)sizeof(s.name) - 1) s.name[i] = ch;
    }
    if (r->bad) {
        r->bad = false;
    } else {
        int region_len = rc_u8(r);
        for (int i = 0; i < region_len && !r->bad; i++) {
            char ch = (char)rc_u8(r);
            if (i < (int)sizeof(s.region) - 1) s.region[i] = ch;
        }
        if (r->bad) {
            memset(s.region, 0, sizeof(s.region));
            r->bad = false;
        }
        /* Ship axes: forward +Y, up +Z */
        s.fwd[0] = 2.0f * (q[1] * q[2] - q[0] * q[3]);
        s.fwd[1] = 1.0f - 2.0f * (q[1] * q[1] + q[3] * q[3]);
        s.fwd[2] = 2.0f * (q[2] * q[3] + q[0] * q[1]);
        s.up[0] = 2.0f * (q[1] * q[3] + q[0] * q[2]);
        s.up[1] = 2.0f * (q[2] * q[3] - q[0] * q[1]);
        s.up[2] = 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]);
    }

    rc_ship_t *slot = rc_find_ship(w, s.id);  /* respawn replaces */
    for (int i = 0; !slot && i < RC_MAX_SHIPS; i++)
        if (!w->ships[i].present) slot = &w->ships[i];
    for (int i = 0; !slot && i < RC_MAX_SHIPS; i++)
        if (w->ships[i].exploding) slot = &w->ships[i];     /* no word comes when a wreck is gone */
    if (slot) {
        s.made = ++w->creations;
        s.transform_updates = slot->transform_updates + 1;  /* a new place, for who looks at the count */
        *slot = s;
    } else {
        r->bad = true;
    }
}

RC_FN void rc_state_update(rc_world_t *w, rc_rd_t *r)
{
    i32 id = (i32)rc_u32(r);
    (void)rc_f32(r);                         /* game time */
    u8 dirty = rc_u8(r);
    rc_ship_t *known = rc_find_ship(w, id);
    rc_ship_t s;

    if (!known) { w->orphan_updates++; return; }
    s = *known;   /* commit only what decodes */

    if (dirty & 0x01) {
        for (int i = 0; i < 3; i++) s.pos[i] = s.base[i] = rc_f32(r);
        if (rc_bit(r)) (void)rc_u16(r); /* integrity hash */
    }
    if (dirty & 0x02) {
        f32 dir[3];
        rc_axes(r, dir);
        f32 mag = rc_cf16(r);
        for (int i = 0; i < 3; i++) s.pos[i] = s.base[i] + dir[i] * mag;
    }
    if (dirty & 0x04) rc_dir(r, s.fwd);
    if (dirty & 0x08) rc_dir(r, s.up);
    if (dirty & 0x10) s.speed = rc_cf16(r);
    if (dirty & 0x03) {
        s.transform_updates++;
        if (s.pos[0] > s.max_x) s.max_x = s.pos[0];
    }
    if (dirty & 0x40) s.cloak_bit = rc_bit(r);      /* comes before the health */
    if (dirty & 0x20) {
        const char *layout = w->layout ? w->layout(s.species) : rc_layout(s.species);
        int entries = layout ? (int)strlen(layout) / 2 : 0;
        int e = rc_u8(r);
        if (entries > RC_MAX_ENTRIES || e >= entries || r->pos >= r->len) r->bad = true;
        for (int n = 0; !r->bad && r->pos < r->len; n++) {
            char format = layout[2 * e];
            int children = layout[2 * e + 1] - '0';
            if (children > RC_MAX_CHILDREN) { r->bad = true; break; }
            for (int c = 0; c <= children; c++) s.entry_cond[e][c] = rc_u8(r);
            if (format == 'R')
                for (int b = 0; b < 2; b++) s.batteries[b] = rc_u8(r);
            if ((format == 'P' || format == 'S') && rc_bit(r))
                (void)rc_u8(r);                                     /* power % */
            if (format == 'S') {
                for (int f = 0; f < 6; f++) s.shields[f] = rc_u8(r);
                s.shields_seen = true;
            }
            s.entry_seen[e] = true;
            e = (e + 1) % entries;
            if (n >= entries) r->bad = true;    /* more than one full cycle */
        }
        /* Bits nobody claimed mean the layout was misread. */
        if (r->bit_next != r->bit_total) r->bad = true;
        s.health_updates++;
    }
    if (dirty & 0x80) r->pos = r->len;       /* weapon pairs, not modelled */

    if (r->pos != r->len) r->bad = true;     /* leftover bytes = desync */
    if (!r->bad) *known = s;
}

/* 0x17 both adds and removes players; the event code says which. */
RC_FN void rc_player_event(rc_world_t *w, rc_rd_t *r)
{
    (void)rc_u32(r);                         /* event class */
    u32 code = rc_u32(r);
    (void)rc_u32(r);                         /* source */
    (void)rc_u32(r);                         /* target */
    u8 peer = rc_u8(r);
    if (peer >= RC_MAX_PLAYERS) r->bad = true;
    if (r->bad) return;
    if (code == 0x008000F1u) w->player[peer] = true;
    else if (code == 0x00060005u) {
        w->player[peer] = false;
        w->team_of[peer] = 0;                /* the number may be somebody else's next */
    }
    else w->undocumented_events++;
}

/* 0x06 carries many events; only a ship's death matters here. */
RC_FN void rc_object_event(rc_world_t *w, rc_rd_t *r)
{
    u32 factory = rc_u32(r);
    u32 code = rc_u32(r);
    (void)rc_u32(r);                         /* source */
    i32 dest = (i32)rc_u32(r);
    if (r->bad) { r->bad = false; return; }  /* some events are shorter */
    if (factory != 0x00008129u || code != 0x0080004Eu) return;
    rc_ship_t *s = rc_find_ship(w, dest);
    if (s) {
        s->exploding = true;
        s->killer = (i32)rc_u32(r);
        f32 burn = rc_f32(r);
        s->burn_ms = burn > 0.0f && burn < 60.0f ? (u32)(burn * 1000.0f) : 0;
        r->bad = false;
    }
}

/* A ship of a map with several places (Albirea, Poseidon): 0x10 says it has gone to warp,
 * [10][class][event][source][ship][length][script, "Systems.Albirea.Albirea1"][where it
 * comes out: 3f][warp time], and 0x1F where it came out,
 * [1f][ship][length][region, its end counted]. */
RC_FN void rc_warp(rc_world_t *w, rc_rd_t *r)
{
    for (int i = 0; i < 3; i++) (void)rc_u32(r);
    rc_ship_t *s = rc_find_ship(w, (i32)rc_u32(r));
    if (r->bad || !s) return;
    memcpy(s->region, "warp", sizeof("warp"));
    memset(s->bound, 0, sizeof(s->bound));
    size_t at = 0;
    for (int n = rc_u8(r); n > 0 && !r->bad; n--) {
        const char ch = (char)rc_u8(r);
        if (ch == '.') {
            at = 0;
            memset(s->bound, 0, sizeof(s->bound));
        } else if (at < sizeof(s->bound) - 1) s->bound[at++] = ch;
    }
    for (int i = 0; i < 3; i++) s->arrives[i] = rc_f32(r);
    if (r->bad) s->bound[0] = '\0';
    r->bad = false;
}

RC_FN void rc_arrival(rc_world_t *w, rc_rd_t *r)
{
    rc_ship_t *s = rc_find_ship(w, (i32)rc_u32(r));
    u32 n = rc_u32(r);
    char region[sizeof(((rc_ship_t *)0)->region)] = { 0 };
    for (u32 i = 0; i < n && !r->bad; i++) {
        char ch = (char)rc_u8(r);
        if (i < sizeof(region) - 1) region[i] = ch;
    }
    if (r->bad || !s) return;
    /* 0x1F tells no position, and from another place no updates come: where the warp
     * said it comes out is where it is, until one does. */
    if (strcmp(s->region, "warp") == 0 && s->bound[0] && strcmp(s->bound, region) == 0)
        for (int i = 0; i < 3; i++) s->pos[i] = s->base[i] = s->arrives[i];
    memcpy(s->region, region, sizeof(region));
}

/* Whether a ship is in another place than the one with this name, where the viewer is.
 * Without either name it is taken to be here. */
RC_FN bool rc_elsewhere(const rc_ship_t *s, const char *here)
{
    return here && here[0] && s->region[0] &&
           strncmp(s->region, here, sizeof(s->region) - 1) != 0;
}

RC_FN void rc_on_message(void *ctx, const u8 *payload, int len)
{
    rc_world_t *w = (rc_world_t *)ctx;
    rc_rd_t r = { payload, len, 0, false, 0, 0, 0 };

    switch (rc_u8(&r)) {
    case 0x02: rc_create(w, &r, false); break;
    case 0x03: rc_create(w, &r, true); break;
    case 0x06: rc_object_event(w, &r); break;
    case 0x10: rc_warp(w, &r); break;
    case 0x1F: rc_arrival(w, &r); break;
    case 0x14: {
        rc_ship_t *s = rc_find_ship(w, (i32)rc_u32(&r));
        if (!r.bad && s) s->present = false;
        w->destroys++;
        break;
    }
    case 0x17: rc_player_event(w, &r); break;
    case 0x1C: rc_state_update(w, &r); break;
    case 0x3F: case 0x41: {                  /* who is on which team */
        const bool late = payload[0] == 0x3F;
        u32 player = rc_u32(&r);
        if (late) { rc_u32(&r); rc_u32(&r); rc_u32(&r); }
        u8 team = rc_u8(&r);
        if (!r.bad && player < 256 && team < 2) w->team_of[player] = (u8)(team + 1);
        break;
    }
    default: break;
    }
    if (r.bad && w->malformed++ == 0) {
        w->bad_len = len;
        memcpy(w->bad_msg, payload,
               (size_t)(len < (int)sizeof(w->bad_msg) ? len : (int)sizeof(w->bad_msg)));
    }
}

#endif /* OPENBC_BOT_WORLD_VIEW_H */
