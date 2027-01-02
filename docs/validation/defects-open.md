# AUDIT-07: the original's open defects, and the reference's disputed or incomplete functions

**In one line:** of the original's 63 marked defects, six were left open by AUDIT-03, plus two
defects found 2027-01-01 (a nebula value and a concurrent-rejoin stall); each is judged below for whether it reaches play on our server,
how we treat it, and which check covers it. The reference's own side — the functions it marks
`// PARKED` (67) or `// DRAFT` (5) at the pinned 778bb718 — is **not yet closed**: the 30 PARKED
visible in my local copy are all byte-fidelity/codegen notes, but that copy is the wrong revision
(30 PARKED, 0 DRAFT) and the 5 DRAFT marks are unread, so Part B is pending the pinned revision.

This closes [AUDIT-07](pages/checks/AUDIT-07.md), split from AUDIT-03 on 2026-12-28. The rule
for a row (from the check page): keep the **references**, any **contradictory traces**, the
**stock version**, the **outcome**, and an **explicit decision** for each item; anything that is
a real difference gets a **named check**. Harmful detail, if any, is held in
`B:/openbc/security/` and a row here says only that — there is none in this audit (every item is
either a defect of the *original* that we do not copy, a client-side matter, or already guarded
by merged work; none exposes an unfixed weakness of our server).

## Revisions read, and what I relied on

- **Defects list:** `docs/validation/original-defects.md` (the AUDIT-03 summary of the 63), read
  at `origin/main` 49bb8e65.
- **Function index:** `docs/validation/source-index.csv`, same revision; it states it was taken
  from the reference at decomp **778bb718**.
- **Reference source:** read the local copy at `B:/openbc/decomp-dbae32c` (src only; it has no
  git metadata locally, so its exact id is not confirmed from the tree). This is **not** the
  pinned 778bb718, and I did not fetch 778bb718 online (an operational hold, not a rule bar —
  `docs/contribute/clean-room.md` permits reading the reference at its named commit). It has only
  30 PARKED, 0 DRAFT and no `AGENTS.md`, against 67/5 at the pinned revision — so Part B needs
  778bb718 staged locally, or its PARKED+DRAFT marks supplied, before it can close (see the Part B
  blocker).
- **Reliance on the summary:** for all **63** defects I relied on `original-defects.md` for the
  original's behaviour and its traces (that re-derivation was AUDIT-03's work, not repeated
  here). For the **six** Open rows I additionally read **our own** code and, where noted, the
  local reference, to state our treatment. So: 63 taken from the summary; 6 of them also checked
  against our code.

## Part A — the six Open marked defects

The first six are the rows of `original-defects.md` whose "Ours" column says Open; rows 7 and 8 are
defects found 2027-01-01 — a nebula value (modded play) and a concurrent-rejoin stall (session
lifecycle) — recorded here at the orchestrator's request. Stock
version is BC 1.1 throughout (the reference is the 1.1 retail build, commit 778bb718).

