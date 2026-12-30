#ifndef OPENBC_TELEMETRY_H
#define OPENBC_TELEMETRY_H

#include "openbc/types.h"
#include "openbc/transport.h"

/*
 * Telemetry: everything the program does, told as events to a place the operator names.
 *
 * Off unless bc_tel_start() was called with a place. The thread that tells an event only
 * copies it into a ring of fixed size: it never waits for the network, a disk or a lock.
 * A second thread turns the ring into JSON lines and writes them to a file or posts them
 * to a ClickHouse. What does not fit in the ring is dropped, counted and reported.
 *
 * One thread tells events (the program's main thread); calls from others are ignored.
 * docs/telemetry/README.md says what is collected, events.md lists every event.
 */

typedef struct {
    const char *sink;       /* "file:<path>" or "http://<host>:<port>"; NULL or "" = off */
    const char *user;       /* for http, may be NULL */
    const char *password;   /* for http, may be NULL */
    const char *run;        /* which run this is; made up from the time if NULL */
    const char *machine;    /* NULL = empty */
    const char *scene;
    const char *build;
    const char *source;     /* which program: "server", "bot" */
    const char *key;        /* names and addresses are hashed with it; random if NULL */
    bool        personal;   /* names, addresses, message bytes and log text as they are */
    u32         ring_bytes; /* 0 = 8 MB */
    const char *tags;       /* "key=value,..." about this process: campaign, pair... */
} bc_tel_config_t;

typedef enum {
    BC_TEL_NUM,     /* a number */
    BC_TEL_STR,     /* a text of the program's own or of the game's data */
    BC_TEL_PERSON,  /* a name or address: hashed unless personal */
    BC_TEL_BYTES,   /* message bytes: as hex if personal, else only their hash */
    BC_TEL_OTHER,   /* the second player of a thing between two */
    BC_TEL_SHIP,    /* the number of the ship it is about, if not the slot's newest */
    BC_TEL_DATA,    /* a text out of the game's data: left out of a modded process */
} bc_tel_kind_t;

typedef struct {
    const char   *key;      /* must live as long as the program: a literal */
    bc_tel_kind_t kind;
    double        num;
    const void   *data;
    int           len;      /* of data; -1 = a zero-terminated text */
} bc_tel_field_t;

extern bool bc_tel_on;
/* Tagged mod=: a name out of the game's data must not be a field's key either. */
bool bc_tel_modded(void);

bool bc_tel_start(const bc_tel_config_t *config);
/* Sends what is left, giving up after limit_ms. */
void bc_tel_stop(u32 limit_ms);

/* Stamped on every event from here on. */
void bc_tel_at(u64 tick, f32 game_time);
/* The cause of what is told from here on: trace is what one packet or shot led to,
 * conn one connection. 0 = none. */
void bc_tel_cause(u64 trace, u32 conn);
void bc_tel_cause_get(u64 *trace, u32 *conn);
/* A number no other trace of this run has. */
u64 bc_tel_new_trace(void);

/* Ships and shots get numbers of their own, never used again in this process (object
 * numbers and projectile slots are). bc_tel_ship() says which ship a slot has now: rows
 * about that slot carry it. While a shot is set, what is told carries it. */
u32  bc_tel_next_ship(void);
u32  bc_tel_next_shot(void);
void bc_tel_ship(int slot, u32 ship);
void bc_tel_shot(u32 shot, int slot, u32 ship);     /* who fired it, as it then was */
u32  bc_tel_ship_of(int slot);

/* event must be a literal. slot is the player it is about, -1 for none. */
void bc_tel_emit(const char *event, int slot, const bc_tel_field_t *fields, int count);

/* One transport message, as it is on the line. */
void bc_tel_message(const char *event, int slot, const bc_transport_msg_t *m);

/* Events told and events lost since the start. */
u64 bc_tel_told(void);
u64 bc_tel_dropped(void);
/* Adds one "key=value" to a list of tags parted by commas. A "mod=" goes in front, so that
 * a full list does not lose it: without it a modded program would tell the mod's texts. */
void bc_tel_add_tag(char *tags, size_t size, const char *tag);
/* How many sending threads this program has started: none while telemetry is off. */
u32 bc_tel_senders(void);

#define TEL_N(k, v)       { (k), BC_TEL_NUM, (double)(v), NULL, 0 }
#define TEL_S(k, v)       { (k), BC_TEL_STR, 0.0, (v), -1 }
#define TEL_WHO(k, v)     { (k), BC_TEL_PERSON, 0.0, (v), -1 }
/* A text out of the game's data (a ship's, weapon's or system's name, a script's path): left
 * out when the process is tagged mod=, since a mod's data is its makers'. */
#define TEL_DATA(k, v)    { (k), BC_TEL_DATA, 0.0, (v), -1 }
#define TEL_BYTES(k, p, n) { (k), BC_TEL_BYTES, 0.0, (p), (n) }
#define TEL_OTHER(v)      { "other", BC_TEL_OTHER, (double)(v), NULL, 0 }
#define TEL_SHIP(v)       { "ship", BC_TEL_SHIP, (double)(v), NULL, 0 }

/* TEL("shot.hit", slot, TEL_OTHER(target), TEL_N("damage", d));
 * Costs one test of a flag when telemetry is off; the values are not even read. */
#define TEL(event, slot, ...) \
    do { \
        if (bc_tel_on) { \
            const bc_tel_field_t tel_f_[] = { __VA_ARGS__ }; \
            bc_tel_emit((event), (slot), tel_f_, \
                        (int)(sizeof(tel_f_) / sizeof(tel_f_[0]))); \
        } \
    } while (0)

#endif /* OPENBC_TELEMETRY_H */
