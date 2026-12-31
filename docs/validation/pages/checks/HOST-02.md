# HOST-02: Ports answer alike until the port is taken, where ours stops with an error by the owner's choice. That the server shows in the browser's list on a port of its own and after a restart is not shown yet.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Bind default and custom port, restart immediately, repeat with port occupied

**It passes when:** Verify address, listing and clean failure without a phantom second server

## Proof

tools/stock_host.py --scene ports, three pairs (ports4 to ports6), and the default port 22101 in the defaults runs: both answer on the port they are given, not after being ended, and again when started at once (ours in 1 s, the original in 8 to 10). With the port held by another program ours ends with exit code 1; the original stays running, holds some other port and answers nothing on the one asked for. Different on purpose, approved by the owner on 2026-12-30 (DIFF-33): a fault of the original is not copied. Our part run again on 48482009 (30 December, tools/host_ports.py, Windows on loopback, Linux cut off from any network, bound to loopback and to every address): on its own port 22101 and on a given one it answers, not once ended, again when started at once, and with the port taken ends with exit code 1; tests/test_server_door.c holds the exit code. The original's part stands from 880e766 Reopened 30 December on review: the check also asks for the listing. The runs query a known loopback address directly; no run shows the browser's list with the server on a port of its own or after a restart, on either server. To do: stock client's LAN list, default and own port, after a restart, three pairs.

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 48482009

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ports4"></a>ports4<br><a id="run-ports5"></a>ports5<br><a id="run-ports6"></a>ports6 | 2026-12-28 | custom port, restart at once, port taken |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 880e766 | Different | ours exits 1 with the port taken, the original runs on unheard |
