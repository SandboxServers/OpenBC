# NET-01: connect, acknowledgements and a quiet line, fixed 2 January 2027 before the runs

How messages are packed into datagrams was measured before (31 December). This reads the rest.

- Runs: scene `netidle`, three pairs, tapped, main. One original client, no loss.
- Connect: the messages that are not acknowledgements, from the client's first packet to the server's first 5 s, each
  direction on its own, in order: transport type, and for a game message its first byte and length. Match: the same
  lists, but for what a row of checks.csv already names as ours on purpose.
- Acknowledgements: every reliable message of the client is looked up in the server's packets: whether it was
  acknowledged, how often, and after how long. Match: all acknowledged on both, the same number of times, and each of
  ours' three medians inside the original's range widened by 0.1 s on both ends.
- Quiet line: from 15 s after the self-destruct step began to the end, the server's packets to the player: which kinds,
  and the gaps between packets. Match: the same kinds, ours' median gap within 0.5 s of the original's, and ours'
  longest gap no more than 0.5 s above the original's longest in any run. The same for the client's own packets, to
  show both runs had the same quiet.
- One not matching leaves the check Different with the numbers. Clock sync is not read here.
