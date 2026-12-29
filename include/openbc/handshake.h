#ifndef OPENBC_HANDSHAKE_H
#define OPENBC_HANDSHAKE_H

#include "openbc/types.h"
#include "openbc/buffer.h"
#include "openbc/manifest.h"

/* Folders inside folders that a checksum answer may hold */
#define BC_MAX_TREE_DEPTH 16

/*
 * Connection handshake -- checksum exchange and Settings/GameInit delivery.
 *
 * After a client connects, the server runs 4 checksum rounds:
 *   Round 0: scripts/         App.pyc          non-recursive
 *   Round 1: scripts/         Autoexec.pyc     non-recursive
 *   Round 2: scripts/ships/   *.pyc            recursive
 *   Round 3: scripts/mainmenu/ *.pyc           non-recursive
 *
 * After all 4 pass, the server sends Settings (0x00) then GameInit (0x01).
 *
 * Reference: docs/phase1-verified-protocol.md Section 4 + 7
 */

#define BC_CHECKSUM_ROUNDS  4

/* Build a checksum request payload (opcode 0x20) for the given round.
 * Writes into buf. Returns bytes written, or -1 on error. */
int bc_checksum_request_build(u8 *buf, int buf_size, int round);

/* Build the final checksum request (round 0xFF).
 * This is the 5th round observed in traces, sent after rounds 0-3 pass.
 * Stock dedi sends a full request for Scripts/Multiplayer, *.pyc (recursive).
 * Returns bytes written, or -1 on error. */
int bc_checksum_request_final_build(u8 *buf, int buf_size);

/* Build the Settings payload (opcode 0x00).
 * Parameters:
 *   game_time       - current game clock value
 *   collision_dmg   - collision damage enabled
 *   slow_host       - the host is on a modem: clients then send less often
 *   player_slot     - assigned player slot (0-5)
 *   map_name        - mission module path (e.g. "Multiplayer.Episode.Mission1.Mission1")
 *   new_name        - what the player is called from now on, NULL to keep the name
 * Returns bytes written, or -1 on error. */
int bc_settings_build(u8 *buf, int buf_size,
                      f32 game_time,
                      bool collision_dmg,
                      bool slow_host,
                      u8 player_slot,
                      const char *map_name,
                      const char *new_name);

/* Build the GameInit payload (opcode 0x01).
 * Returns bytes written (always 1), or -1 on error. */
int bc_gameinit_build(u8 *buf, int buf_size);

/* Build the MissionInit payload (opcode 0x35).
 * Sent to each client after NewPlayerInGame to tell them which star system
 * to load, along with current connected player count and match rules.
 *   system_index          - star system (1-9, see SpeciesToSystem.py)
 *   current_player_count  - currently connected human players (dynamic u8)
 *   time_limit            - time limit in minutes (-1 = no limit)
 *   end_time              - absolute game clock second when round ends
 *   frag_limit            - frag/kill limit (-1 = no limit)
 * Returns bytes written, or -1 on error. */
int bc_mission_init_build(u8 *buf, int buf_size,
                          int system_index, int current_player_count,
                          int time_limit, i32 end_time, int frag_limit);

/* --- UICollisionSetting (opcode 0x16) --- */

/* Build a UICollisionSetting payload (opcode 0x16).
 * Sends the collision damage enabled flag to the client UI.
 * Returns bytes written, or -1 on error. */
int bc_ui_collision_build(u8 *buf, int buf_size, bool collision_enabled);

/* --- Refusals and disconnect messages --- */

/* Why a player is out: first byte of the transport's boot message (type 0x04), the
 * second is the player's ID. The client shows a text for each. */
#define BC_BOOT_GENERIC         0   /* "Disconnected" */
#define BC_BOOT_TIMED_OUT       1
#define BC_BOOT_WRONG_PASSWORD  2
#define BC_BOOT_SERVER_FULL     3
#define BC_BOOT_BY_HOST         4
#define BC_BOOT_BANNED          5

/* Build the answer to a failed file check: [opcode][length:u16][text].
 * BC_OP_SYS_CHECKSUM_FAIL with the file's path, BC_OP_VERSION_MISMATCH with our
 * version. The client shows it and leaves; it is not booted.
 * Returns bytes written, or -1 on error. */
int bc_file_refusal_build(u8 *buf, int buf_size, u8 opcode, const char *text);

