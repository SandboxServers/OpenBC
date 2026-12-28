# 7. Per-Ship Serialization Lists


For each ship, the table shows the serialization list after the linking pass removes children. The **List Index** column is the `start_index` value used in the wire protocol. The **Bytes** column shows bytes written per WriteState call for a **remote ship** (Powered subsystems include the power data bit + byte).

### Federation

#### Sovereign (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Sensor Array | Powered | 0 | 3 |
| 3 | Warp Core | Power | 0 | 3 |
| 4 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 5 | Torpedoes | Powered | 6 (Fwd 1-4, Aft 1-2) | 9 |
| 6 | Repair | Powered | 0 | 3 |
| 7 | Phasers | Powered | 8 (Ventral 1-4, Dorsal 1-4) | 11 |
| 8 | Tractors | Powered | 4 (Aft 1-2, Fwd 1-2) | 7 |
| 9 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 10 | Bridge | Base | 0 | 1 |

Full cycle (remote): ~49 bytes over ~7 ticks (~700ms)

#### Galaxy (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Warp Core | Power | 0 | 3 |
| 2 | Shield Generator | Base | 0 | 1 |
| 3 | Sensor Array | Powered | 0 | 3 |
| 4 | Torpedoes | Powered | 6 (Fwd 1-4, Aft 1-2) | 9 |
| 5 | Phasers | Powered | 8 (Ventral 1-4, Dorsal 1-4) | 11 |
| 6 | Impulse Engines | Powered | 3 (Port, Star, Center) | 6 |
| 7 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 8 | Tractors | Powered | 4 (Aft 1-2, Fwd 1-2) | 7 |
| 9 | Bridge | Base | 0 | 1 |
| 10 | Engineering | Powered | 0 | 3 |

#### Nebula (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Sensor Array | Powered | 0 | 3 |
| 3 | Warp Core | Power | 0 | 3 |
| 4 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 5 | Phasers | Powered | 8 (Ventral 1-4, Dorsal 1-4) | 11 |
| 6 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Torpedoes | Powered | 6 (Fwd 1-4, Aft 1-2) | 9 |
| 8 | Repair | Powered | 0 | 3 |
| 9 | Tractors | Powered | 2 (Aft, Fwd) | 5 |
| 10 | Bridge | Base | 0 | 1 |

#### Akira (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Sensor Array | Powered | 0 | 3 |
| 3 | Warp Core | Power | 0 | 3 |
| 4 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 5 | Phasers | Powered | 8 (Ventral 1-4, Dorsal 1-4) | 11 |
| 6 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Torpedoes | Powered | 6 (Fwd 1-4, Aft 1-2) | 9 |
| 8 | Engineering | Powered | 0 | 3 |
| 9 | Tractors | Powered | 2 (Fwd, Aft) | 5 |
| 10 | Bridge | Base | 0 | 1 |

#### Ambassador (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Sensor Array | Powered | 0 | 3 |
| 3 | Warp Core | Power | 0 | 3 |
| 4 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 5 | Phasers | Powered | 8 (Ventral 1-3, Dorsal 1-3, Aft 1-2) | 11 |
| 6 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Torpedoes | Powered | 4 (Fwd 1-2, Aft 1-2) | 7 |
| 8 | Engineering | Powered | 0 | 3 |
| 9 | Bridge | Base | 0 | 1 |
| 10 | Tractors | Powered | 2 (Fwd, Aft) | 5 |

#### Shuttle (9 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Sensor Array | Powered | 0 | 3 |
| 4 | Shield Generator | Base | 0 | 1 |
| 5 | Phasers | Powered | 1 (Phaser) | 4 |
| 6 | Repair | Powered | 0 | 3 |
| 7 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 8 | Tractors | Powered | 1 (Fwd Tractor) | 4 |

Full cycle: ~29 bytes over ~3-4 ticks

### Klingon

#### Vor'cha (12 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Disruptor Beams | Powered | 1 (Disruptor) | 4 |
| 4 | Disruptor Cannons | Powered | 2 (Port, Star Cannon) | 5 |
| 5 | Torpedoes | Powered | 3 (Fwd 1-2, Aft) | 6 |
| 6 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 8 | Cloaking Device | Powered | 0 | 3 |
| 9 | Sensor Array | Powered | 0 | 3 |
| 10 | Repair System | Powered | 0 | 3 |
| 11 | Tractors | Powered | 2 (Aft, Fwd) | 5 |

