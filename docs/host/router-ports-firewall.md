# Router, ports and firewall

Friends on the internet reach your server only if UDP port 22101 gets through your router and your PC's firewall. On
your own network, only the firewall matters.

There are two ways in:

1. **At home, by LAN search.** The friend's game asks your network on UDP ports 22101 to 22201. Your server answers on
   its game port, 22101 by default, and the game is played on that port. The router isn't involved.
2. **From the internet, by address.** The friend enters your public address. The router forwards UDP 22101 to your PC,
   and the game is played on that port.

![A friend on the internet comes through the router's forwarded port; a PC at home finds it by LAN search.](images/ports.drawio.svg)

| Port (default) | Used for | Forward it on the router? |
|---|---|---|
| UDP 22101 | The game, and the game's own search. | Yes, for friends on the internet. |
| UDP 6500 | A second port that answers searches. Optional. | No. |

The search ports are read from the original's code. The game's search shouldn't need port 6500; `--no-lan` closes it.
See [Public or private](public-or-private.md#who-can-find-the-server).

## Prerequisites

- A server that works on your own network.
- The password for your router's settings page.

## Let the server through your firewall

**Windows:** when you first start the server, allow it if Windows asks. If you said no, open **Windows Security**,
**Firewall & network protection**, **Allow an app through firewall**, and allow `openbc-server.exe`.

**Linux with `ufw`:**

```bash
sudo ufw allow 22101/udp
sudo ufw allow 6500/udp
```

The second rule is only for the optional port. Other Linux firewalls need the same.

## Forward the port on your router

Every router's pages look different. Look for **port forwarding** or **virtual server**.

1. Find your server PC's local address: `ipconfig` on Windows, `hostname -I` on Linux.
2. In the router, reserve that address for the PC, so it doesn't change. This is often called **DHCP reservation**.
3. Forward **UDP** port `22101` to that address, port `22101`.
4. Find your public address on the router's status page. Give it to your friend.

Keep port 22101. The stock game joins by address on that port only, and doesn't understand a port typed behind the
address (read in the game's own code). A server on another port is reached through the server list or the game's search.

## Check that it works

Ask a friend outside your home to join by your public address. A test from inside your own network doesn't tell you.

## It works at home but not from outside

Work down this list. Watch the server's window for `Player connected from` while your friend tries.

1. **The line appears, or `Turning a connect away` or `Server full, refusing`:** the port is open. See
   [Troubleshooting](troubleshooting.md#a-friend-is-refused). Otherwise go on.
2. **No line, and your friend used an address like `192.168...` or `10...`:** that's your local address. Send the public
   one.
3. **No line, and the public address is right:** check the forward rule (UDP, port 22101, your PC's current local
   address) and the firewall rule.
4. **Still no line:** compare the address on your router's status page with what a "what is my address" website shows.
   If they differ, your internet provider probably shares one public address among several homes, and forwarding can't
   work. Ask the provider for a public address of your own.

## Related

- [Public or private](public-or-private.md)
- [Troubleshooting](troubleshooting.md#a-friend-gets-no-answer)

*Applies to the main branch (there are no releases yet), on Windows and Linux. We haven't run a recorded test through a
router from outside.*
