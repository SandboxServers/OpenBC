#include "pyint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The way in from outside. */

static bool furnish(py_vm *vm)
{
    if (setjmp(vm->out)) return false;
    vm->inside = true;
    vm->modules = pyi_dict(vm);
    vm->builtins = pyi_dict(vm);
    vm->kept = pyi_dict(vm);
    pyi_builtins(vm);
    vm->inside = false;
    return true;
}

py_vm *py_new(const py_host *host)
{
    py_vm *vm = calloc(1, sizeof(*vm));
    if (!vm) return NULL;
    vm->host = *host;
    if (!vm->host.steps) vm->host.steps = 10000000;
    if (!vm->host.memory) vm->host.memory = 64u * 1024 * 1024;
    vm->step_limit = 0xffffffffu;
    vm->stack = calloc(PY_STACK, sizeof(*vm->stack));
    if (!vm->stack || !furnish(vm)) { py_free(vm); return NULL; }
    vm->step_limit = vm->host.steps;
    vm->steps = 0;
    vm->collect_at = vm->bytes + 256 * 1024;
    return vm;
}

void py_free(py_vm *vm)
{
    if (!vm) return;
    pyi_free_all(vm);
    free(vm->stack);
    free(vm);
}

static void say_error(py_vm *vm)
{
    vm->steps = 0;                              /* saying it gets a budget of its own */
    py_val exc = vm->exc, value = vm->exc_value;
    vm->exc = vm->exc_value = NUL;
    vm->nesting = 0;
    if (value.kind == PY_INSTANCE) {            /* of one with words, those */
        py_val args = pyi_find(vm, INST(value)->dict, py_str(vm, "args"));
        if (args.kind == PY_TUPLE && SEQ(args)->n == 1) value = SEQ(args)->v[0];
        else if (args.kind) value = args;
    }
    py_string *text = pyi_repr(vm, value, true);
    vm->exc = vm->exc_value = NUL;
    snprintf(vm->error, sizeof(vm->error), "%.80s: %.400s%s",
             exc.kind == PY_CLASS ? CLS(exc)->name->s : exc.kind == PY_STR ? STR(exc)->s : "?",
             text ? text->s : "", vm->trace);
}

/* what: PY_NULL: import the module arg names; get: PY_STR: that attribute of what. */
static bool guarded(py_vm *vm, py_val what, const char *name, const py_val *arg, int n, py_val *result)
{
    if (vm->inside) {                           /* from a function of the host's, within a call */
        py_val r = !what.kind ? pyi_import(vm, name, NULL, true)
                 : name ? pyi_attr(vm, what, py_str(vm, name)) : pyi_apply(vm, what, arg, n, NULL, 0);
        if (result) *result = r;
        return r.kind != PY_NULL;
    }
    vm->error[0] = vm->trace[0] = '\0';
    vm->steps = 0;
    vm->said = 0;
    vm->top = vm->depth = vm->nesting = 0;
    vm->exc = vm->exc_value = vm->caught = vm->caught_value = NUL;
    vm->globals = NULL;
    if (setjmp(vm->out)) {
        vm->inside = false;
        pyi_free_files(vm);
        pyi_forget_unloaded(vm);
        vm->top = vm->depth = vm->nesting = 0;
        vm->exc = vm->exc_value = vm->caught = vm->caught_value = NUL;
        if (vm->trace[0]) {
            size_t had = strlen(vm->error);
            snprintf(vm->error + had, sizeof(vm->error) - had, "%.200s", vm->trace);
        }
        vm->collect_at = 0;                     /* it may have been the memory */
        pyi_collect(vm, NUL);
        if (result) *result = NUL;
        return false;
    }
    vm->inside = true;
    py_val r = !what.kind ? pyi_import(vm, name, NULL, true)
             : name ? pyi_attr(vm, what, py_str(vm, name)) : pyi_apply(vm, what, arg, n, NULL, 0);
    u32 steps = vm->steps;
    if (!r.kind) say_error(vm);
    vm->steps = steps;
    vm->inside = false;
    pyi_collect(vm, r);
    if (result) *result = r;
    return r.kind != PY_NULL;
}

bool py_import(py_vm *vm, const char *name, py_val *module) { return guarded(vm, NUL, name, NULL, 0, module); }
bool py_get(py_vm *vm, py_val of, const char *name, py_val *value)
{
    return of.kind && guarded(vm, of, name, NULL, 0, value);
}
bool py_call(py_vm *vm, py_val what, const py_val *arg, int n, py_val *result)
{
    return what.kind && guarded(vm, what, NULL, arg, n, result);
}

void py_keep(py_vm *vm, const char *as, py_val value)
{
    if (value.kind) pyi_name(vm, vm->kept, as, value);
    else pyi_del(vm, vm->kept, py_str(vm, as));
}
