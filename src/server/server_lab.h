#ifndef OPENBC_SERVER_LAB_H
#define OPENBC_SERVER_LAB_H

#include "openbc/types.h"

/* Orders for the test lab, the counterpart of what the stock host's pilot can do
 * (tools/stock_pilot/Local.py): read from a local file, never from the network, and
 * only with --lab-orders. Each line is a number and an order:
 *   condition SHIP VALUE SYSTEM     SYSTEM with _ for its spaces, engines included
 *   hull SHIP VALUE
 * Each new number is done once, and answered "order N done" or "order N failed". */

/* NULL: no orders, the server's own state. */
void bc_lab_orders_start(const char *path);

/* Read what is new, at most once a second. */
void bc_lab_orders_tick(u32 now_ms);

#endif /* OPENBC_SERVER_LAB_H */
