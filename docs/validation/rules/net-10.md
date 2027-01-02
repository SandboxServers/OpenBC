# NET-10: the server stops, fixed 2 January 2027 before the runs

- Runs: scenes `netstopplay`, `netstopchoosing`, `netstopresults`, each with no loss and with 30 % loss both ways,
  three pairs each, tapped, main. A run whose client was lost to the loss before the stop step is flown again and said.
- Read per client: whether the game says the server is gone, and how long after the step began; in the tap, the
  server's 0x05: how often it is sent, the gaps between, whether the client's acknowledgement stops it, and its number
  (the next in the sequence of that kind).
- Match without loss: every client leaves within 5 s on both, each of ours' three times within the original's range
  widened by 2 s; the goodbye once acknowledged is not sent again on either, but for repeats already on the way (1 s).
- Match with loss: every client that leaves within 20 s on the original leaves within 20 s on ours; the repeats are
  0.5 s apart (within 0.2 s on the median) and end by 15 s on both.

## Amended 2 January 2027, before a second set of runs with loss

The first set (msg net10-loss) does not count: the clause on repeats 0.5 s apart was wrong for both servers, whose
goodbyes follow the ordinary resend schedule. It is replaced; the rest stands.

- Runs: the three scenes with 30 % loss, three pairs each, flown after this was committed.
- Per client, the k-th gap between goodbyes is k seconds (within 0.3 s) on both servers, and the last goodbye is no
  later than 15.3 s after the first.

## Added 2 January 2027 at evidence engineering's reading, before the runs that are judged

Only runs flown after this was committed are judged, with and without loss.

- Both: a goodbye has the next sequence number of its kind to that player, one more than the last the server sent
  them in that sequence before it.
- With loss: once an acknowledgement of the goodbye has got through to the server, no goodbye to that player leaves
  more than 1 s later.

## The drawn set, fixed 2 January 2027 before its runs

The runs judged are drawn, on build 8cdd6456 (ours mended to pass on a leaver while stopping), three pairs a scene without
loss and three with 30 % loss. All the clauses above, and one more:

- When a player's own goodbye reaches the server while the other has not answered yet, the server tells the other
  that this one has left, on both servers; where both have answered, neither is told.
