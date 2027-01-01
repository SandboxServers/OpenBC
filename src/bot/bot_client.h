#ifndef OPENBC_BOT_CLIENT_H
#define OPENBC_BOT_CLIENT_H

#include <stdio.h>

#include "openbc/types.h"
#include "openbc/writer.h"
#include "openbc/net.h"
#include "openbc/transport.h"
#include "openbc/inbox.h"

/* A headless game client's network side: joins a host the way a stock client
 * does, keeps the connection alive, and delivers and accepts game messages.
 * It never blocks; call bot_client_update() every few milliseconds. */

#define BOT_MAX_PENDING    64   /* reliable messages awaiting an ACK */
#define BOT_FRAGMENT_SIZE  412  /* a fragment with its header, as stock sends */
#define BOT_MAX_FRAGMENTS  16

typedef enum {
    BOT_CONNECTING,   /* asking the host for a slot */
    BOT_JOINING,      /* checksums, settings, mission */
    BOT_IN_GAME,
    BOT_CLOSED        /* left, refused or lost; see client->reason */
} bot_state_t;

/* One transport message, ready to go into a packet, resent until ACKed. */
typedef struct {
    bool used;
    bool below32;             /* counted separately from game messages */
    u16  counter;             /* its number */
    int  fragment;            /* fragment index, or -1 */
    int  tries;
    u32  sent_ms;
    int  len;
    u8   data[BC_MAX_PACKET_SIZE];
} bot_pending_t;

/* What to say when the host checks our files: complete messages, one per round,
 * recorded from a stock client. */
#define BOT_MAX_ANSWERS    8
#define BOT_ANSWER_SIZE    1024
typedef struct {
    int count;
    struct {
        u8  round;
        int len;
        u8  data[BOT_ANSWER_SIZE];
    } list[BOT_MAX_ANSWERS];
} bot_answers_t;

/* What the bot's game answers when the host asks about its own file for players
 * (openbc/client_fix.h). A bot runs no game scripts: nothing is written to disk. */
typedef enum {
    BOT_FIX_HAVE,       /* it has the file already */
    BOT_FIX_TAKE,       /* it lacks it, and its player says yes to the box */
    BOT_FIX_REFUSE      /* it lacks it, and its player says no: the game leaves */
} bot_fix_t;

typedef void (*bot_message_fn)(void *ctx, const u8 *payload, int len);

typedef struct {
    /* Set by bot_client_open's caller before opening */
    char name[32];
    const bot_answers_t *answers;     /* file check answers, or NULL */
    const char *game_dir;             /* folder to hash instead, or NULL */
    bot_fix_t   fix;
    u32         has_fix;              /* the parts taken; as a game's disk, kept for joining again */
    u32 from_ip;                      /* own address to use, 0 = any */
    u32 say_key;                      /* for connect_key, 0 = one of its own */
    const char *password;             /* said with the connect, or NULL; ASCII */
    bc_writer_t *capture;             /* log of every message, or NULL */
    bot_message_fn on_message;
    bool        came_reliably;        /* how the message now with on_message came */
    bool hold_ready;                  /* do not say "ready" (0x2A) when the game is set up */
    bool set_up;                      /* the host has sent what "ready" answers */
    void *ctx;

    /* Readable afterwards */
    bot_state_t state;
    char reason[96];                  /* why it is BOT_CLOSED */
    u8   slot;                        /* player slot given by the host */
    i32  first_id;                    /* a server's captain: its ships' from here up */
    i32  held[16];                    /* and ships to hold fire at, 0 = unused */
    int  system_index;                /* star system, 1-9 */
    f32  host_time;                   /* game time in the settings message */
    u32  host_time_ms;                /* bc_ms_now() when that arrived */

    /* Internal */
    bc_socket_t sock;
    bool        sock_open;
    bc_addr_t   host;
    u32         local_ip;             /* network order */
    u8          wire_slot;            /* direction byte once connected */
    u32         opened_ms, connect_ms, sent_ms, heard_ms;
    u32         connect_key;          /* tells this connection from the last one */
    int         ack_for_ms;           /* from then after opening it acknowledges
                                       * nothing any more; 0 = it always does */
    u16         game_counter, low_counter;
    bot_pending_t pending[BOT_MAX_PENDING];
    bc_inbox_t  inbox;                /* reliable messages coming in */
    u32         odd_told_ms;          /* when its counts were last told */
    bool        introduced[256];      /* wire slots the host said who they are */
    u8          out[BC_MAX_PACKET_SIZE];
    int         out_len, out_count;
} bot_client_t;

/* "host" or "host:port" to an address. */
bool bot_resolve(const char *host_port, bc_addr_t *out);

/* Read lines of "<round> <message>", both in hex; # starts a comment. */
bool bot_answers_load(bot_answers_t *out, const char *path);

/* Whether our server has told this captain to leave that ship alone: it is docking. */
bool bot_client_holds(const bot_client_t *c, i32 object_id);

bool bot_client_open(bot_client_t *c, const bc_addr_t *host);
void bot_client_update(bot_client_t *c, u32 now);
bool bot_client_send(bot_client_t *c, const u8 *payload, int len, bool reliable);

/* Tell the host we are leaving and close. */
void bot_client_leave(bot_client_t *c);

const char *bot_state_name(bot_state_t s);

#endif /* OPENBC_BOT_CLIENT_H */
