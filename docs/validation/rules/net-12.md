# NET-12: the repair and explosion events, fixed 2 January 2027 before the runs

- Runs: scene `net12`, three pairs, tapped, main. Runs read before do not count.
- Read: every 0x06 either server sends, per step: receiver, reliability, length, class, event number, source, destination
  and the further fields, and how many copies each receiver gets. Object numbers are compared by what they name.
- All four events have to be seen on both servers: 0x8000df (added), 0x800074 (repaired), 0x800075 (not repairable),
  0x80004e (the ship explodes). One not seen leaves the check open for it.
- Event 0x800015 is ours on purpose (DIFF-17).
- Match: in every step, the same messages with the same number of copies to each receiver. A difference in all three
  pairs or in one is a difference; the check is then Different, with the step and the count.