Note: Two weapon systems — Disruptor Beams (WST_PHASER, idx 3) and Disruptor Cannons (WST_PULSE, idx 4).

#### Bird of Prey (10 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Disruptor Cannons | Powered | 2 (Port, Star Cannon) | 5 |
| 4 | Torpedoes | Powered | 1 (Fwd Torpedo) | 4 |
| 5 | Impulse Engines | Powered | 1 (Impulse Engine) | 4 |
| 6 | Warp Engines | Powered | 2 (Port, Star Warp) | 5 |
| 7 | Cloaking Device | Powered | 0 | 3 |
| 8 | Sensor Array | Powered | 0 | 3 |
| 9 | Engineering | Powered | 0 | 3 |

Note: No beam weapon system (only pulse cannons). No tractors, no bridge.

### Romulan

#### Warbird (13 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Power Plant | Power | 0 | 3 |
| 3 | Disruptor Beam | Powered | 1 (Disruptor) | 4 |
| 4 | Disruptor Cannons | Powered | 4 (Port 1-2, Star 1-2) | 7 |
| 5 | Torpedoes | Powered | 2 (Fwd, Aft) | 5 |
| 6 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 8 | Cloaking Device | Powered | 0 | 3 |
| 9 | Sensor Array | Powered | 0 | 3 |
| 10 | Engineering | Powered | 0 | 3 |
| 11 | Bridge | Base | 0 | 1 |
| 12 | Tractors | Powered | 2 (Aft, Fwd) | 5 |

Most complex ship (13 top-level entries = longest full cycle). Two weapon systems — Disruptor Beam (WST_PHASER) and Disruptor Cannons (WST_PULSE). "Power Plant" is the Romulan name for the reactor.

### Ferengi

#### Marauder (10 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Phasers | Powered | 1 (Ventral Phaser) | 4 |
| 4 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 5 | Warp Engines | Powered | 2 (Star, Port) | 5 |
| 6 | Tractors | Powered | 2 (Fwd, Aft) | 5 |
| 7 | Sensor Array | Powered | 0 | 3 |
| 8 | Repair Subsystem | Powered | 0 | 3 |
| 9 | Plasma Emitters | Powered | 2 (Port, Star Emitter) | 5 |

Two weapon systems — Phasers (WST_PHASER, idx 3) and Plasma Emitters (WST_PULSE, idx 9). No torpedoes.

### Cardassian

#### Galor (9 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Compressors | Powered | 4 (Fwd, Port, Star, Aft Beam) | 7 |
| 4 | Torpedoes | Powered | 1 (Fwd Torpedo) | 4 |
| 5 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 6 | Warp Engine | Powered | 1 (Warp Engine 1) | 4 |
| 7 | Repair Subsystem | Powered | 0 | 3 |
| 8 | Sensor Array | Powered | 0 | 3 |

Note: Single warp engine system with 1 child. No tractors. "Compressors" is the Cardassian phaser system name.

#### Keldon (10 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Shield Generator | Base | 0 | 1 |
| 2 | Warp Core | Power | 0 | 3 |
| 3 | Compressors | Powered | 4 (Fwd, Port, Star, Aft Beam) | 7 |
| 4 | Torpedoes | Powered | 2 (Fwd, Aft) | 5 |
| 5 | Impulse Engines | Powered | 4 (Engine 1-4) | 7 |
| 6 | Warp Engine | Powered | 1 (Warp Engine 1) | 4 |
| 7 | Sensor Array | Powered | 0 | 3 |
| 8 | Repair Subsystem | Powered | 0 | 3 |
| 9 | Tractors | Powered | 2 (Ventral, Dorsal) | 5 |

Note: 4 impulse engines (unique among stock ships). Single warp engine system with 1 child.

#### Cardassian Hybrid (11 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Warp Core | Power | 0 | 3 |
| 2 | Torpedoes | Powered | 3 (Torpedo 1-2, Aft) | 6 |
| 3 | Repair System | Powered | 0 | 3 |
| 4 | Shield Generator | Base | 0 | 1 |
| 5 | Sensor Array | Powered | 0 | 3 |
| 6 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Warp Engines | Powered | 3 (Port, Star, Center) | 6 |
| 8 | Beams | Powered | 7 (Fwd Compressor, Fwd 1-2, Ventral 1-2, Dorsal 1-2) | 10 |
| 9 | Disruptor Cannons | Powered | 1 (Cannon) | 4 |
| 10 | Tractors | Powered | 2 (Fwd, Aft) | 5 |

