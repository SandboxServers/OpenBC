# AUDIT-07: the original's open defects, and the reference's disputed or incomplete functions

**In one line:** of the original's 63 marked defects, six were left open by AUDIT-03, plus one
nebula defect found 2027-01-01; each is judged below for whether it reaches play on our server,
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

The first six are the rows of `original-defects.md` whose "Ours" column says Open; row 7 is a
nebula defect found 2027-01-01 (modded play), recorded here at the orchestrator's request. Stock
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

## Part B — the reference's PARKED / DRAFT functions: **pending the pinned revision**

**Correction (second read):** the reference marks unfinished functions with `// PARKED: <reason>`
and `// DRAFT: <what is off>` (its `AGENTS.md`, lines 137–138). My first pass searched the wrong
tokens and missed both. At the pinned `778bb718` there are **67 PARKED** and **5 DRAFT** (per
evidence engineering). This part cannot close until all 72 are listed — function, file:line, the
mark's reason, whether it runs on a dedicated server, whether it reaches play, and the decision.

**What the PARKED marks are, from the 30 visible in the local copy:** every one is a
**byte-exactness / codegen** note on a function whose *behaviour* is already complete —
register-allocation order, x87 operand order, frame-slot order, inline budget, exception-handling
state, instruction schedule ("complete; register: …", "every instruction is retail's but one",
"MATCH-PENDING"). None is a behaviour dispute, and most sit in client-only code (camera, UI,
renderer, collision-mesh), so on the evidence so far PARKED is a byte-fidelity axis that does not
change what our server does. **But** this is the wrong revision (see blocker) and I have **none**
of the 5 DRAFT marks — `DRAFT` ("what is off") is the category that could carry a real behaviour
note, so the finding is not safe to state until the 5 are read.

**Blocker — revision:** the pinned `778bb718` is not available locally. My copy
`B:/openbc/decomp-dbae32c` has only **30 PARKED**, **0 DRAFT**, and no `AGENTS.md` — materially
different from 67/5. I have **not** fetched the reference online — not because the rule forbids it
(it does not: `docs/contribute/clean-room.md` permits reading the reference STBC-DECOMP at its
named commit, the stricter clean-room rules having been removed 2026-12-27 in `c483f140`) but on
an operational hold while the marks are supplied from disk. To finish Part B I need either a local
`778bb718` checkout staged under `B:/openbc/` (as `dbae32c` was) or the raw PARKED+DRAFT marks from
`778bb718` (function, file:line, reason); the reaches-play / dedicated-server / decision
classification is then mine to do. (Any PARKED/DRAFT reason quoted into this doc must have its
decompiler addresses/labels stripped — `test_no_addresses.py` / `make test-lab`.)

**Searches run** (case-insensitive, over `*.cpp *.h *.md *.txt` of the local reference copy at
`B:/openbc/decomp-dbae32c`):

| Token | Hits | What they are |
|---|---|---|
| `// PARKED:` | 30 | all byte-exactness/codegen notes (register / operand / frame-slot / inline / EH / schedule) on behaviourally-complete functions, mostly client-only — **full 778bb718 set (67) pending** |
| `// DRAFT:` | 0 | none in this revision — **778bb718 has 5; not yet read** |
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

**Caveat:** searched the local `dbae32c` copy, not the pinned `778bb718` — see the revision
blocker above. This table closes only when the PARKED (67) and DRAFT (5) rows are enumerated at
778bb718.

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
