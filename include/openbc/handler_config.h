#ifndef OPENBC_HANDLER_CONFIG_H
#define OPENBC_HANDLER_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

#include "openbc/event_bus.h"

#define OBC_HANDLERS_MAX 64

typedef struct {
    char event[OBC_EVENT_NAME_MAX];
    char module[64];
    char handler[64];
    int priority;
    bool optional;
} obc_binding_t;

typedef struct {
    int count;
    obc_binding_t items[OBC_HANDLERS_MAX];
} obc_handlers_t;

/* Replaces out on every call. On failure, out is empty. Only items below
 * count are valid. If supplied, why is cleared on success and NUL-terminated
 * on failure when room is nonzero. */
bool obc_handlers_read(const char *path, obc_handlers_t *out,
                       char *why, size_t room);

#endif
