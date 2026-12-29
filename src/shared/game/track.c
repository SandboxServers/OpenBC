#include "openbc/track.h"
#include "openbc/writer.h"

#include <stdarg.h>
#include <stdio.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <time.h>
#endif

static FILE *g_track_file = NULL;

#define TRACK_QUEUE  (1u << 23)
#define STOP_WAIT_MS 5000u
static bc_writer_t  *g_writer = NULL;
static unsigned long g_dropped = 0;

/* The row being put together. */
static char   g_row[32768];
static size_t g_at;

static void add(const char *fmt, ...)
{
    size_t room = sizeof(g_row) - 1 - g_at;     /* the last byte is for the newline */
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(g_row + g_at, room, fmt, args);
    va_end(args);
    if (n > 0) g_at += (size_t)n < room ? (size_t)n : room - 1;
}

unsigned long bc_track_dropped(void)
{
    return g_dropped + (g_writer ? bc_writer_dropped(g_writer) : 0);
}

bool bc_track_threaded(bool on)
{
    if (on) {
        if (!g_writer && g_track_file) g_writer = bc_writer_file(g_track_file, TRACK_QUEUE);
        return g_writer || !g_track_file;
    }
    if (!g_writer) return true;
    g_dropped = bc_track_dropped();
    if (!bc_writer_stop(g_writer, STOP_WAIT_MS))
        g_track_file = NULL;            /* still in its writer's hands */
    g_writer = NULL;
    return true;
}

u64 bc_wall_ms(void)
{
#ifdef _WIN32
    /* 100 ns units since 1601 */
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    u64 t = ((u64)ft.dwHighDateTime << 32) | (u64)ft.dwLowDateTime;
    return t / 10000u - 11644473600000ULL;
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (u64)ts.tv_sec * 1000u + (u64)ts.tv_nsec / 1000000u;
#endif
}

bool bc_track_open(const char *path)
{
    bc_track_close();
    g_track_file = fopen(path, "w");
    if (!g_track_file) return false;
    fprintf(g_track_file,
            "wall_ms\tsource\tkind\tship_id\tname\tclass\tx\ty\tz\tspeed\t"
            "hull\tshields\tsubsystems\tdetail\n");
    fflush(g_track_file);
    return true;
}

void bc_track_close(void)
{
    bc_track_threaded(false);
    if (!g_track_file) return;
    fclose(g_track_file);
    g_track_file = NULL;
}

bool bc_track_active(void)
{
    return g_track_file != NULL;
}

static void put_text(const char *s)
{
    if (!s || !*s) { add("-"); return; }
    /* Player names come off the network: keep them inside their column. */
    for (; *s; s++)
        add("%c", (unsigned char)*s < 0x20 ? ' ' : *s);
}

static void put_pct(f32 v)
{
    if (v < 0.0f) add("-");
    else add("%.1f", (double)v);
}

void bc_track_write(const bc_track_row_t *row)
{
    if (!g_track_file) return;
    g_at = 0;

    add("%llu\t", (unsigned long long)bc_wall_ms());
    put_text(row->source);
    add("\t");
    put_text(row->kind);
    add("\t0x%08X\t", (unsigned)row->ship_id);
    put_text(row->name);
    add("\t");
    put_text(row->cls ? row->cls->name : NULL);
    add("\t%.2f\t%.2f\t%.2f\t%.2f\t",
            (double)row->pos.x, (double)row->pos.y, (double)row->pos.z,
            (double)row->speed);
    put_pct(row->hull);
    add("\t");

    if (row->shields) {
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
            if (i) add(",");
            put_pct(row->shields[i]);
        }
    } else {
        add("-");
    }
    add("\t");

    if (row->systems && row->cls) {
        const bc_ss_list_t *list = &row->cls->ser_list;
        for (int e = 0; e < list->count; e++) {
            if (e) add("|");
            for (int c = 0; c <= list->entries[e].child_count; c++) {
                if (c) add(",");
                put_pct(row->systems[e][c]);
            }
        }
    } else {
        add("-");
    }
    add("\t");
    put_text(row->detail);
    g_row[g_at++] = '\n';
    if (g_writer) {
        bc_writer_put(g_writer, g_row, g_at);
    } else {
        fwrite(g_row, 1, g_at, g_track_file);
        fflush(g_track_file);
    }
}
