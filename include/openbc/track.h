#ifndef OPENBC_TRACK_H
#define OPENBC_TRACK_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

/* Ship tracking: one tab-separated line per ship every fraction of a second,
 * plus a line for each collision, spawn and death.
 *
 * The server writes what it holds; a bot writes what the messages it received
 * show. Files from the same moment, or from the same manoeuvre flown against
 * OpenBC and against a stock host, are compared with tools/compare_tracks.py.
 *
 * Health is in percent. In the subsystems column, top-level systems are
 * separated by '|' in serialization order and each lists itself, then its
 * children, separated by ','. '-' means not known. */

#define BC_TRACK_INTERVAL_MS 200
#define BC_TRACK_UNKNOWN     (-1.0f)
/* The detail of a "ship" row of a destroyed ship that is still burning. */
#define BC_TRACK_WRECK       "wreck"

typedef struct {
    const char *source;        /* "server", "bot:NAME" */
    const char *kind;          /* "ship", "hit", "spawn", "death" */
    i32         ship_id;
    const char *name;
    const bc_ship_class_t *cls;
    bc_vec3_t   pos;
    f32         speed;
    f32         hull;          /* percent, or BC_TRACK_UNKNOWN */
    const f32  *shields;       /* six facings in percent, or NULL */
    /* Percent of each system, [entry][0] itself and [entry][1..] children;
     * NULL when none of it is known. */
    const f32 (*systems)[1 + BC_SS_MAX_CHILDREN];
    const char *detail;        /* free text, or NULL */
} bc_track_row_t;

/* Start writing to path, replacing any earlier file. */
bool bc_track_open(const char *path);
void bc_track_close(void);
bool bc_track_active(void);
/* From here on (on) rows are queued for a thread of their own; off writes out what is
 * queued and goes back to writing each row at once. False if a thread was wanted for an
 * open track and cannot be had: rows are then written directly, and the caller says so. */
bool bc_track_threaded(bool on);
/* Rows dropped because that thread fell behind, since the program began. */
unsigned long bc_track_dropped(void);

/* No-op unless a file is open. */
void bc_track_write(const bc_track_row_t *row);

/* Milliseconds since 1970. Unlike bc_ms_now(), comparable between programs. */
u64 bc_wall_ms(void);

#endif /* OPENBC_TRACK_H */
