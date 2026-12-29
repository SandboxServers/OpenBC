#ifndef OPENBC_WRITER_H
#define OPENBC_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/*
 * Writing that never holds up its caller: what is put here is copied into a queue of
 * fixed size and written by a thread of the queue's own. A console that somebody has
 * selected text in, or a disk that takes its time, then holds up that thread only.
 */

typedef struct bc_writer bc_writer_t;

/* Writes and flushes; on the writer's thread, and may take as long as it likes. */
typedef void (*bc_writer_out_t)(void *ctx, const char *data, size_t len);

/* A queue of `capacity` bytes written by out(). NULL if it cannot be had. */
bc_writer_t *bc_writer_start(bc_writer_out_t out, void *ctx, size_t capacity);
/* The same, for a stream, which stays the caller's. It is flushed once here and then
 * written past stdio, so that a writer stuck in a slow disk holds no lock that leaving
 * the program would wait for. */
bc_writer_t *bc_writer_file(FILE *file, size_t capacity);

/* The same, for standard output, past stdio: a writer stuck in a console then holds no
 * lock that leaving the program would wait for. */
bc_writer_t *bc_writer_console(size_t capacity);

/* Queue one line, whole or not at all. False, and counted, if there is no room. */
bool bc_writer_put(bc_writer_t *writer, const char *data, size_t len);
/* Lines refused since the start. */
unsigned long bc_writer_dropped(bc_writer_t *writer);

/* Write out what is queued and end the thread. False if it was not done within wait_ms:
 * the thread is then left to itself, with the queue and the stream still in its use. */
bool bc_writer_stop(bc_writer_t *writer, unsigned wait_ms);
/* From now on all stops together wait at most ms: a closing console leaves only
 * seconds, which the writers share. */
void bc_writer_leave_within(unsigned ms);
/* For tests: while on, no writer starts. */
void bc_writer_refuse_starts(bool on);

#endif /* OPENBC_WRITER_H */
