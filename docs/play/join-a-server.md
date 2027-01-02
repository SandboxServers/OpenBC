# Join a server

You join an OpenBC server with your own game, the same way you join any Bridge Commander multiplayer game. There's
nothing to install.

## Prerequisites

- Bridge Commander 1.1.
- Unchanged game scripts. The server checks some of them before it lets you in. See
  [Compatibility](compatibility.md#mods).
- On the internet: the server's address, from the host. On a local network you can search for it instead.
- The password, if the host set one.

A host can send you all of this in one message; see [Send a friend an invitation](../start/invite.md).

## Join

1. In the game's multiplayer menu, choose to join a game.
2. Enter your player name. If someone in the game already has it, the server adds a number to yours.
3. If the server has a password, enter it. Capital and small letters A to Z count as the same.
4. Find the server in one of these ways:
   - **Local network:** choose LAN, search, and pick the game.
   - **Internet, by address:** enter the address the host gave you, without a port behind it. The game always uses port
     22101; a server on another port is found by search or in the list only.
   - **Internet, from the list:** choose the internet list and pick the game. The server announces itself to public
     master servers unless the host turns that off. We haven't tried this list with the stock game yet, so if the
     game isn't there, join by address.
5. In a team game, choose a team. Then choose your ship.

**On a BC Remastered server, play in full screen.** In a window your game can stand still for good when a round ends:
[why](unusual-behaviour.md#the-original-does-this-too).

If you accept a newer copy of [a server's file](long-battles-file.md) while your game is running, quit the game and start
it again. Until then, systems such as Starbase 12 or Vesuvi can be missing under **Set Course**, and the chat may say so.

## Check that it works

Seeing your own ship isn't enough: your game shows it before the server has accepted it. You're in when another
player can see it too. Ask them to target you, read back your ship's class and watch you turn. Then do the same for
them. If either ship is missing, see [My friend can't see my ship](friend-cant-see-my-ship.md).

## Leave and come back

You can come back after a few seconds. Within the same round, the server remembers your score by your player name, so
use exactly the same name. See [Leave, reconnect or change ships](return.md).

## Related

- [Your first shared round](first-round.md)
- [Why was I refused?](why-was-i-refused.md)
- [Differences from the original server](differences-from-the-original.md)

*Applies to the main branch. There are no releases yet.*
