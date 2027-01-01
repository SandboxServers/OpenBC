# AUDIT-07: the original's open defects, and the reference's disputed or incomplete functions

**In one line:** of the original's 63 marked defects, six were left open by AUDIT-03, plus one
nebula defect found 2027-01-01; each is judged below for whether it reaches play on our server,
how we treat it, and which check covers it — and the reference itself carries no
function-behaviour "disputed/incomplete" marks to inventory, only byte-fidelity notes, so that
half of the audit is empty by finding.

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
  pinned 778bb718, and I did **not** fetch 778bb718 from GitHub. The Part B token searches below
  should be re-run by the second reader at 778bb718 to confirm; a decomp's annotation *style*
  (byte-fidelity vs behaviour marks) does not normally change between near revisions, but the
  exact counts may.
- **Reliance on the summary:** for all **63** defects I relied on `original-defects.md` for the
  original's behaviour and its traces (that re-derivation was AUDIT-03's work, not repeated
  here). For the **six** Open rows I additionally read **our own** code and, where noted, the
  local reference, to state our treatment. So: 63 taken from the summary; 6 of them also checked
  against our code.

## Part A — the six Open marked defects

The first six are the rows of `original-defects.md` whose "Ours" column says Open; row 7 is a
nebula defect found 2027-01-01 (modded play), recorded here at the orchestrator's request. Stock
version is BC 1.1 throughout (the reference is the 1.1 retail build, commit 778bb718).

