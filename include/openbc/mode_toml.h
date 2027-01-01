#ifndef OPENBC_MODE_TOML_H
#define OPENBC_MODE_TOML_H

#include "openbc/server_mode.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char script[64];
    bc_mode_t mode;
    int default_frag_limit; /* 1–254 kills or units of 10,000 points, -1 disables */
    int default_time_limit; /* 1–254 minutes, -1 disables */
    int collision_damage, friendly_fire; /* -1 inherits server setting */
    int respawn_time; /* Reserved, as in server.toml */
    char name[64];
    char description[256];
} obc_mode_file_t;

/* On failure, leaves *out unchanged. A non-NULL why with room > 0 receives
 * a diagnostic on failure and an empty string on success. */
bool obc_mode_read(const char *path, obc_mode_file_t *out, char *why, size_t room);

#ifdef __cplusplus
}
#endif

#endif
