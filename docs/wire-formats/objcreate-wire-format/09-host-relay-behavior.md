# Host Relay Behavior


When the host processes an ObjCreate/ObjCreateTeam from a client, the original game relays the message unchanged to every other connected player.

The host iterates over all 16 possible player slots and sends to each connected peer that is neither the original sender nor the host itself.

Our server differs: it drops a create that is not sound, sets the third byte to the sender's player number, holds the ship back from players who are still loading (they get it after their MissionInit), and then sends `0x1D` to everyone in game. See [what the server checks](../../protocol/objects.md#what-the-server-checks).

