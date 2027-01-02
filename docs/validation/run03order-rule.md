# RUN-03, the repair order turned round: the rule, written before the first flight

Scene `run03order`, build d93e8ea4, undrawn, one game. Six systems are put to 800 points, the impulse engines last,
then the engines are moved up the repair queue five times. The systems are read every 20 s. Three runs per server.

The reorder shows if, on the original, the engines are working before a system hurt earlier. Ours passes if the systems
come back in the original's order, each within 20 s (one reading) of it.

After the first three pairs: our server's host command does not take the group name "Torpedoes", so ours had five
systems hurt and the original six. The group is left out and the pairs are flown again: five systems on both.
