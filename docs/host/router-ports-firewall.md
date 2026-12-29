# Router, ports and firewall

Friends on the internet reach your server only if UDP port 22101 gets through your router and your PC's firewall. On
your own network, only the firewall matters.

![A friend on the internet comes through the router's forwarded port; a PC at home finds it by LAN search.](images/ports.drawio.svg)

| Port | Used for | Forward it on the router? |
|---|---|---|
| UDP 22101 | The game. | Yes. |
| UDP 6500 | Searching the local network. | No. |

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

Other Linux firewalls need the same two UDP ports.

## Forward the port on your router

Every router's pages look different. Look for **port forwarding** or **virtual server**.

1. Find your server PC's local address: `ipconfig` on Windows, `hostname -I` on Linux.
2. In the router, reserve that address for the PC, so it doesn't change. This is often called **DHCP reservation**.
3. Forward **UDP** port `22101` to that address, port `22101`.
4. Find your public address on the router's status page. Give it to your friend.

Keep port 22101. We haven't checked how a player enters another port in the game.

## Check that it works

Ask a friend outside your home to join by your public address. A test from inside your own network doesn't tell you.

If it fails, compare your router's status page with what a "what is my address" website shows. If they differ, your
internet provider shares one public address among several homes, and forwarding can't work. Ask the provider for a
public address of your own.

## Related

- [Public or private](public-or-private.md)
- [Troubleshooting](troubleshooting.md#a-friend-gets-no-answer)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
