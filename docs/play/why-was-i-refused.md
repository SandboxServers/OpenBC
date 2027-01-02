# Why was I refused?

You tried to join and didn't get in, or you were put out of a game: find what your screen said, then fix that.

## Find what you saw

| Your screen | Go to |
|---|---|
| A file or folder is named | [A file differs](#the-message-names-a-file-or-folder) |
| Wrong password | [Password](#the-password-is-wrong) |
| The server is full | [Full](#the-server-is-full) |
| You're banned | [Banned](#youre-banned) |
| The version is wrong | [Version](#the-game-version-is-wrong) |
| Nothing, or your search finds no game | [No answer](#theres-no-answer-at-all) |
| You wait and then the game drops you | [Waiting for a round](#nothing-happens-after-a-round) |
| You were in and were put out | [Put out](#you-were-put-out-of-a-game) |
| You're in, but others don't see your ship | [My friend can't see my ship](friend-cant-see-my-ship.md) |

![The checks in order: ban, password, free seat, result showing, game files, then your ship. A wait resumes when the round starts or ends after about 46 seconds; a ship the server won't accept gives no message.](images/join-checks.drawio.svg)

The server checks, in this order: ban, password, a free seat, then your game files. If a round's result is showing, you
wait, and carry on when the next round starts or are dropped after about 46 seconds. Only then do you choose a ship,
which the server checks too. A ship it won't accept gives you no message: you see it, and your friend doesn't.

## The message names a file or folder

One of your game files differs from what the server expects, or a ship hardpoint file is missing. This is usually a
mod: you play with one and the server doesn't, or the server plays with one and you don't.

Your game goes back to its menu and shows, for example:

> Disconnected: File version mismatch. scripts/ships/Akira.pyc

It names the first file that differs, not the mod.

**Fix, if the server plays the plain game:** put back the stock file, for example by reinstalling the game without the
mod. Extra files that you added don't cause a refusal.

**Fix, if the server plays with a mod:** see the next section, or ask the host which mod and version it is.

### The server plays with BC Remastered

You need the same version as the server. OpenBC has only been tried with **BC Remastered 1.2.3**
([what works](../modding/remastered.md)); ask the host which version the server has. With the plain game, or with
Remastered in another version, you can be refused.

1. Make a copy of your game folder, a complete installation such as GOG's, so that you keep the plain game for other
   servers.
2. Get Bridge Commander: Remastered from its maker's page on Nexus Mods, ModDB or GameFront. Look for the host's version
   number in the file's name.
3. Install it into the copy as its own instructions say, and start the game from there. Play in full screen: in a window,
   the mod can [stop your game when a round ends](unusual-behaviour.md#the-original-does-this-too).
4. If the game shows **Retry** or **Quit Game** while it loads, see
   [before you try](../modding/remastered.md#before-you-try).
5. Still refused? Then another mod in that folder may have changed the file that is named. Start again with a fresh copy
   and only Remastered in it.

**The game closes a few seconds after it starts?** We saw this with BC Remastered at 1920x1080 on two PCs, every time on
the one we tested further. It happens as the first film starts. Open `options.cfg` in the game's folder and set
`Display Width|1280` and `Display Height|720`. With that it started, both times we tried. It doesn't happen on every PC. To keep 1920x1080,
see [the Remastered page](../modding/remastered.md#before-you-try).

Only the game's two start-up scripts and its ship, menu and multiplayer scripts are compared. Getting in therefore doesn't
prove that all your files are the same.

The original server can offer you its own copy of a changed multiplayer script. This server has no game files to
send, so it refuses instead.

## The password is wrong

**Fix:** ask the host for the password. Capital and small letters A to Z count as the same.

## The server is full

A server has room for eight players unless the host set another number, up to 16. A player who just left can still count for a
moment. If your game crashed or lost the connection and you come straight back, the server may hold your old seat until
it has heard nothing from it for 45 seconds.

**Fix:** wait until someone leaves, then try again.

## You're banned

The host listed your address. The server checks the address your game connects from and the one your game reports.

**Fix:** only the host can lift a ban.

## The game version is wrong

The server expects Bridge Commander 1.1. Your game says:

> Your version of the game is different than the host's version: 60

The original server refuses in the same way. We tried this by changing what a 1.1 game reports, not with a second
version of the game ([JOIN-19](../validation/pages/checks/JOIN-19.md)).

**Fix:** install version 1.1.

## There's no answer at all

Your game finds nothing, or gives up after a while.

- **Wrong address, or the server isn't running:** check both with the host.
- **The host's firewall or router blocks the server:** the host has to let UDP traffic through on the game port,
  which is 22101 unless the host changed it.
  Joining by address reaches port 22101 only.
- **A local network search finds nothing:** you and the server have to be on the same network, and the host can turn
  local search off. Join by address instead.

## Nothing happens after a round

If you join while the results of a round are showing, you wait and come in with the next round. If the next round
doesn't start within about 45 seconds, your game is disconnected.

**Fix:** try again. If it keeps happening, ask the host whether the server starts new rounds by itself.

## You were put out of a game

| What happened | Why | What to do |
|---|---|---|
| Removed by the host | The host removed you. | Ask the host. |
| Removed by the host as soon as you flew | Your ship's figures, such as shields or engines, don't match the server's. The original server does the same. | Remove the mod that changes your ship. |
| Connection lost | The server heard nothing from your game for 45 seconds. | Check your network, then join again. |

## Related

- [Join a server](join-a-server.md)
- [Compatibility](compatibility.md)

*Applies to the main branch. There are no releases yet.*
