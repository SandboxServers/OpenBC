# Send a friend an invitation

Copy the message below, fill in what's in `<angle brackets>` and send it privately. It holds your server's address, so
don't post it where strangers can read it.

## Prerequisites

- A server that's running and that you've [checked](first-game.md).
- For a friend outside your home: the port [forwarded on your router](../host/router-ports-firewall.md), and your public
  address. On your own network, use the PC's local address.

The mode and system are in the server's first lines: `Server name: ... | System: ...`.

## The invitation

```text
Join my Bridge Commander game.

Game:     Bridge Commander 1.1, unchanged (no mods)
Server:   <server name>
Mode:     <mode>, system <system>
When:     <day and time>

To join:
1. Choose multiplayer, then join a game.
2. Same network as me: choose LAN, search and pick <server name>.
3. Otherwise, or if the search finds nothing: join by address: <address>
4. Password: I'll send it separately.
5. Choose a ship. Then target my ship and tell me its class, so we know we see each other.

If it doesn't work, tell me the exact words on your screen and the time.
```

Leave out the password line if you set none.

## Before you send it

- **Give the address even on a local network.** A search can find nothing.
- **Don't rely on the internet list.** It hasn't been tried with the stock game
  ([HOST-03](../validation/pages/checks/HOST-03.md)).
- **Send the password another way** than the address. `--no-master` doesn't lock a server: anyone with the address can
  try to join. See [Passwords and bans](../host/passwords-and-bans.md).
- **Keep port 22101.** The stock game joins by address on that port only, and doesn't understand a port typed behind
  the address (read in the game's own code).

## If your friend can't get in

| Your friend sees | Read |
|---|---|
| a message naming a file, a password or a ban | [Why was I refused?](../play/why-was-i-refused.md) |
| no game, or no answer | [A friend gets no answer](../host/troubleshooting.md#a-friend-gets-no-answer) |
| their own ship, but not yours | [My friend can't see my ship](../play/friend-cant-see-my-ship.md) |

*Applies to the main branch. There are no releases yet.*
