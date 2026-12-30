#ifndef OPENBC_SCRIPT_COMPILER_H
#define OPENBC_SCRIPT_COMPILER_H

#include "server/script/pyint.h"

/* Code of a script's source. NULL: raised. */
py_code *pyi_compile(py_vm *vm, const char *source, size_t len, const char *file);

#endif
