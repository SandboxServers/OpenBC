/*
 * A player whose packets come from another port in mid-match, as when a router
 * forgets its mapping (NET-09). The original knows a sender by the number in the
 * packet. Ours moves the seat only once the new address has shown that it can
 * receive what we send there.
 */
#ifndef OPENBC_SERVER_REBIND_H
#define OPENBC_SERVER_REBIND_H

#include "openbc/net.h"
#include "openbc/transport.h"
#include "openbc/types.h"

#define BC_REBIND_PROBES      4
#define BC_REBIND_QUIET_MS 2000   /* the old port has said nothing this long */
#define BC_REBIND_ASK_MS   3000   /* how long a new address has to answer */
#define BC_REBIND_AGAIN_MS 1000   /* the probes go out once more */
#define BC_REBIND_GRACE_MS 5000   /* the old port may still take the seat back */
#define BC_REBIND_WRONG       8   /* guesses where probes are that end an asking */
#define BC_REBIND_OTHER     128   /* acknowledgements of anything but a probe, likewise */
#define BC_REBIND_WAIT_MS  3000   /* after a failed one, doubling */
#define BC_REBIND_WAIT_MAX 60000

/* A packet from an address that has no seat. Returns the seat whose packet it is
 * (now at this address), 0 if it was taken here and nothing else is to be done
 * with it, -1 if it is nothing to do with moving a player. */
int bc_rebind_packet(const bc_addr_t *from, const bc_packet_t *pkt, u32 now);

/* The seat's own address spoke: whoever else asked for it is not that player. */
void bc_rebind_heard(int slot);

void bc_rebind_reset(void);

#endif /* OPENBC_SERVER_REBIND_H */
