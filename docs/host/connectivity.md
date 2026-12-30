# Locate a failed join

A join has six steps. Test them one at a time, in order; the first one that fails tells you where to look. A step that
works says nothing about the next.

| Step | How to test it | It shows | It doesn't show |
|---|---|---|---|
| 1. The server runs | The [three startup lines](quickstart-linux.md#check-that-it-works) | It has its port and files. | That anyone can reach it. |
| 2. It's found | The game's LAN search; or look yourself up in the internet list | This player's search reaches it. | That joining works. |
| 3. Direct join | The player enters your address. `Player connected from` appears. | Packets get through, both password and ban checks passed, a seat was free. | That the files are accepted. |
| 4. Admission | `reached LOBBY state`, and the player sees the team or ship screen | The file check passed. | That a ship will be accepted. |
| 5. Ship creation | `ship initialized:` with the class | The server took the ship. | That others see it. |
| 6. Replication | Another player targets the ship, names its class and watches it turn | The two of you share the game. | The same for a third player, or a later joiner. |

"Replication" means that what happens on one player's screen reaches the others.

## When a step fails

- **Step 1:** [The server doesn't start](troubleshooting.md#the-server-doesnt-start).
- **Step 2:** go on to step 3. Search and direct join can fail on their own.
- **Step 3:** no `Player connected from` means nothing arrived, or the request was turned away with a
  `Turning a connect away` or `Server full` line. With no line at all, check the address, then the
  [firewall and router](router-ports-firewall.md).
- **Step 4:** [A friend is refused](troubleshooting.md#a-friend-is-refused).
- **Step 5 or 6:** [My friend can't see my ship](../play/friend-cant-see-my-ship.md).

## Test without the game

From another PC that has Python and the source, you can ask the server about itself:

```bash
python3 tools/gs_query.py <address>
```

An answer to the `\status\` query shows that the game port is reachable from there. Skip its broadcast tests and its
"missing fields" warnings; they aren't about your network.

On Linux, a [bot](../reference/command-line-options.md#openbc-bot) goes through steps 3 to 5:

```bash
make bot
./build/openbc-bot --join <address> --duration 10
```

Run it from the source folder. A bot has no password option, and it isn't a stock game: finish with step 6 by two
people.

## Related

- [Read the log](read-the-log.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux. The query and the bot were tried on one
PC, not across a network.*
