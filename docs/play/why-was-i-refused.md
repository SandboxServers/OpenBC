# Why was I refused?

You tried to join and didn't get in, or you were put out of a game. Find what you saw below. The causes are listed
with the most likely first.

![Banned, password, free seat, round over and game files, each with what you're told if it fails.](images/join-checks.drawio.svg)

## The message names a file or folder

One of your game files differs from what the server expects, or a ship hardpoint file is missing. This is usually a
mod.

**Fix:** put back the stock file, for example by reinstalling the game without the mod. Extra files that you added
don't cause a refusal.

The original server can offer you its own copy of a changed multiplayer script. This server has no game files to
send, so it refuses instead.

## The password is wrong

**Fix:** ask the host for the password. Capital and small letters A to Z count as the same.

## The server is full

A server has room for eight players at most, and the host can set fewer.

**Fix:** wait until someone leaves, then try again.

## Nothing happens after a round

If you join while the results of a round are showing, you wait and come in with the next round. If the next round
doesn't start within about 45 seconds, your game is disconnected.

**Fix:** try again. If it keeps happening, ask the host whether the server starts new rounds by itself.

## You're banned

The host listed your address. The server checks the address your game connects from and the one your game reports.

**Fix:** only the host can lift a ban.

## The game version is wrong

The server expects Bridge Commander 1.1. We haven't tried joining with another version.

**Fix:** install version 1.1.

## There's no answer at all

Your game finds nothing, or gives up after a while.

- **Wrong address, or the server isn't running:** check both with the host.
- **The host's firewall or router blocks the server:** the host has to let UDP traffic through on the game port,
  which is 22101 unless the host changed it.
- **A local network search finds nothing:** you and the server have to be on the same network, and the host can turn
  local search off. Join by address instead.

## You were put out of a game

| What happened | Why | What to do |
|---|---|---|
| Removed by the host | The host removed you. | Ask the host. |
| Removed by the host as soon as you flew | Your ship's figures, such as shields or engines, don't match the server's. The original server does the same. | Remove the mod that changes your ship. |
| Connection lost | The server heard nothing from your game for 45 seconds. | Check your network, then join again. |

## Related

- [Join a server](join-a-server.md)
- [Compatibility](compatibility.md)

Got in, but nobody can see you? See [My friend can't see my ship](friend-cant-see-my-ship.md).

*Applies to the main branch. There are no releases yet.*
