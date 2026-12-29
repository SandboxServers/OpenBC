/* How a message on the line is told, the same by the server and by a bot, so that what
 * one sent can be held against what the other received. */
#include "openbc/telemetry.h"
#include "openbc/opcodes.h"
#include "openbc/transport.h"

void bc_tel_message(const char *event, int slot, const bc_transport_msg_t *m)
{
    int len = m->payload_len;
    bool game = m->type == BC_TRANSPORT_RELIABLE;
    bool fragment = game && (m->flags & BC_RELIABLE_FLAG_FRAGMENT) != 0;
    int opcode = game && !fragment && len > 0 ? m->payload[0] : -1;
    const char *kind = bc_transport_type_name(m->type);
    const char *name = opcode >= 0 ? bc_opcode_name((u8)opcode) : NULL;
    /* A request to connect ends with the password, which is never told. */
    int shown = len;
    if (m->type == BC_TRANSPORT_CONNECT && shown > BC_CONNECT_PASSWORD_AT)
        shown = BC_CONNECT_PASSWORD_AT;
    TEL(event, slot,
        TEL_N("type", m->type), TEL_N("flags", m->flags), TEL_N("seq", m->seq),
        TEL_N("len", len), TEL_N("opcode", opcode), TEL_N("fragment", fragment),
        TEL_N("reliable", m->type == BC_TRANSPORT_ACK ? 0 : (m->flags & 0x80) != 0),
        TEL_S("kind", kind ? kind : "?"), TEL_S("name", name ? name : ""),
        TEL_BYTES("bytes", m->payload, shown));
}
