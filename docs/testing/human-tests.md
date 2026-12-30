# Run a witnessed internet test

Two people on two lines play, and each writes down what their own screen showed. This checks what the lab can't: real
routers, real delay and what a player notices.

This is a procedure we propose. It has no grader, and it is not a way to close a check on its own unless the record
says what was compared and how.

## Before

1. Ask each person. Say what you record (the server's log holds addresses, names and chat), who sees it and when you
   delete it. Somebody who says no doesn't play in a recorded game.
2. Note the server's commit, the settings, the game mode, the star system and each ship.
3. Start the server with `-v`. To keep what players send, add `--record <file>`; to keep ship tracks, add
   `--track <file>`.
4. Agree on a way to mark a moment, such as a chat line.

## Play

1. Both join and pick a ship. Each says what they see.
2. **The turn check.** One ship turns. The other player says whether they see it turn. Then swap.
3. Each selects the other ship, fires once, and says what changed on their screen.
4. For anything odd, type the marker in chat and write down, on your own: the time on your own clock, what you did,
   what you saw.

A name in the player list doesn't mean the other player sees a ship. Record the two views apart, and don't compare
notes until both are written.

## Line up the times

The server's log counts from the server's start, and each person has their own clock. Use the marker lines in the log
to tie them together. See [Time alignment and missing observations](clocks.md).

## Debrief

For each incident, write what each person saw, what the log says, and what you still don't know. A difference from the
original needs the same steps [on both servers](compare-with-the-original.md) before you call it one.

## Before you share anything

Remove addresses, names and chat from every file, and passwords from the settings. Screenshots of the game don't go in
the repository. See [Privacy and telemetry](../host/privacy-and-telemetry.md) and
[Report a bug](../host/report-a-bug.md).

*Applies to: openbc-server on the main branch.*
