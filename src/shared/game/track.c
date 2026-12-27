#include "openbc/track.h"

#include <stdio.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <time.h>
#endif

static FILE *g_track_file = NULL;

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
    if (!s || !*s) { fputc('-', g_track_file); return; }
    /* Player names come off the network: keep them inside their column. */
    for (; *s; s++)
        fputc((unsigned char)*s < 0x20 ? ' ' : *s, g_track_file);
}

static void put_pct(f32 v)
{
    if (v < 0.0f) fputc('-', g_track_file);
    else fprintf(g_track_file, "%.1f", (double)v);
}

void bc_track_write(const bc_track_row_t *row)
{
    if (!g_track_file) return;

    fprintf(g_track_file, "%llu\t", (unsigned long long)bc_wall_ms());
    put_text(row->source);
    fputc('\t', g_track_file);
    put_text(row->kind);
    fprintf(g_track_file, "\t0x%08X\t", (unsigned)row->ship_id);
    put_text(row->name);
    fputc('\t', g_track_file);
    put_text(row->cls ? row->cls->name : NULL);
    fprintf(g_track_file, "\t%.2f\t%.2f\t%.2f\t%.2f\t",
            (double)row->pos.x, (double)row->pos.y, (double)row->pos.z,
            (double)row->speed);
    put_pct(row->hull);
    fputc('\t', g_track_file);

    if (row->shields) {
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
            if (i) fputc(',', g_track_file);
            put_pct(row->shields[i]);
        }
    } else {
        fputc('-', g_track_file);
    }
    fputc('\t', g_track_file);

    if (row->systems && row->cls) {
        const bc_ss_list_t *list = &row->cls->ser_list;
        for (int e = 0; e < list->count; e++) {
            if (e) fputc('|', g_track_file);
            for (int c = 0; c <= list->entries[e].child_count; c++) {
                if (c) fputc(',', g_track_file);
                put_pct(row->systems[e][c]);
            }
        }
    } else {
        fputc('-', g_track_file);
    }
    fputc('\t', g_track_file);
    put_text(row->detail);
    fputc('\n', g_track_file);
    fflush(g_track_file);
}
