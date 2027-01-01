#ifndef OPENBC_EVENT_BUS_H
#define OPENBC_EVENT_BUS_H

#include <stdbool.h>

/*
 * Event Bus -- central communication mechanism for the OpenBC plugin engine.
 *
 * Modules subscribe to named events during load. The engine (and other modules)
 * fire events as they occur. Handlers run in priority order (lower number first).
 * The bus is single-threaded; concurrent cross-thread access is not supported.
 *
 * See docs/architecture/event-system.md for the full event catalog.
 */

/* Forward declaration -- full definition provided by include/openbc/module_api.h */
struct obc_engine_api;
typedef struct obc_engine_api obc_engine_api_t;

/* Maximum subscribers per event name. */
#define OBC_EVENT_MAX_SUBS    64

/* Maximum distinct event names the bus tracks simultaneously. */
#define OBC_EVENT_MAX_EVENTS  128

/* Maximum length of an event name (including NUL terminator). */
#define OBC_EVENT_NAME_MAX    64

/*
 * Event context passed to every handler.
 *
 * Handlers may:
 *   - Read event_data to react (read-only; cast to the typed event struct)
 *   - Set cancelled = true to stop lower-priority handlers from running
 *   - Set suppress_relay = true to prevent network relay of this event
 *   - Call engine API functions to mutate game state
 */
typedef struct obc_event_ctx {
    const char *event_name;     /* Event identifier (e.g. "ship_killed")          */
    int         sender_slot;    /* Player slot that triggered this; -1 if engine.
                                 * Caller-asserted: the bus does NOT validate it. */
    const void *event_data;     /* Read-only typed payload; cast by event_name     */
    bool        cancelled;      /* One-way latch: once true, further dispatch stops. */
    bool        suppress_relay; /* One-way latch: once true, later handlers cannot clear. */
    /* Set by the relay module. Delivery runs once after every filter,
     * including a later subscription at priority 255. */
    void (*deliver)(const obc_engine_api_t *, const struct obc_event_ctx *);
    const void *binding;       /* Per-subscription data, NULL for direct handlers. */
} obc_event_ctx_t;

/*
 * Payload for the "player_connected" event (fired at transport-level peer add,
 * before checksum exchange begins).  Cast obc_event_ctx_t.event_data to this
 * when event_name == "player_connected".
 *
 * slot      : 0-based peer slot index assigned to the new peer.
 * wire_id   : 1-based wire/network ID (slot + 1), as seen by other peers.
 * addr_ip   : peer source IP, network byte order (0 if unknown).
 * addr_port : peer source UDP port, network byte order (0 if unknown).
 */
typedef struct obc_peer_info {
    int          slot;
    int          wire_id;
    unsigned int addr_ip;
    unsigned short addr_port;
} obc_peer_info_t;

/* Authoritative loss notification. A departed killer keeps their player
 * number but has no slot (-1). Environmental losses have killer_id zero.
 * reason is borrowed only for the duration of synchronous dispatch. */
typedef struct {
    int victim_slot, killer_slot;
    int victim_id, killer_id;
    const char *reason;
} obc_ship_killed_t;

#define OBC_EVENT_SHIP_KILLED "ship_killed"

/* Canonical event name for the transport-level connect notification (#202). */
#define OBC_EVENT_PLAYER_CONNECTED "player_connected"

/* Handler function type. api is the same table received at module load. */
typedef void (*obc_event_handler_fn)(const obc_engine_api_t *api,
                                     obc_event_ctx_t        *ctx);

/*
 * Result returned by obc_event_fire so callers can observe handler decisions.
 *
 * cancelled:      true if any handler set ctx->cancelled
 * suppress_relay: true if any handler set ctx->suppress_relay
 */
typedef struct obc_event_result {
    bool cancelled;
    bool suppress_relay;
} obc_event_result_t;

/* --- Lifecycle ------------------------------------------------------------ */

/* Initialise the event bus. Must be called once before any other function. */
void obc_event_bus_init(void);

/* Reset all subscriptions and release internal state. */
void obc_event_bus_shutdown(void);

/* The loader binds at startup and detaches before module shutdown. The
 * binding must remain live throughout dispatch. Neither operation may be
 * performed while this event is firing. */
int obc_event_bind(const char *name, obc_event_handler_fn fn, int priority,
                   const void *binding);
void obc_event_unbind(const char *name, const void *binding);

/* --- Core API ------------------------------------------------------------- */

/*
 * Subscribe fn to event_name at the given priority (0=highest, 255=lowest).
 * Equal-priority handlers fire in registration order.
 * Returns 0 on success, -1 if OBC_EVENT_MAX_EVENTS or OBC_EVENT_MAX_SUBS
 * would be exceeded.
 * Safe to call from within a handler: the subscription is deferred until the
 * current fire completes and the new handler will not run in that same cycle.
 */
int obc_event_subscribe(const char *event_name, obc_event_handler_fn fn,
                        int priority);

/*
 * Remove a previously registered handler. Safe to call from within a handler
 * (removal is deferred until the current fire completes).
 * No-op if event_name or fn is not found.
 */
void obc_event_unsubscribe(const char *event_name, obc_event_handler_fn fn);

/*
 * Fire event_name. Calls all registered handlers in priority order.
 * Stops early if any handler sets ctx->cancelled = true.
 * api is passed unchanged to every handler. May be NULL in unit tests.
 * Returns an obc_event_result_t so the caller can react to handler decisions
 * (e.g. skip network relay when result.suppress_relay is true).
 *
 * Recursive fire depth is capped at OBC_EVENT_MAX_FIRE_DEPTH (8).  When
 * the limit is hit, the call returns immediately with result.cancelled = true
 * and no handlers run.
 */
#define OBC_EVENT_MAX_FIRE_DEPTH 8
obc_event_result_t obc_event_fire(const obc_engine_api_t *api,
                                   const char             *event_name,
                                   int                     sender_slot,
                                   const void             *data);

#endif /* OPENBC_EVENT_BUS_H */