Two weapon systems — Beams (WST_PHASER, idx 8) and Disruptor Cannons (WST_PULSE, idx 9). 3 warp engine children (unique: has Center Warp).

### Kessok

#### Kessok Heavy (10 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Warp Core | Power | 0 | 3 |
| 2 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 3 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 4 | Positron Beams | Powered | 8 (Fwd 1-4, Ventral 1-2, Dorsal 1-2) | 11 |
| 5 | Torpedoes | Powered | 2 (Tube 1-2) | 5 |
| 6 | Repair System | Powered | 0 | 3 |
| 7 | Shield Generator | Base | 0 | 1 |
| 8 | Sensor Array | Powered | 0 | 3 |
| 9 | Cloaking Device | Powered | 0 | 3 |

"Positron Beams" is the Kessok phaser system name (WST_PHASER type, 8 children).

#### Kessok Light (10 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Warp Core | Power | 0 | 3 |
| 2 | Torpedoes | Powered | 1 (Torpedo) | 4 |
| 3 | Repair System | Powered | 0 | 3 |
| 4 | Shield Generator | Base | 0 | 1 |
| 5 | Sensor Array | Powered | 0 | 3 |
| 6 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 7 | Warp Engines | Powered | 2 (Port, Star) | 5 |
| 8 | Beams | Powered | 8 (Fwd 1-2, Port 1-2, Star 1-2, Aft 1-2) | 11 |
| 9 | Cloaking Device | Powered | 0 | 3 |

### Civilian

#### Cardassian Freighter (8 top-level)

| Idx | Subsystem | Format | Children | Bytes |
|-----|-----------|--------|----------|-------|
| 0 | Hull | Base | 0 | 1 |
| 1 | Impulse Engines | Powered | 2 (Port, Star) | 5 |
| 2 | Warp Engines | Powered | 1 (Warp) | 4 |
| 3 | Engineering | Powered | 0 | 3 |
| 4 | Tractors | Powered | 1 (Tractor Beam) | 4 |
| 5 | Sensor Array | Powered | 0 | 3 |
| 6 | Shield Generator | Base | 0 | 1 |
| 7 | Warp Core | Power | 0 | 3 |

Simplest ship: no weapons, no bridge. Full cycle: ~24 bytes over ~3 ticks.

### Order of the Children, and Part Numbers

The health of the children is written in this order. The number is the part number: the
object ID of a part is the ship's object ID plus this number (the
[staged fights guide](../../guides/staged-fights.md) tells how they were read from the
running game). Events and weapon messages name parts by it, and an original game stops
with an error when a TorpedoFire names a part that is not one of the ship's tubes. The
numbers are in each ship's `serialization.json`.

#### Sovereign

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Sensor Array 3 |  |
| Warp Core 4 |  |
| Impulse Engines 5 | Port Impulse 21, Starboard Impulse 22 |
| Torpedoes 6 | Forward Torpedo 1 7, Forward Torpedo 2 8, Forward Torpedo 3 9, Forward Torpedo 4 10, Aft Torpedo 1 11, Aft Torpedo 2 12 |
| Repair 25 |  |
| Phasers 26 | Ventral Phaser 1 13, Ventral Phaser 2 14, Ventral Phaser 3 15, Ventral Phaser 4 16, Dorsal Phaser 1 17, Dorsal Phaser 2 18, Dorsal Phaser 3 19, Dorsal Phaser 4 20 |
| Tractors 27 | Aft Tractor 1 30, Aft Tractor 2 31, Forward Tractor 1 32, Forward Tractor 2 33 |
| Warp Engines 28 | Port Warp 23, Starboard Warp 24 |
| Bridge 29 |  |

#### Galaxy

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Warp Core 2 |  |
| Shield Generator 3 |  |
| Sensor Array 4 |  |
| Torpedoes 5 | Forward Torpedo 1 6, Forward Torpedo 2 7, Forward Torpedo 3 8, Forward Torpedo 4 9, Aft Torpedo 1 10, Aft Torpedo 2 11 |
| Phasers 12 | Ventral Phaser 1 13, Ventral Phaser 2 14, Ventral Phaser 3 15, Ventral Phaser 4 16, Dorsal Phaser 1 17, Dorsal Phaser 2 18, Dorsal Phaser 3 19, Dorsal Phaser 4 20 |
| Impulse Engines 21 | Port Impulse 22, Starboard Impulse 23, Center Impulse 24 |
| Warp Engines 25 | Port Warp 26, Starboard Warp 27 |
| Tractors 28 | Aft Tractor 2 29, Aft Tractor 1 30, Forward Tractor 1 33, Forward Tractor 2 34 |
| Bridge 31 |  |
| Engineering 32 |  |

