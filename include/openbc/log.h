#ifndef OPENBC_LOG_H
#define OPENBC_LOG_H

#include "openbc/types.h"
#include "openbc/transport.h"

#include <stdarg.h>

/*
 * Server logging system -- leveled output with timestamps and optional file.
 *
 * Output format: [HH:MM:SS.mmm] [LEVEL] [tag] message\n
 * Timestamps are elapsed time since bc_log_init().
 */

typedef enum {
    LOG_QUIET = 0,   /* Suppress all log output */
    LOG_ERROR = 1,   /* Fatal/critical errors only */
    LOG_WARN  = 2,   /* Warnings (checksum fail, direction mismatch) */
    LOG_INFO  = 3,   /* Normal operation -- DEFAULT */
    LOG_DEBUG = 4,   /* Protocol details (handshake rounds, fragment reassembly) */
    LOG_TRACE = 5,   /* Per-packet data dumps */
} bc_log_level_t;

/* Initialize logging. Call once at startup before any LOG_* calls.
 * level: minimum severity to output.
 * log_file_path: if non-NULL, also write to this file (new file per session). */
void bc_log_init(bc_log_level_t level, const char *log_file_path);

/* From here on (on) lines are queued for threads of their own, one for the console and
 * one for the file, so that neither ever holds up the caller. Off writes out what is
 * queued and goes back to writing each line at once, as at the start. */
void bc_log_threaded(bool on);
/* Turn the per-call-site log-flood cap on or off (off by default). On a public server it
 * is turned on so one client cannot flood the log; off for tests, the farm and grading,
 * which count log lines and must see every one. */
void bc_log_flood_cap(bool on);
/* Lines dropped because a writer fell behind, since the program began. */
void bc_log_dropped(unsigned long *console, unsigned long *file);

/* Flush and close log file (if open). */
void bc_log_shutdown(void);

/* A dated line in the log file, whatever the level: a new start, in a file that is
 * appended to. */
void bc_log_mark(const char *text);

/* Core log function. Filtered by level threshold set in bc_log_init(). */
void bc_log(bc_log_level_t level, const char *tag, const char *fmt, ...);

/* An answer to the owner: shown at every level, queued like any line. Control
 * characters are taken out of every line, so that no name can steer a terminal. */
void bc_log_say(const char *tag, const char *fmt, ...);

/* Told of every line of `level` and worse, whatever the console shows. */
typedef void (*bc_log_hook_t)(bc_log_level_t level, const char *tag, const char *fmt,
                              va_list args);
void bc_log_set_hook(bc_log_hook_t hook, bc_log_level_t level);

/* Convenience macros */
#define LOG_ERROR(tag, ...) bc_log(LOG_ERROR, tag, __VA_ARGS__)
#define LOG_WARN(tag, ...)  bc_log(LOG_WARN,  tag, __VA_ARGS__)
#define LOG_INFO(tag, ...)  bc_log(LOG_INFO,  tag, __VA_ARGS__)
#define LOG_DEBUG(tag, ...) bc_log(LOG_DEBUG, tag, __VA_ARGS__)
#define LOG_TRACE(tag, ...) bc_log(LOG_TRACE, tag, __VA_ARGS__)

/* Full packet trace decode (only runs at LOG_TRACE level).
 * label: "RECV" or "SEND". slot: peer slot (-1 if unknown). */
void bc_log_packet_trace(const bc_packet_t *pkt, int slot, const char *label);

/* Monotonic millisecond clock (used for timeouts and retransmit timers).
 * The performance counter on Windows, clock_gettime(CLOCK_MONOTONIC) on POSIX. */
u32 bc_ms_now(void);
/* The same clock in microseconds, for timing short work. */
u64 bc_us_now(void);
/* Microseconds this thread has had the processor; Windows counts in steps of 16 ms. */
u64 bc_cpu_us(void);
/* Microseconds bc_log() has spent writing, since the program began. */
u64 bc_log_us(void);

#endif /* OPENBC_LOG_H */