| # | Defect (original) | Reference | Contradictory traces | Reaches play? / our treatment | Decision | Named check |
|---|---|---|---|---|---|---|
| 1 | The point where a shield is hit is off on a turned ship whose bounding box is not centred on it | ShipClass.cpp#L2084 | "Only moves the point of the hit, not which shield it is" — seen in effects only, no paired trace | Cosmetic, client-drawn. Our server chooses the shield from the **impact direction** (`bc_combat_shield_facing` → `bc_shield_side(world_to_ship(...))`), not from an off-centre box point, so the shield selected is unaffected; we do not reproduce the point shift | **Open, owner's** — keep shield-by-direction; the cosmetic point is the client's. Low | SHIELD-03 / BEAM-01 cover facing; propose a drawn off-centre hit-point check if the visual is ever graded |
| 2 | A phaser gives the hit point as the direction of the hit too | PhaserBank.cpp#L966 | "Only seen in effects so far" — no paired trace | Cosmetic, client-drawn beam effect. Our server sends the hit and its facing, not a beam-direction vector derived this way | **Open, owner's** — cosmetic, no server authority over it. Low | BEAM-01 / BEAM-07 |
| 3 | A leaving player is not tested before its name is taken | MultiplayerGame.cpp#L1569 (issue #216) | The placeholder-player / name-on-leave crash of the original (same family as the "Unknown"-player crash row) | Yes — name handling on join/identity. **Guarded:** a later identity message keeps the player's name (N6/#446, merged), `names_anothers` drops a name carrying another seat's id, and our join path does not crash on a leaver's name | **Guarded; matches-or-stricter** — not copied (we never crash on it) | JOIN-17 (name) + `tests/test_security_identity.c` (#437, #446) + `tests/test_join_flow.c` |
| 4 | "A damaging nebula hurts only ships inside when it was made, once" — the "once" is a summary error | `Nebula::Update` calls `UpdateObjectsInside` then `DamageObjectsInside` (Nebula.cpp#L846, commit 778bb718) **every tick**; `ShipClass::EnvironmentDamageHandler` (ShipClass.cpp#L3870, event `ET_ENVIRONMENT_DAMAGE`) applies it | The source refreshes who is inside each tick *before* damaging, and original flights drain ships that flew in later (modded play) — continuous by current membership, not once | **Matches.** Ours does the same each tick: `bc_world_step` → `bc_world_burn` (membership by `in_nebula` at the current position) → `bc_combat_apply_burn`, shields/hull per `dt`. Late entrants are burned on both | **Matches; not a deviation** — `original-defects.md` line 20's "once" is being corrected (modded play's docs PR) | CONTACT-06 (three pairs, a minute in one nebula, the same) |
| 5 | Another player's ship leaving warp, which the game no longer holds: it asks for a fresh copy, and the copy loses its number ~1 s later | WarpEngineSubsystem.cpp; MultiplayerGame `ReceiveVerifyExitedWarpMessage` | "The same" on both — 37 of 37, incl. the original's own 3; mostly follows a round that ended during a warp | Yes, when a round ends mid-warp. We pass the owner's own updates (MOTION-09), so we do not run the bad last-warp step; the open part is whether our **server** should hold **both** exit-warp messages back for a round already over | **Open, owner's** — a server-side hold of the verify-exited-warp for an over round is possible but not built; low, needs a round to end during a warp | MOTION-09 (warp motion) + propose a warp-ends-after-round check |
| 6 | Leaving a game with a time limit can freeze a windowed client (`MissionShared.Terminate` ticks a countdown after its pane is gone; full-screen it prints and goes on) | MissionShared.py#L302; MissionMenusShared.py#L1250; scenes `queue*`, `leave*` | Natural leaving froze 6 of 108 on the one machine it showed; with a tick queued before leaving, every time, both servers | Yes, client-side, on leaving a timed game windowed. **Mitigated:** a player file (the clock part) takes the timer off first and does not redraw a gone clock (next version; a game that already ran an older file needs a restart). **Without the file it stays open** — a client bug we cannot fix server-side for fileless players | **Open for fileless players** — client-side; mitigated by the file | The leaving-freeze scenes (`queue*`, `leave*`, [leaving-freeze.md](../bugs/leaving-freeze.md)) + the file's regression |
| 7 | A nebula's shield-drain value is left uninitialised by the constructor (found 2027-01-01, modded play; recorded here at the orchestrator's request) | `Nebula::Nebula` (Nebula.cpp#L582, commit 778bb718) sets `damage`=0 (L587) but never the second field `hullDamage` (Nebula.h#L144); only `SetupDamage` (L619) sets both; `DamageObjectsInside` (L846) damages unless BOTH are exactly 0; `EnvironmentDamageHandler` (ShipClass.cpp#L3870) applies them. Despite the name, `hullDamage` is the shield drain over all six facings; `damage` (the zeroed one) is the hull; both per second (× frame step), no contact value — so an unset value drains shields and spares the hull | Original, by flight (the leftover is whatever memory held): Orion's Badlands — no shields on any ship inside, 482/482 and 102/102 ship-seconds one era, 63/71 another, 0/286 a third; plain Multi5 — shields up 42/42; Remastered Badlands/Briar Patch/Mutara — no drain, 1 flight each. Read from source; the value has not been read in a running game | Reachable **with mods on the original** (Badlands strips shields, by flight); **by chance benign in plain** (Multi5's unset value reads harmless). On **ours: not copied** — a nebula without a set value does nothing (`load_nebula` defaults a missing `shield_damage`/`hull_damage` to 0); maps that set values are carried and match (Multi6 `system-6.json` 1.0/1.0; Vesuvi4 `stations-Vesuvi-1.json` 20.0/150.0). Separate, not this defect: our computer ships take no environment damage at all today (`main.c:1770`) — a gap of ours, reported separately by modded play | **Not copied; Steve's decision pending** — matching the original's uninitialised-memory read is almost certainly not wanted | CONTACT-06 (set-value nebula damage matches; an unset value → 0 on ours) |

## Part B — the reference's disputed or incomplete functions: **empty by finding**

**Finding:** the reference marks no function's *behaviour* disputed or incomplete. Every
uncertainty mark it carries is about **byte-fidelity or struct identity** — which offset is
what, an invented field name, a compiler/exception-handling or SWIG-registration stub to match
the retail binary's codegen — not about what a function *does* in play. So there is no
reference-marked disputed/incomplete behaviour set to inventory against play; Part B is empty by
finding.

**Searches run** (case-insensitive, over `*.cpp *.h *.md *.txt` of the local reference copy at
`B:/openbc/decomp-dbae32c`):

| Token | Hits | What they are |
|---|---|---|
| `disputed` | 0 | — |
| `incomplete` | 0 | — |
| `partial reconstruction` | 0 | — |
| `not implemented` / `unimplemented` | 0 | — |
| `behaviour unproven` / `behavior unproven` | 0 | — |
| `FIXME` / `XXX` / `HACK` / `best guess` | 0 | — |
| `not reconstructed` | 1 | `ProximityManager.h`: "the queries (not reconstructed yet) fill it" — a decomp-completeness note on a query list, not a behaviour dispute; our proximity handling is our own event/near code, so the reference's unreconstructed internals do not reach our implementation |
| `placeholder` | 5 | all invented struct-member **names** (`BridgeObjectClass`, `SetClass`, `TGGamepadEvent`, …) |
| `TODO` | 12 | all "TODO identity: slot N / element type" — which struct slot is what (byte layout) |
| `stub` | 12 | compiler/EH and SWIG-registration stubs, retail-codegen matching |
| `unproven` | 16 | field/parameter **types** unproven (byte layout) |
| `CONFIDENCE` | 19 | the `FuzzyLogic` rule-confidence API (a game feature), not an annotation scheme |
| `to the byte` | 1 | a byte-exactness note on `CreateBoxShape` |

The footer of `original-defects.md` ("about 380 functions not proven to the byte; 314 compared
by running both") is this same byte-fidelity axis, not a behaviour-defect list.

**Caveat:** searched the local `dbae32c` copy, not the pinned `778bb718`; I did not go online to
the reference repo. The second reader should re-run the token list above at 778bb718 to confirm
the finding.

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