/* Build a DeletePlayerUI payload (opcode 0x17).
 * 18-byte event structure:
 *   [0x17][factory=0x866:i32][event_code:i32][src:i32][tgt:i32][wire_peer:u8]
 *
 * Join (new player):  event_code=BC_EVENT_NEW_PLAYER, src=0, tgt=ship_id
 * Disconnect:         event_code=BC_EVENT_PLAYER_REMOVED, src=0, tgt=ship_id
 *
 * wire_peer_id is the wire slot (peer_slot + 1), matching GetNetID().
 * Returns bytes written (18), or -1 on error. */
int bc_delete_player_ui_build(u8 *buf, int buf_size,
                               i32 event_code, i32 src_obj_id,
                               i32 tgt_obj_id, u8 wire_peer_id);

/* Build a DeletePlayerAnim payload (opcode 0x18).
 * player_name: the departing player's name (for "X has left" notification).
 * Returns bytes written, or -1 on error. */
int bc_delete_player_anim_build(u8 *buf, int buf_size,
                                 const char *player_name);

/* --- Checksum response parsing and validation --- */

/* Result of checksum validation */
typedef enum {
    CHECKSUM_OK,           /* All hashes match */
    CHECKSUM_EMPTY_DIR,    /* Client reported empty directory (0xFF index) */
    CHECKSUM_DIR_MISMATCH, /* Directory name hash mismatch */
    CHECKSUM_FILE_MISSING, /* File in manifest not found in response */
    CHECKSUM_FILE_MISMATCH,/* File content hash mismatch */
    CHECKSUM_PARSE_ERROR,  /* Malformed response */
} bc_checksum_result_t;

/* Parsed checksum file entry from client response */
typedef struct {
    u32 name_hash;
    u32 content_hash;
} bc_checksum_file_t;

/* Parsed checksum response */
/* As much as the list it is held against. A quarter of a megabyte: never on the stack. */
#define BC_CHECKSUM_MAX_RESP_FILES   BC_MANIFEST_MAX_FILES
#define BC_CHECKSUM_MAX_RESP_SUBDIRS BC_MANIFEST_MAX_SUBDIRS
#define BC_CHECKSUM_MAX_SUB_FILES    BC_MANIFEST_MAX_SUB_FILES

typedef struct {
    int file_count;
    bc_checksum_file_t files[BC_CHECKSUM_MAX_SUB_FILES];
} bc_checksum_subdir_resp_t;

typedef struct {
    u8   round_index;      /* 0-3, or 0xFF for final Multiplayer round */
    u32  ref_hash;         /* Reference hash from client */
    u32  dir_hash;         /* Directory name hash */
    bool empty;            /* True if client reported empty dir (index=0xFF) */
    int  file_count;
    bc_checksum_file_t files[BC_CHECKSUM_MAX_RESP_FILES];
    int  subdir_count;
    struct {
        u32 name_hash;
        bc_checksum_subdir_resp_t data;
    } subdirs[BC_CHECKSUM_MAX_RESP_SUBDIRS];
} bc_checksum_resp_t;

/* Parse a checksum response payload (opcode 0x21) into a structured form.
 * Returns true on success. */
bool bc_checksum_response_parse(bc_checksum_resp_t *resp,
                                const u8 *payload, int payload_len);

/* Judge the last check's answer (0x21 0xFF, the multiplayer scripts) as it came, its
 * folders inside folders with it, which the parser above does not keep. A file or folder
 * the client has besides is let be; one it lacks or has otherwise fails, and `wrong` gets
 * its path. */
bc_checksum_result_t bc_checksum_final_validate(const u8 *payload, int len,
                                                const bc_manifest_dir_t *dir,
                                                char *wrong, int wrong_size);

/* Validate a parsed checksum response against a manifest directory.
 * Returns CHECKSUM_OK if all hashes match, otherwise the first error. */
bc_checksum_result_t bc_checksum_response_validate(
    const bc_checksum_resp_t *resp,
    const bc_manifest_dir_t *manifest_dir);

/* The path to name to a player whose answer was refused: of the first file that differs,
 * else of the first one missing, else of the folder. */
void bc_checksum_wrong_path(const bc_checksum_resp_t *resp,
                            const bc_manifest_dir_t *manifest_dir,
                            char *out, int out_size);

/* Return a human-readable name for a checksum result. */
const char *bc_checksum_result_name(bc_checksum_result_t result);

#endif /* OPENBC_HANDSHAKE_H */