| # | Defect (original) | Reference | Contradictory traces | Reaches play? / our treatment | Decision | Named check |
|---|---|---|---|---|---|---|
| 1 | The point where a shield is hit is off on a turned ship whose bounding box is not centred on it | ShipClass.cpp#L2084 | "Only moves the point of the hit, not which shield it is" — seen in effects only, no paired trace | Cosmetic, client-drawn. Our server chooses the shield from the **impact direction** (`bc_combat_shield_facing` → `bc_shield_side(world_to_ship(...))`), not from an off-centre box point, so the shield selected is unaffected; we do not reproduce the point shift | **Open, owner's** — keep shield-by-direction; the cosmetic point is the client's. Low | Facing is covered by SHIELD-03 / BEAM-01 (ours matches). The drawn hit-**point** is a real difference with no existing check → **new check needed** (subject: "the drawn point of a shield/hull hit on a turned ship whose bounding box is off-centre"; id for evidence engineering to assign) |
| 2 | A phaser gives the hit point as the direction of the hit too | PhaserBank.cpp#L966 | "Only seen in effects so far" — no paired trace | Cosmetic, client-drawn beam effect. Our server sends the hit and its facing, not a beam-direction vector derived this way | **Open, owner's** — cosmetic, no server authority over it. Low | BEAM-01 / BEAM-07 |
| 3 | A leaving player is not tested before its name is taken | MultiplayerGame.cpp#L1569 (issue #216) | The placeholder-player / name-on-leave crash of the original (same family as the "Unknown"-player crash row) | Yes — name handling on join/identity. **Guarded:** a later identity message keeps the player's name (N6/#446, merged), `names_anothers` drops a name carrying another seat's id, and our join path does not crash on a leaver's name | **Guarded; matches-or-stricter** — not copied (we never crash on it) | JOIN-17 (name) + `tests/test_security_identity.c` (#437, #446) + `tests/test_join_flow.c` |
| 4 | "A damaging nebula hurts only ships inside when it was made, once" — the "once" is a summary error | `Nebula::Update` calls `UpdateObjectsInside` then `DamageObjectsInside` (Nebula.cpp#L846, commit 778bb718) **every tick**; `ShipClass::EnvironmentDamageHandler` (ShipClass.cpp#L3870, event `ET_ENVIRONMENT_DAMAGE`) applies it | The source refreshes who is inside each tick *before* damaging, and original flights drain ships that flew in later (modded play) — continuous by current membership, not once | **Matches for players' ships.** Ours does the same each tick: `bc_world_step` → `bc_world_burn` (membership by `in_nebula` at the current position) → `bc_combat_apply_burn`, shields/hull per `dt`; late entrants are burned on both. **Exception:** our computer ships and the Mission 5 starbase take **no** nebula damage today (Multi6; `main.c:1770`) — a missing-coverage gap, not measured on an original, being closed in `pr/computer-ships-world` | **Matches for players; known gap for computer ships/starbase** (a coverage gap, not a copy of the defect; fixed by `pr/computer-ships-world`). `original-defects.md` line 20's "once" is a summary error (modded play's docs PR) | CONTACT-06 (three pairs, a minute in one nebula, the same); computer-ship case tracked by `pr/computer-ships-world` |
| 5 | Another player's ship leaving warp, which the game no longer holds: it asks for a fresh copy, and the copy loses its number ~1 s later | WarpEngineSubsystem.cpp; MultiplayerGame `ReceiveVerifyExitedWarpMessage` | "The same" on both — 37 of 37, incl. the original's own 3; mostly follows a round that ended during a warp | Yes, when a round ends mid-warp. We pass the owner's own updates (MOTION-09), so we do not run the bad last-warp step; the open part is whether our **server** should hold **both** exit-warp messages back for a round already over | **Open, owner's** — a server-side hold of the verify-exited-warp for an over round is possible but not built; low, needs a round to end during a warp | MOTION-09 (warp motion) + propose a warp-ends-after-round check |
| 6 | Leaving a game with a time limit can freeze a windowed client (`MissionShared.Terminate` ticks a countdown after its pane is gone; full-screen it prints and goes on) | MissionShared.py#L302; MissionMenusShared.py#L1250; scenes `queue*`, `leave*` | Natural leaving froze 6 of 108 on the one machine it showed; with a tick queued before leaving, every time, both servers | Yes, client-side, on leaving a timed game windowed. **Mitigated:** a player file (the clock part) takes the timer off first and does not redraw a gone clock (next version; a game that already ran an older file needs a restart). **Without the file it stays open** — a client bug we cannot fix server-side for fileless players | **Open for fileless players** — client-side; mitigated by the file | The leaving-freeze scenes (`queue*`, `leave*`, [leaving-freeze.md](../bugs/leaving-freeze.md)) + the file's regression |
| 7 | A nebula's shield-drain value is left uninitialised by the constructor (found 2027-01-01, modded play; recorded here at the orchestrator's request) | `Nebula::Nebula` (Nebula.cpp#L582, commit 778bb718) sets `damage`=0 (L587) but never the second field `hullDamage` (Nebula.h#L144); only `SetupDamage` (L619) sets both; `DamageObjectsInside` (L846) damages unless BOTH are exactly 0; `EnvironmentDamageHandler` (ShipClass.cpp#L3870) applies them. Despite the name, `hullDamage` is the shield drain over all six facings; `damage` (the zeroed one) is the hull; both per second (× frame step), no contact value — so an unset value drains shields and spares the hull | Original, by flight (the leftover is whatever memory held): Orion's Badlands — no shields on any ship inside, 482/482 and 102/102 ship-seconds one era, 63/71 another, 0/286 a third; plain Multi5 — shields up 42/42; Remastered Badlands/Briar Patch/Mutara — no drain, 1 flight each. Read from source; the value has not been read in a running game | Reachable **with mods on the original** (Badlands strips shields, by flight); **by chance benign in plain** (Multi5's unset value reads harmless). On **ours: not copied** — a nebula without a set value does nothing (`load_nebula` defaults a missing `shield_damage`/`hull_damage` to 0); maps that set values are carried and match (Multi6 `system-6.json` 1.0/1.0; Vesuvi4 `stations-Vesuvi-1.json` 20.0/150.0). Separate, not this defect: our computer ships take no environment damage at all today (`main.c:1770`) — a gap of ours, reported separately by modded play | **Deliberate difference** — we do not reproduce the uninitialised-memory read; entry to be added to `deliberate-differences` (text supplied to evidence engineering). Steve's decision pending only if exact parity is ever wanted | CONTACT-06 (set-value nebula damage matches; an unset value → 0 on ours) + the `deliberate-differences` entry |
| 8 | Two players returning to the original at the same moment: intermittently (2 of 12 attempts, separate keys) one or both stay stuck while their files are checked; staggered a second or two apart, all 8 got in (session lifecycle flights) | The host's **per-player** join chain `MultiplayerGame::NewPlayerHandler` → `NetFile::RequestChecksums` → `SystemChecksumPassedHandler` → `RequestSystemChecksum` → `ChecksumCompleteHandler`; any differing files are sent lock-step, one per `FILE_RECEIVED_ACK` (`NetFile::SendNextFile`), the per-player state held in two maps keyed by the player's net ID (MultiplayerGame.cpp / NetFile.{cpp,h}, read in the local reference copy — line numbers omitted, they drift from the pinned 778bb718) | What the source shows: the file check is **per-player**, not a single one-at-a-time queue — each joiner takes its own free slot and its own NetFile maps/cursor, matched by index within that player's own list. So the source does **not** reveal a single global checksum/file queue that would deterministically stall a second simultaneous joiner; the guessed "checksum queue" cause is **not** borne out. The stall is intermittent (2/12) and clears when joins are staggered — consistent with a reliable-delivery / timing race during two concurrent lock-step downloads, which static source can't pin down. **Cause not stated as established** (per the request) | **Does not occur on ours.** Our join handshake is per-peer — `bc_start_checksums(slot)`, `peer->checksum_round`, `g_mission_init[BC_MAX_PLAYERS]` are all per-slot, no single "joining now" state — and we validate each peer's checksums against the precomputed manifest rather than a lock-step file send, so concurrent rejoins both complete (observed 3/3) | **Not copied** — the intermittent concurrent-rejoin stall is an original behaviour we do not reproduce; not a defect of ours | **JOIN-24** (new; ours passes): "two clients that join in the same tick both complete the handshake" — exercised by the late-join suite (`test_late_join`) + the 3/3 flight. Also listed **DIFF-52** (a difference nobody engineered) |

## Part B — the reference's PARKED / DRAFT functions: **72 read at 778bb718, all byte-fidelity — no behaviour finding**

**Revision read:** `778bb718cd1e3850c5301c3af0ae8d32cd72e02c` (src). The 67 `// PARKED` and 5 `// DRAFT`
marks were supplied on disk by evidence engineering (from that revision); I read all 72.

**Finding:** every one of the 72 is a **codegen / byte-exactness residue** on a function whose
*behaviour* is complete and matches retail — register allocation, x87 operand order, frame-slot
order or size, inline budget, instruction schedule, exception-handling state, the C2 threading
memo, or declaration-sensitive slot order. Many say so outright ("complete", "every instruction is
retail's but one/two", "calls, branches and frame size are retail's"). `PARKED` is a
settled-but-not-yet-byte-exact reconstruction; `DRAFT` is the same a shade less settled — the 5 are
all register allocation / reload order / one inline-count, no behaviour among them. **None
describes a behaviour difference or an unimplemented behaviour.**

**Why none reaches our play:** these marks measure the *reference's* C++ against retail's
*compiled bytes* — a fidelity property internal to the decomp. OpenBC reimplements the behaviour in
its own C and does not attempt retail byte-match, so not one of the 72 can describe something our
server gets wrong. Of the 72, **~11 are logic a dedicated (headless) server runs an equivalent of**
(AI step / appeal / fire, multiplayer checksum, file checksum, message un-serialise and break-up,
the network receive loop, net-pulse create, tractor fire, splash damage); a few more are marginal
(box/box collision test, two SWIG script bindings, the time-slice scheduler); three are
single-player save/load; the remaining ~54 are **client-only** (camera, UI / LCARS, particles,
rendering passes, visible-damage and voxel meshes, NetImmerse tessellation / morph / texture). The
client/server split changes nothing here: the decision is uniform — **no behavioural content,
nothing to carry into a check.**

Addresses and decompiler labels from the mark text are deliberately **not** reproduced below
(`test_no_addresses.py` / `make test-lab`); each row gives the codegen class and a plain
descriptor. `S` = a dedicated server runs equivalent logic; `S?` = marginal; `SP` = single-player
save/load only; `C` = client-only. *(DRAFT)* marks the 5 draft rows.

| # | Function (file:line) | Class | Where | What is parked (no addresses) |
|---|---|---|---|---|
| 1 | `AIManager::UpdateAI` (AIManager.cpp:318) | register | S | a constant's register and one web cut round the build branch |
| 2 | `_wrap_TGNetGroup_Validate` (AppWrap.cpp:22915) | operand | S? | temporary-numbering in an inlined sorted-list delete (SWIG binding) |
| 3 | `IdealControlledCameraMode::PlaceWithLimitedUpTurn` (CameraMode.cpp:1919) | frame+operand | C | a shared slot and two cross-product operand orders |
| 4 | `DropAndWatchMode::Update` (CameraMode.cpp:3117) | inline | C | "complete" — inline sites for a point constructor |
| 5 | `TorpCameraMode::GetIdealDirection` (CameraMode.cpp:3825) | EH state | C | a may-throw / nothrow choice on a point copy |
| 6 | `MetaVolumePolygonizer::WalkVoxels` (DamagePolygonizer.cpp:548) | reload *(DRAFT)* | C | y/z reload order at a loop exit, one instruction apart; "the rest is exact" |
| 7 | `MetaVolumePolygonizer::Refresh` (DamagePolygonizer.cpp:811) | operand | C | a base/index store order in a list-block constructor |
| 8 | `MetaVolumePolygonizer::Polygonize` (DamagePolygonizer.cpp:1330) | register | C | a pop's register priority before the fans |
| 9 | `MetaVolumePolygonizer::FloodGroup` (DamagePolygonizer.cpp:1554) | register | C | "complete" — x/y register homes when the next cell is popped |
| 10 | `DamageVoxelGrid::Overlaps` (DamageVoxelGrid.cpp:81) | reload | C | reload order of five spilled values at a loop exit |
| 11 | `DamageableObject::BreakOffPiece` (DamageableObject.cpp:661) | operand | C | one x87 product of the debris random vector |
| 12 | `DamageableObject::ApplySplashDamage` (DamageableObject.cpp:1339) | frame | S | one frame slot for the shield's new value |
| 13 | `DisruptorGraphic::DisruptorGraphic` (DisruptorGraphic.cpp:105) | schedule+operand | C | "complete" — one schedule shift and a ring-product operand order |
| 14 | `EmitterController::EmitParticle` (EmitterController.cpp:534) | inline | C | an out-of-line Length call; residue is x87 operand order |
| 15 | `SunEffect::CreateSphere` (FlareController.cpp:315) | control-flow | C | a fuzzy-arm assignment joined once vs per-outcome |
| 16 | `GraphicsMenu::ChangeDisplayMode` (GraphicsMenu.cpp:691) | frame/decl | C | two spilled-local slot order, declaration-sensitive |
| 17 | `GridClass::GetPlaneIntersection` (GridClass.cpp:572) | operand | C | which x is loaded first in two dot products |
| 18 | `SaveTGAFile` (ImageUtils.cpp:75) | frame | C | 4 unexplained header padding bytes |
| 19 | `DisableGlossMaps` (ModelHelpers.cpp:434) | threading memo | C | a back-edge bounds-check skip decided by name lengths |
| 20 | `ModelMerge_Merge` (ModelMerge.cpp:140) | frame | C | homes of three welding-arm locals |
| 21 | `MultiplayerGame::ChecksumCompleteHandler` (MultiplayerGame.cpp:1856) | register | S | order of three reloads after the rename block |
| 22 | `Nebula::CreateOverlay` (Nebula.cpp:477) | inline | C | one property constructor out of line (visual overlay) |
| 23 | `NetFile::GetFileChecksum` (NetFile.cpp:1365) | register | S | buffer kept in a slot vs folded through a register |
| 24 | `VoxelPackedBsp::IsTriangleInside` (NiBinaryVoxelData.cpp:359) | schedule | C | one empty tuple before a constructor in three crossings |
| 25 | `NiBinaryVoxelData::BuildBits` (NiBinaryVoxelData.cpp:848) | operand | C | an operand sort in the second-pass bit clears |
| 26 | `NiBinaryVoxelData::CreateEdgeLines` (NiBinaryVoxelData.cpp:1310) | frame | C | a shared 12-byte temporary slot |
| 27 | `OBBNode::BoxIntersectsBox` (OBBRoot.cpp:1299) | operand | S? | three x87 operand orders in a box/box test |
| 28 | `_wrap_ObjectGroup_ForceToGroup` (ObjectGroup.cpp:707) | frame/decl | S? | two swapped slots, declaration-sensitive (SWIG binding) |
| 29 | `OptimizedAvoidObstacles::CalculateDirectionAppeal` (OptimizedAvoidObstacles.cpp:683) | operand | S | one x87 product of the direction cross |
| 30 | `OptimizedFireScript::OptimizedFireScript` (OptimizedFireScript.cpp:285) | register | S | base/index order in inlined list-block constructors |
| 31 | `PhaserBeam::PhaserBeam` (PhaserGraphic.cpp:216) | operand | C | "complete" — five operand orders set by symbol keys |
| 32 | `PhaserBeam::OnPreDisplay` (PhaserGraphic.cpp:421) | register/schedule | C | a store schedule and two index/side loads |
| 33 | `PhaserGraphic::UpdateChargeUp` (PhaserGraphic.cpp:937) | EH state | C | no EH state for two forward temporaries |
| 34 | `PlayerReticleWindow::PlayerReticleWindow` (PlayerReticleWindow.cpp:243) | inline | C | pooled-allocation expansion count |
| 35 | `PlayerReticleWindow::PlaceOnTarget` (PlayerReticleWindow.cpp:432) | operand | C | two x87 operand pairs |
| 36 | `PulseWeapon::CreateNetPulse` (PulseWeapon.cpp:803) | operand | S | one x87 fadd of the launch position's x |
| 37 | `STMenu::Init` (STMenu.cpp:283) | control-flow | C | "complete" — two flag masks kept apart vs folded |
| 38 | `STNumericBar::HandleMouse` (STNumericBar.cpp:822) | operand | C | an arrow-offset add order |
| 39 | `SetClass::Render` (SetClass.cpp:1655) | register | C | base/index of one plane read |
| 40 | `SetClass::UpdateEngineSounds` (SetClass.cpp:2651) | register *(DRAFT)* | C | "complete" — a name's register (engine sound) |
| 41 | `SetClass::Serialize` (SetClass.cpp:2824) | register | SP | scratch-register choice in save serialise |
| 42 | `ShipClass::CollisionEffectHandler` (ShipClass.cpp:2534) | register | C | a game-pointer spill vs register (collision effect) |
| 43 | `ShipClass::SetupProperty` (ShipClassSetup.cpp:275) | inline | C | inline budget of pooled Creates (model properties) |
| 44 | `SpaceCamera::UpdateSpaceDust` (SpaceCamera.cpp:517) | operand | C | several x87 operand orders |
| 45 | `SpecularPass::Display` (SpecularPass.cpp:601) | operand | C | "complete" — one Dot operand order |
| 46 | `MotionBlurPass::Display` (SpecularPass.cpp:833) | schedule/operand | C | one late load and one normal-address order |
| 47 | `MotionBlurPass::CreateShape` (SpecularPass.cpp:1029) | inline | C | an alpha-property constructor inline choice |
| 48 | `TGAnimationEntry::AddNode` (TGAnimationEntry.cpp:159) | schedule | C | a reload order tie after a cull call |
| 49 | `TGAnimationEntry::BlendAnimation` (TGAnimationEntry.cpp:342) | register *(DRAFT)* | C | register homes in the blend branches; "calls and branches are retail's" |
| 50 | `TGInputManager::Poll` (TGInputManager.cpp:1014) | control-flow | C | placement of the failed-Acquire block (input) |
| 51 | `TGMessage::UnSerialize` (TGMessage.cpp:291) | register | S | a sequence-pointer reload and two swapped byte slots |
| 52 | `TGMessage::BreakUpMessage` (TGMessage.cpp:496) | register | S | message-vs-part-size register priority |
| 53 | `TGNetwork::ReceiveMessages` (TGNetwork.cpp:1264) | register | S | one register for the connect-address compare |
| 54 | `TacWeaponsCtrl::CreateTorpedoesPane` (TacWeaponsCtrl.cpp:379) | inline | C | a toggle's operator= inline share (LCARS UI) |
| 55 | `TimeSliceProcess::UpdatePriority` (TimeSliceProcess.cpp:315) | register *(DRAFT)* | S? | priority/index register swap (scheduler) |
| 56 | `TractorBeamShape::OnPreDisplay` (TractorBeamGraphic.cpp:459) | operand | C | one x87 operand order (tractor graphic) |
| 57 | `TractorBeamProjector::Fire` (TractorBeamProjector.cpp:431) | tail merge | S | a StopFiring tail kept apart vs merged |
| 58 | `TriShapeOrientedParticles::UpdateQuads` (TriShapeParticles.cpp:582) | register | C | a reciprocal-load order |
| 59 | `UtopiaModule::ProcessSave` (UtopiaModule.cpp:2839) | register | SP | a pointer kept in one register to the end (save) |
| 60 | `UtopiaModule::ProcessInternalLoad` (UtopiaModule.cpp:3132) | frame | SP | a smart-pointer shared slot (load) |
| 61 | `TriShapeInfo::TriShapeInfo` (VisibleDamageBuilder.cpp:135) | operand | C | one triangle-corner address order |
| 62 | `MetaSurfacePolygonizer::SubdivideTri` (VisibleDamageBuilder.cpp:842) | inline/frame *(DRAFT)* | C | one constructor inlined vs called, and a larger frame |
| 63 | `BinaryVoxelizer::VoxelBspNode::Clip` (Voxelizer.cpp:170) | schedule | C | a scheduling region cut one place early |
| 64 | `BinaryVoxelizer::VoxelBspNode::IsSegmentInside` (Voxelizer.cpp:330) | inline | C | three point constructors inline vs out of line |
| 65 | `BinaryVoxelizer::SetUp` (Voxelizer.cpp:1432) | schedule | C | a push placed between two multiplies |
| 66 | `BinaryVoxelizer::Build` (Voxelizer.cpp:1629) | register/schedule | C | symbol numbers and six small schedules; "calls, branches, frame are retail's" |
| 67 | `WarpFlash::CreateFlash` (WarpFlash.cpp:361) | inline/frame | C | a SetField expansion and a reduced loop counter (warp flash) |
| 68 | `NiBezierCylinder::RefineStrip` (NiBezierCylinder.cpp:438) | register | C | identical to the debug build but for frame slots and store orders |
| 69 | `NiBezierRectangle::Refine` (NiBezierRectangle.cpp:294) | register | C | identical to the debug build but for frame slots and store orders |
| 70 | `NiBezierTriangle::Refine` (NiBezierTriangle.cpp:302) | register | C | one reload one place later; debug-build-identical otherwise |
| 71 | `NiMorphController::CreateFromStream` (NiMorphController.cpp:552) | decl | C | declaration-count-sensitive frame slots |
| 72 | `NiMultiTextureProperty::CreateClone` (NiMultiTextureProperty.cpp:106) | decl | C | declaration-sensitive register / order shift |

**Decision (all 72):** no behavioural deviation — each is retail-compiler byte-matching internal to
the reference reconstruction, which OpenBC does not attempt. Nothing to inventory against play, no
check raised. This is the reference's *only* uncertainty axis: the token searches below (run on the
local copy) corroborate that it carries no `disputed` / `incomplete` / `not implemented` /
behaviour-unproven marks at all.

**Corroborating token searches** (case-insensitive, over `*.cpp *.h *.md *.txt` of the local
reference copy `B:/openbc/decomp-dbae32c`; PARKED/DRAFT counts there differ from 778bb718 because
it is a different revision — the authoritative 67/5 are read above):

| Token | Hits | What they are |
|---|---|---|
| `// PARKED:` / `// DRAFT:` | 30 / 0 (local) | the annotation axis; **authoritative 67 / 5 read and classified above at 778bb718** |
| `disputed` / `incomplete` / `partial reconstruction` | 0 | — |
| `not implemented` / `unimplemented` / `behaviour unproven` | 0 | — |
| `FIXME` / `XXX` / `HACK` / `best guess` | 0 | — |
| `not reconstructed` | 1 | `ProximityManager.h` query list — a decomp-completeness note, not a behaviour dispute; our proximity handling is our own event/near code |
| `placeholder` | 5 | invented struct-member **names** |
| `TODO` | 12 | "TODO identity: slot N" — which struct slot is what (byte layout) |
| `stub` | 12 | compiler/EH and SWIG-registration stubs (retail-codegen matching) |
| `unproven` | 16 | field/parameter **types** unproven (byte layout) |
| `to the byte` | 1 | a byte-exactness note on `CreateBoxShape` |

The footer of `original-defects.md` ("about 380 functions not proven to the byte; 314 compared by
running both") is this same byte-fidelity axis, not a behaviour-defect list.

## Appendix — our own coverage gaps (NOT counted toward AUDIT-07)

These are the `source-index.csv` rows whose disposition is **Gap** (33) or **Duplicate** (5) —
**our** judgement of coverage, not the reference's marks, so they are not part of the Part B set.
Listed here only as a pointer for coverage work; each Gap names the related check it touches.

- **Gap (33):** GameSpyServerList.ProcessQueryHandler (HOST-13); ShipClass.UpdateAcceleration
  (MOTION-01/03), .ApplyWeaponHit (BEAM-06/01), .ApplyCollision (CONTACT-10/02),
  .CollisionEffectHandler (CONTACT-09), .ReadUpdateMessage (JOIN-14/MOTION-05/06/VIEW-06);
  DamageableObject.IsPointInsideModel (DAMAGE-08); ShieldClass.Update (SHIELD-07/03);
  CloakingSubsystem.Update/StartTransition/CompleteDecloak (CLOAK-07/08);
  SensorSubsystem.IsObjectVisible (BEAM-08/SENSE-01); PhysicsObjectClass.InitObject
  (CONTACT-11/JOIN-10/SPAWN-08); TorpedoTube.CreateNetTorpedo (ORD-10); TractorBeamProjector.Fire
  /CanFire (TRACT-01/09/08); PhaserBank.SetProperty (BEAM-07); PulseWeapon.CreateNetPulse
  (ORD-10); TGNetwork.Disconnect/Update/SetName/BroadcastToClients/ReceiveMessages/
  HandleNameChangeMessage/HandleDisconnectMessage/HandleBootPlayerMessage (NET-08/10, JOIN-15/17,
  NET-09); TGWinsockNetwork.ResolveAddress/GetPlayerPort/SetPlayerPort/IsBanned/BanPlayerByIP
  (JOIN-13, NET-09); TGPlayerList.DeletePlayerByAddress (NET-08); UtopiaModule.TerminateNetwork
  (NET-10).
- **Duplicate (5):** WeaponSystem.RemoveFromTargetList; PhysicsObjectClass.ConstCast;
  SetClass.RemoveObjectFromSet, .DeleteObjectFromSet; SetManager.MakeRenderedSet — each a second
  overload of a function already indexed.
