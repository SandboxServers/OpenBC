#ifndef OPENBC_SERVER_CONSOLE_H
#define OPENBC_SERVER_CONSOLE_H

#include <stdbool.h>

/*
 * The owner's commands, typed into the running server (--console): "players" and
 * "kick NAME". A thread of its own waits for the keyboard; the server's thread does
 * what was typed.
 */

/* First thing in main: a standard stream that was closed is given /dev/null, or the
 * next socket would take its number and the console would read the players' packets. */
void bc_console_hold_streams(void);

/* Begin to read standard input. False if no thread can be had. */
bool bc_console_start(void);

/* Every tick: do what has been typed since. */
void bc_console_tick(void);

/* One line as typed. False if it could not be done; the answer is logged either way, at any level. */
bool bc_console_do(const char *line);

#endif /* OPENBC_SERVER_CONSOLE_H */
