# 9. Implementation Notes for Server


### Relay Behavior

The server must handle script messages in two ways:

1. **Messages it originates** (scoring, game flow): Create the payload, wrap in type 0x32, send to peers
2. **Messages it relays** (chat): Receive from sender, parse enough to identify type, forward to appropriate peers

For chat relay, the server receives CHAT_MESSAGE from a client (sent to host), then must create a new message with the same payload and send it to the players. The original uses the "NoMe" group, every player but the host, so the sender gets their own line back. Our server does the same.

### No Payload Modification

The relay passes the payload on as it came, with one exception on our server: a chat message that names the wrong sender number is corrected.

### Custom Mod Messages

Mods may define message types in the 43-255 range. Our server does not pass on types it does not know. It drops them, unless the mission script that is running takes them.

---

