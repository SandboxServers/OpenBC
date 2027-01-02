# Overview


Opcodes 0x02 (ObjCreate) and 0x03 (ObjCreateTeam) create game objects — ships, torpedoes, stations and asteroids — on the machines that receive them. A player's client creates its own ship and sends `0x03` to the host; the host sends creates of its own objects and passes on the others. The only difference between the two is that `0x03` carries one more byte, the player number of the ship's owner. Our server's side of this is [object creation and verification](../../protocol/objects.md).

These messages are relayed: the host passes a create it receives on to every other player.

