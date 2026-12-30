# TRACT-05: In the stock game a player in multiplayer cannot push with a tractor beam: the beam only tows.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-05

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Push against opposing thrust and through maximum reach

**It passes when:** Compare displacement, direction, loss of contact and break time

## Proof

A stock player can only tow. Read, not flown: TractorBeamSystem starts in mode 1 (tow) and StopFiring puts it back (TractorBeamSystem.cpp); the tactical panel has one Tractor toggle (TacWeaponsCtrl.cpp); the mode travels only in the object's net state at its creation, so a client's own new ship carries tow (WriteNetState/ReadNetState). SetMode is called only by AI firing (OptimizedFireScript.cpp, AI/Preprocessors.py FireScript with AddTractorBeam) and the docking step, which only runs in a docking mode (TractorBeamProjector.cpp). Followed all imports from Multiplayer/Episode Mission1, 2, 3 and 5, the multiplayer game and menu scripts and Autoexec (418 modules): no SetMode but FireScript's, no AddTractorBeam call, not AI/Compound/TractorDockTargets nor the E2M1 and E6M2 campaign missions. The only computer ship, Mission5's starbase (StarbaseAI.py, AI/Compound/StarbaseAttack.py, AI/PlainAI/StarbaseAttack.py), has no tractor beam (ships/Hardpoints/fedstarbase.py). A mod may set pull, push, hold or docking: our server must then follow the mode it is told. Of the two mods looked at (by their scripts, none flown): neither offers a player another mode; Remastered Mission4 receives a message (195) that sets one, with no sender found; our server does not host that mission yet

**Test or tool:** tools/stock_controls.py
