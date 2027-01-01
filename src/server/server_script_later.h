#ifndef OPENBC_SERVER_SCRIPT_LATER_H
#define OPENBC_SERVER_SCRIPT_LATER_H

/* What the script of a hit has put off: a clock that sends an event to a ship, and the
 * functions that wait for it there (server_script_game.c calls them). */

#include "script/pyrun.h"

void bc_script_later_forget(void);              /* all of it */

/* What App has of these, and what a ship has; without a kind if it is something else. */
py_val bc_script_later_app(py_vm *vm, const char *name);
py_val bc_script_later_ship(py_vm *vm, py_val ship, const char *name);

/* Taken back if the call that did it is stopped. */
void bc_script_later_mark(void);
void bc_script_later_undo(void);

/* The next clock that has run down by now goes, and says what for. false: there is none.
 * With `all`, one that has not run down as well. */
bool bc_script_later_due(f32 now, bool all, i32 *ship, int *type);
/* The function that waits at that ship for it, "module.function", the i-th; NULL: no more. */
const char *bc_script_later_waits(i32 ship, int type, int i);
/* Whether anything is kept for a ship at all, and what is for one that is gone goes. */
bool bc_script_later_any(void);
void bc_script_later_tidy(bool (*there)(i32 ship));

#endif
