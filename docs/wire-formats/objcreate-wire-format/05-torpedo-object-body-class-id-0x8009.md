# Torpedo Object Body (class_id = 0x8009)


Torpedoes use the same `species_type` byte at the start of their body, but the value indexes into the `SpeciesToTorp` table instead. A torpedo that is on its way when a player joins is sent to that player as an object, with its position, rotation, velocity, target and aim: [a torpedo in flight](../../protocol/objects.md#a-torpedo-in-flight). A shot fired while a player is in the game travels in the fire messages (0x19 TorpedoFire, 0x1A PulseFire).

