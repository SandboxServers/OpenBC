#ifndef OPENBC_TEST_EVENT_MESSAGE_H
#define OPENBC_TEST_EVENT_MESSAGE_H

/* An event message as a stock game shapes it, for what the server passes on:
 * [op][class:4][event:4][source:4][dest:4], zero beyond. Returns the length. */
static inline int test_event_message(unsigned char *msg, unsigned char op,
                                     unsigned int dest)
{
    unsigned int cls, event;
    int len;
    switch (op) {
    case 0x07: cls = 0x8128; event = 0x008000D8; len = 25; break;
    case 0x08: cls = 0x0101; event = 0x008000DA; len = 17; break;
    case 0x09: cls = 0x010C; event = 0; len = 21; break;
    case 0x0A: cls = 0x0104; event = 0x008000DD; len = 18; break;
    case 0x10: cls = 0x812A; event = 0; len = 34; break;     /* no name */
    case 0x11: cls = 0x010C; event = 0x00800076; len = 21; break;
    case 0x12: cls = 0x0105; event = 0x008000E0; len = 18; break;
    case 0x1B: cls = 0x0105; event = 0x008000FE; len = 18; break;
    default:   cls = 0x0101; event = 0; len = 17; break;
    }
    for (int i = 0; i < len; i++) msg[i] = 0;
    msg[0] = op;
    for (int i = 0; i < 4; i++) {
        msg[1 + i] = (unsigned char)(cls >> (8 * i));
        msg[5 + i] = (unsigned char)(event >> (8 * i));
        msg[13 + i] = (unsigned char)(dest >> (8 * i));
    }
    return len;
}

#endif