#### Nebula

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Sensor Array 3 |  |
| Warp Core 4 |  |
| Impulse Engines 5 | Port Impulse 17, Starboard Impulse 18 |
| Phasers 6 | Ventral Phaser 1 9, Ventral Phaser 2 10, Ventral Phaser 3 11, Ventral Phaser 4 12, Dorsal Phaser 1 13, Dorsal Phaser 2 14, Dorsal Phaser 3 15, Dorsal Phaser 4 16 |
| Warp Engines 7 | Port Warp 19, Starboard Warp 20 |
| Torpedoes 8 | Forward Torp 1 21, Forward Torp 2 22, Forward Torp 3 23, Forward Torp 4 24, Aft Torp 1 25, Aft Torp 2 26 |
| Repair 27 |  |
| Tractors 28 | Aft Tractor 30, Forward Tractor 31 |
| Bridge 29 |  |

#### Akira

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Sensor Array 3 |  |
| Warp Core 4 |  |
| Impulse Engines 5 | Port Impulse 9, Starboard Impulse 10 |
| Phasers 6 | Ventral Phaser 1 20, Ventral Phaser 2 21, Ventral Phaser 3 22, Ventral Phaser 4 23, Dorsal Phaser 1 24, Dorsal Phaser 2 25, Dorsal Phaser 3 26, Dorsal Phaser 4 27 |
| Warp Engines 7 | Port Warp 11, Starboard Warp 12 |
| Torpedoes 8 | Forward Torp 1 14, Forward Torp 2 15, Aft Torp 1 16, Forward Torp 3 17, Forward Torp 4 18, Aft Torp 2 19 |
| Engineering 13 |  |
| Tractors 28 | Forward Tractor 29, Aft Tractor 30 |
| Bridge 31 |  |

#### Ambassador

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Sensor Array 3 |  |
| Warp Core 4 |  |
| Impulse Engines 5 | Port Impulse 16, Starboard Impulse 17 |
| Phasers 6 | Ventral Phaser 1 9, Ventral Phaser 2 10, Ventral Phaser 3 11, Dorsal Phaser 1 25, Dorsal Phaser 2 26, Dorsal Phaser 3 27, Aft Phaser 1 28, Aft Phaser 2 29 |
| Warp Engines 7 | Port Warp 18, Starboard Warp 19 |
| Torpedoes 8 | Forward Torpedo 1 12, Forward Torpedo 2 13, Aft Torpedo 1 14, Aft Torpedo 2 15 |
| Engineering 20 |  |
| Bridge 21 |  |
| Tractors 22 | Forward Tractor 23, Aft Tractor 24 |

#### Shuttle

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Impulse Engines 2 | Port Impulse 8, Starboard Impulse 9 |
| Warp Core 3 |  |
| Sensor Array 4 |  |
| Shield Generator 5 |  |
| Phasers 6 | Phaser 7 |
| Repair 10 |  |
| Warp Engines 11 | Port Warp 12, Starboard Warp 13 |
| Tractors 14 | Forward Tractor 15 |

#### Vor'cha

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Warp Core 3 |  |
| Disruptor Beams 4 | Disruptor 5 |
| Disruptor Cannons 6 | Port Cannon 7, Star Cannon 8 |
| Torpedoes 9 | Fwd Torpedo 1 10, Fwd Torpedo 2 11, Aft Torpedo 12 |
| Impulse Engines 13 | Port Impulse 14, Starboard Impulse 15 |
| Warp Engines 16 | Port Warp 17, Starboard Warp 18 |
| Cloaking Device 19 |  |
| Sensor Array 20 |  |
| Repair System 21 |  |
| Tractors 22 | Aft Tractor 23, Forward Tractor 24 |

#### Bird of Prey

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Warp Core 3 |  |
| Disruptor Cannons 4 | Port Cannon 5, Star Cannon 6 |
| Torpedoes 7 | Fwd Torpedo 8 |
| Impulse Engines 9 | Impulse Engine 10 |
| Warp Engines 11 | Port Warp 12, Starboard Warp 13 |
| Cloaking Device 14 |  |
| Sensor Array 15 |  |
| Engineering 16 |  |

