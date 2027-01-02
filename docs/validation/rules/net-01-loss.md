# One acknowledgement against nine on a bad line, fixed 2 January 2027 before the runs

- Question: does ours, saying each acknowledgement once, drop a player or leave one waiting where the original does not.
- Runs: scene `netduel`, link `30 50 --lose 8` and `30 50 --lose 15`, six pairs each, tapped, on machine-b and machine-c
  (three pairs of each step on each), build 8856b4d8 against the original. No cut.
- Read per server and step: the share of the clients' reliable messages sent again; the longest wait from a message's
  first sending to the first acknowledgement that got through; messages never acknowledged through to the end; and
  drop-outs: a player gone from the list, or a game saying the server is lost, that no step of the scene asked for.
- The advice (keep ours) changes if ours has a drop-out at a step where the original has none in its six runs. A longer
  wait or more resends alone is reported and does not change it. A run whose player never got into the game is flown
  again and said.
