#ifndef OPENBC_SERVER_CONSOLE_H
#define OPENBC_SERVER_CONSOLE_H

#include <stdbool.h>

/*
 * The owner's commands, typed into the running server (--console): "players" and
 * "kick NAME". A thread of its own waits for the keyboard; the server's thread does
 * what was typed.
 */

/* Begin to read standard input. False if no thread can be had. */
bool bc_console_start(void);

/* Every tick: do what has been typed since. */
void bc_console_tick(void);

/* One line as typed. False if it could not be done; the answer is printed either way. */
bool bc_console_do(const char *line);

#endif /* OPENBC_SERVER_CONSOLE_H */