#### Warbird

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Power Plant 3 |  |
| Disruptor Beam 4 | Disruptor 5 |
| Disruptor Cannons 6 | Port Cannon 1 7, Port Cannon 2 8, Star Cannon 1 9, Star Cannon 2 10 |
| Torpedoes 11 | Forward Torpedo 12, Aft Torpedo 13 |
| Impulse Engines 14 | Port Impulse 15, Starboard Impulse 16 |
| Warp Engines 17 | Port Warp 18, Starboard Warp 19 |
| Cloaking Device 20 |  |
| Sensor Array 21 |  |
| Engineering 22 |  |
| Bridge 23 |  |
| Tractors 24 | Aft Tractor 25, Forward Tractor 26 |

#### Marauder

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Warp Core 3 |  |
| Phasers 4 | Ventral Phaser 14 |
| Impulse Engines 5 | Port Impulse 6, Starboard Impulse 7 |
| Warp Engines 8 | Star Warp 9, Port Warp 10 |
| Tractors 11 | Forward Tractor 18, Aft Tractor 19 |
| Sensor Array 12 |  |
| Repair Subsystem 13 |  |
| Plasma Emitters 15 | Port Emitter 16, Star Emitter 17 |

#### Galor

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Warp Core 3 |  |
| Compressors 4 | Forward Beam 5, Port Beam 6, Star Beam 7, Aft Beam 17 |
| Torpedoes 8 | Forward Torpedo 9 |
| Impulse Engines 10 | Port Impulse 11, Starboard Impulse 12 |
| Warp Engine 13 | Warp Engine 1 14 |
| Repair Subsystem 15 |  |
| Sensor Array 16 |  |

#### Keldon

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Shield Generator 2 |  |
| Warp Core 3 |  |
| Compressors 4 | Forward Beam 5, Port Beam 6, Star Beam 7, Aft Beam 22 |
| Torpedoes 8 | Forward Torpedo 9, Aft Torpedo 10 |
| Impulse Engines 11 | Impulse 1 12, Impulse 2 13, Impulse 3 14, Impulse 4 15 |
| Warp Engine 16 | Warp Engine 1 17 |
| Sensor Array 18 |  |
| Repair Subsystem 19 |  |
| Tractors 20 | Ventral Tractor 21, Dorsal Tractor 23 |

#### Cardassian Hybrid

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Warp Core 2 |  |
| Torpedoes 3 | Torpedo 1 24, Torpedo 2 25, Aft Torpedo 26 |
| Repair System 4 |  |
| Shield Generator 5 |  |
| Sensor Array 6 |  |
| Impulse Engines 7 | Port Impulse 8, Starboard Impulse 9 |
| Warp Engines 10 | Port Warp 11, Starboard Warp 12, Center Warp 13 |
| Beams 14 | Forward Compressor 15, Forward Beam 1 16, Forward Beam 2 17, Ventral Beam 1 18, Ventral Beam 2 19, Dorsal Beam 1 20, Dorsal Beam 2 21 |
| Disruptor Cannons 22 | Cannon 23 |
| Tractors 27 | Forward Tractor 28, Aft Tractor 29 |

#### Kessok Heavy

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Warp Core 2 |  |
| Impulse Engines 3 | Port Impulse 4, Starboard Impulse 5 |
| Warp Engines 6 | Port Warp 7, Starboard Warp 8 |
| Positron Beams 9 | Forward Beam 1 16, Forward Beam 2 17, Ventral Beam 1 18, Ventral Beam 2 19, Dorsal Beam 1 20, Dorsal Beam 2 21, Forward Beam 3 23, Forward Beam 4 24 |
| Torpedoes 10 | Torpedo Tube 1 11, Torpedo Tube 2 12 |
| Repair System 13 |  |
| Shield Generator 14 |  |
| Sensor Array 15 |  |
| Cloaking Device 22 |  |

#### Kessok Light

| System | Children in order |
|--------|-------------------|
| Hull 1 |  |
| Warp Core 2 |  |
| Torpedoes 3 | Torpedo 4 |
| Repair System 5 |  |
| Shield Generator 6 |  |
| Sensor Array 7 |  |
| Impulse Engines 8 | Port Impulse 9, Starboard Impulse 10 |
| Warp Engines 11 | Port Warp 12, Starboard Warp 13 |
| Beams 14 | Forward Beam 1 15, Forward Beam 2 16, Port Beam 1 17, Star Beam 1 18, Aft Beam 1 19, Aft Beam 2 20, Port Beam 2 22, Star Beam 2 23 |
| Cloaking Device 21 |  |

---
