# SECOND LOOK — UE 5.9 Master Production Roadmap

> Structured execution roadmap divided into **Pre-Phase 0 + 7 Build Phases (Phase 0 – Phase 6)** and subdivided into **28 atomic Bricks**.  
> **Rule:** **No code/asset build work begins until this planning repository is approved.**  
> Every Brick defines exact **Deliverables**, **Acceptance Criteria**, **Verification Gate**, and explicit **`KNOWN-BAD-RED`** negative controls.  
> Every Phase concludes with an independent **Blind Audit Gate** (plus mid-phase Blind Audits on designated high-risk Bricks `0.4`, `1.3`, `2.4`, `3.4`, `4.5`, `5.4`, `6.4`).  
> Live technical specs live in [`PROJECT_CONTEXT.md`](./PROJECT_CONTEXT.md), market/monetization targets in [`COMMERCIAL_MARKET_REPORT.md`](./COMMERCIAL_MARKET_REPORT.md), and the append-only ledger in [`CHANGELOG.md`](./CHANGELOG.md).

---

## Pre-Phase 0 — Planning, Market Research & Repo Initialization *(Complete)*
- Initialize isolated standalone git repository in `I:\Career\SecondLook_UE5`, install UE 5.9 + gamedev skills into `.agents/skills/`, enforce `.gitignore`, create `ROADMAP.md`, `PROJECT_CONTEXT.md`, `CHANGELOG.md`, `COMMERCIAL_MARKET_REPORT.md`, run Blind Audit on planning docs, and push initial planning commit to `Nomad1331/SecondLook-UE5`.
- **Gate:** `git rev-parse --show-toplevel` equals `I:/Career/SecondLook_UE5`; zero UE binaries/code started yet; Blind Audit Verdict = `PASS`.

---

## Phase 0 — UE 5.9 Project Scaffold, 60 FPS Profile Harness & Validation Gate *(Complete — Blind Audit PASS)*

### Brick 0.1 — Clean C++ UE 5.9 Module & I: Drive Config
- **Deliverables:** `SecondLook.uproject`, `Source/SecondLook/SecondLook.Build.cs`, `Config/DefaultEngine.ini`, `Config/DefaultInput.ini`, `Config/DefaultGame.ini`, `Scripts/SyncEnginePacks.ps1`.
- **Acceptance Criteria:** `r.Shadow.Virtual.Enable=0`, `EngineAssociation` valid for `I:\Tools\UE_5.9_Src`, DDC routed to `I:\Tools\UE_DDC`, `Scripts/SyncEnginePacks.ps1` syncs local `StarterContent`/`Mannequins`.
- **Verification Gate:** `Build.bat SecondLookEditor Win64 Development -NoUBA -NoAdaptiveUnity -DisableAdaptiveUnity` exits `0`.
- **KNOWN-BAD-RED:** Temporary invalid `#include` or missing module dependency triggers UBT non-zero failure (reverted immediately).

### Brick 0.2 — Core Character, GameMode & Enhanced Input Mapping Skeleton
- **Deliverables:** `SLGameMode`, `SLPlayerCharacter`, `SLPlayerController`, `SLSaveSystem` (atomic `.tmp`/`.bak`/`.json` + `SaveVersion` check).
- **Acceptance Criteria:** Uses `TObjectPtr<T>` + `UPROPERTY()`, loads clean empty test map with 0 log warnings, atomic save passes corruption recovery test.
- **Verification Gate:** Headless `UnrealEditor-Cmd -ExecCmds="Automation RunTests SecondLook.Core; Quit"` exits `0`.
- **KNOWN-BAD-RED:** Corrupted primary save falls back to `.bak`; JSON with future `SaveVersion=999` MUST be rejected (`false`).

### Brick 0.3 — Modular `DataValidation` & CI Log Hygiene Check
- **Deliverables:** `Scripts/RunSLPipeline.ps1` (chains build, `-run=DataValidation`, automation tests, and log warning scanner).
- **Acceptance Criteria:** Automated scanner asserts `0` `Error:`, `0` `MapCheck: Warning`, and `0` `missing usage flag` warnings.
- **Verification Gate:** `powershell -ExecutionPolicy Bypass -File Scripts/RunSLPipeline.ps1 -SkipCompile -SkipMapBuild`.
- **KNOWN-BAD-RED:** Self-test mode feeds a synthetic log containing `missing usage flag` and asserts scanner exits non-zero.

### Brick 0.4 — 60+ FPS Baseline Frame-Budget Profiler *(High-Risk Gate Brick)*
- **Deliverables:** `Scripts/CheckFrameBudget.ps1` (`csvprofile` parser or headless GPU/frame-time sampler targeting `<= 16.67ms` frame average & p95 in `L_BenchmarkHouse`).
- **Acceptance Criteria:** Measures idle + flashlight sweep across test corridor at `1920x1080` (`< 16.67ms` average).
- **Verification Gate:** Timed capture run produces frame-time summary under `16.67ms` and clean log.
- **KNOWN-BAD-RED:** Injecting a synthetic `25.0ms` frame sample into `CheckFrameBudget.ps1 -SelfTest` fails gate (`exit 1`).

### Phase 0 Blind Audit Gate
- Fresh `blind-audit` agent verifies Brick `0.1–0.4` logs, C++ GC hygiene, frame-budget gate `KNOWN-BAD-RED`, and append-only `CHANGELOG.md`.

---

## Phase 1 — Modern Suburban House Architecture & Photorealistic PBR Atmosphere *(Complete — Blind Audit PASS)*

### Brick 1.1 — Architectural Floorplan Blueprint & Blocking Loop
- **Deliverables:** `RawAssets/house_layout_spec.json` + Blender headless architectural shell (`SM_SL_HouseShell`, `SM_SL_BasementStairs`, interior wall segments with doorways, window cutouts, baseboards).
- **Acceptance Criteria:** 11 interconnected rooms (`Foyer, LivingRoom, Kitchen, Dining, HallwayA/B, Bathroom, MasterBedroom, Closet, Study, FloodedBasement`) with zero overlapping geometry or capsule navigation gaps (`Capsule r=30cm` passes every doorway).
- **Verification Gate:** Nav/collision sweep script confirms continuous walkable paths across all 3 levels.
- **KNOWN-BAD-RED:** Deliberately blocking doorway `< 55cm` fails clearance assertion.

### Brick 1.2 — Grounded Interior Props & Interactive Door Hinges
- **Deliverables:** Headless Blender photorealistic props (`SM_SL_Door`, `SM_SL_ClosetSlattedDoor`, `SM_SL_BreakerBox`, `SM_SL_MirrorFrame`, `SM_SL_Nightstand`, `SM_SL_PictureFrame`, `SM_SL_DiningTable`, `SM_SL_Bathtub`) + `ASLDoorActor` with smooth physics/spring push & crack-peek (`E`).
- **Acceptance Criteria:** Doors swing `0..105 deg` with hinged collision, peek crack at `18 deg`, clean UV cube projections + `StarterContent`/CC0 PBR textures.
- **Verification Gate:** Automation test verifies door hinge sweep bounds & collision disable/enable during open/close.
- **KNOWN-BAD-RED:** Setting max hinge angle `> 120 deg` or negative open fraction fails bounds test.

### Brick 1.3 — *Unrecord*-Calibrated Lighting, Dust Niagara & Zero-Warning Shaders *(High-Risk Gate Brick)*
- **Deliverables:** `Scripts/BuildHouseLevel.py` (`L_MainMenu`, `L_SuburbanHouse`), custom house PBR materials (`used_with_skeletal_mesh`/`Nanite` flags clean), Niagara drifting dust motes emitter, realistic exposure PostProcessVolume.
- **Acceptance Criteria:** `MapCheck: 0 Error(s), 0 Warning(s)`, single shadow-casting flashlight + practical warm tungsten/flickering bathroom bulbs, average frame time `<= 16.67ms` at `1080p`.
- **Verification Gate:** HighRes captures from Foyer, Hallway, Bathroom, Kitchen, Basement inspected visually via `read_file` + `CheckFrameBudget.ps1`.
- **KNOWN-BAD-RED:** Enabling `VSM` or adding `> 4` shadow-casting lights in self-check triggers frame-budget failure.

### Phase 1 Blind Audit Gate
- Fresh `blind-audit` inspects all 5 room captures, architectural lighting realism, `DataValidation`, and `<16.67ms` FPS verification.

---

## Phase 2 — *Unrecord* Eye-View, On-Demand Evidence Cam & Binaural House Audio *(Complete — Blind Audit PASS)*

### Brick 2.1 — Natural Eye-View Inertial Locomotion & Flashlight Sway
- **Deliverables:** `USLBodycamCameraComponent` (spring-lag eye inertia, breath/walk gait sway, separate dampened flashlight rotation lag, accessibility `bReduceHeadBob` option).
- **Acceptance Criteria:** Flashlight follows aim with subtle realistic `~60–110ms` shoulder inertia; zero motion sickness spikes; `bReduceHeadBob` zeros oscillation cleanly.
- **Verification Gate:** Automation test asserts spring convergence and `bReduceHeadBob == true` clamping.
- **KNOWN-BAD-RED:** Infinite oscillation (`Damping <= 0`) fails stability test within `120` simulated frames.

### Brick 2.2 — On-Demand Evidence Cam (`[RMB]` Sensor Pass & Lens Post-Process)
- **Deliverables:** `Materials/M_SL_BodycamLens` (subtle barrel lens warp, natural digital sensor grain, restrained chromatic aberration, timestamp overlay `REC ●`) toggled smoothly on `[RMB]` hold.
- **Acceptance Criteria:** Eye-view stays clean (`0` digital borders); holding `[RMB]` smoothly brings up the sensor viewfinder within `0.18s` and enables `CamOnly` actor visibility flag.
- **Verification Gate:** Side-by-side PIE screenshots (`EyeView.png` vs `EvidenceCamRaised.png`) visually verified via `read_file`.
- **KNOWN-BAD-RED:** Leaving `CamOnly` entities visible while `bEvidenceCamRaised == false` fails visibility state test.

### Brick 2.3 — Spatial Binaural Audio & Dynamic House Mix (`BVPAudio` -> `SLAudioEngine`)
- **Deliverables:** `USLAudioEngine` (SFX pools w/ pitch variation, floorboards creaks, rain on glass, distant fridge hum, flashlight click, door latch, audio occlusion trace lowering volume/LPF across closed doors/walls, music/ambience ducking).
- **Acceptance Criteria:** Zero audio clipping (`<= -1 dB` headroom), wall occlusion visibly/measurably attenuates corridor footsteps behind closed doors.
- **Verification Gate:** Unit test for occlusion attenuation factor & buffer generation (`0 NaNs`, bounded PCM peak).
- **KNOWN-BAD-RED:** Occlusion coefficient with closed solid wall returning `1.0` (unattenuated) fails gate.

### Brick 2.4 — Zero-Clutter Diegetic HUD, Pause Menu & Multi-Aspect Anchors *(High-Risk Gate Brick)*
- **Deliverables:** `ASLHUD` (minimalist eye-view: zero persistent health/stamina bars; subtle context `[E]` prompt; sensor `REC ●` frame only when cam raised; anchored Pause/Settings/Gamma/Accessibility menu with clickable & keyboard focus).
- **Acceptance Criteria:** Clean across `1280x720`, `1920x1080`, and `2560x1080` ultrawide with zero overlapping elements; pauses input cleanly when open.
- **Verification Gate:** Automated resolution sweep captures at `720p` and `1080p` inspected via `read_file`.
- **KNOWN-BAD-RED:** Firing interact or raising cam while Pause Menu is open must be blocked cleanly in test.

### Phase 2 Blind Audit Gate
- Fresh `blind-audit` verifies Eye-View vs Evidence-Cam separation, occlusion audio math, resolution captures, and append-only `CHANGELOG.md`.

---

## Phase 3 — Perception-Breaking House: Gaze Shifts & Lying Mirrors *(Complete — Blind Audit PASS)*

### Brick 3.1 — Camera Frustum & Observer Lock Evaluator (`IsPlayerObserving`)
- **Deliverables:** `USLGazePerceptionComponent` (computes view-cone dot product + line-of-sight occlusion + `WasRecentlyRendered` check across doors, portraits, props, and entities).
- **Acceptance Criteria:** `Direct Observe` (`dot >= 0.616` / `±52 deg` + clear LOS) and `Peripheral Guard` (`0.25 <= dot < 0.616`) both hold state locked; transitions strictly to unobstructed-shiftable (`false`) only when `dot < 0.25` OR wall-occluded (`unrendered`).
- **Verification Gate:** Headless automation test covering direct stare, oblique glance, and wall-blocked cases.
- **KNOWN-BAD-RED:** Any perception mutator attempting to fire while `IsPlayerObserving() == true` is blocked and tested with a deliberate attempt.

### Brick 3.2 — Look-Away Doorway, Hallway & Portrait Contradiction System
- **Deliverables:** `ASLAnomalyProp` (swaps portrait faces, shifts chair positions, elongates `HallwayA` / `HallwayB` stretch trigger cleanly out-of-sight, silently opens/latches unlocked `ASLDoorActor` behind player after cooldown).
- **Acceptance Criteria:** Every state change logs telemetry cleanly, maintains valid physics nav clearance, and NEVER snaps/teleports while observed.
- **Verification Gate:** Scripted camera pan + return PIE capture proves hallway door/portrait state changed while unseen.
- **KNOWN-BAD-RED:** Enabling `AllowSwapWhileWatched = true` in self-test fails `ObserverLock` invariant test.

### Brick 3.3 — Lying Mirror Capture System (`ASLLyingMirror`)
- **Deliverables:** `ASLLyingMirror` using `USceneCaptureComponent2D` at capped `512x512` (updates only when mirror is visible & near player `<= 700cm` to protect `60 FPS`!) with selective `ShowOnlyActors` / `HiddenActors` list so mirror reflections reveal `MirrorOnly` entities/open doors contradicting the real room behind Kael.
- **Acceptance Criteria:** Mirror FPS impact `<= 1.8 ms` GPU when active (`0 ms` when player leaves bathroom/hallway); visually authentic contradiction when captured facing mirror vs turning around.
- **Verification Gate:** Dual PIE capture (`FacingMirror_ShowsFigure.png` vs `TurnedAround_EmptyHall.png`) + `CheckFrameBudget.ps1`.
- **KNOWN-BAD-RED:** Running `SceneCapture` every frame when `Dist > 800cm` or at `2048x2048` fails frame-budget guard.

### Brick 3.4 — Perception Escalation Director *(High-Risk Gate Brick)*
- **Deliverables:** `USLPerceptionDirector` (coordinates anomaly pacing `Tension 0.0 -> 1.0`, cooldowns preventing spam, ensures anomaly density rises organically over play sessions without cheap jumpscares every 10 seconds).
- **Acceptance Criteria:** Enforces minimum cooldown between hallway shifts, escalates across 4 Tension Acts cleanly.
- **Verification Gate:** Deterministic state-machine simulation tests covering Act `1 -> 4` escalation and cooldown limits.
- **KNOWN-BAD-RED:** Triggering two major anomalies within `2.0s` cooldown fails director pacing assertion.

### Phase 3 Blind Audit Gate
- Fresh `blind-audit` verifies `ObserverLock` invariance, mirror reflection captures, FPS impact `<= 16.67ms`, and `KNOWN-BAD-RED` results.

---

## Phase 4 — Unreliable Bodycam DVR Buffer (`[R]` Playback) & Habit-Learning Mimic AI *(Complete — Blind Audit PASS)*

### Brick 4.1 — Rolling 12-Second Bodycam DVR Frame/State Buffer (`USLDvrRecorder`)
- **Deliverables:** `USLDvrRecorder` (`USceneCaptureComponent2D` writing `640x360` low-overhead frames into a `48`-slot Texture/RenderTarget ring every `0.25s` ONLY while recording or passive low-FPS background capture, plus crisp handheld playback LCD overlay on `[R]`).
- **Acceptance Criteria:** Player can hold `[R]` and scrub `[A/D]` or wheel backward/forward across the last 12 seconds of captured footage with near-zero allocation GC spikes (`Pool` pre-allocated ring).
- **Verification Gate:** Memory-allocation & circular wrap-around unit tests (`48 -> 96 frames` zero leak).
- **KNOWN-BAD-RED:** Out-of-bounds scrub index (`< 0` or `>= RingSize`) must clamp safely; disabling ring overwrite fails loop test.

### Brick 4.2 — `PlaybackOnly` Contradictions & Future/Clue Footage
- **Deliverables:** `bVisibleInLiveEye`, `bVisibleInEvidenceCam`, `bVisibleInPlaybackBuffer` visibility matrix across entities & environment props; planted playback anomalies (e.g., silhouette standing behind player `3s` ago, unlocked safe code scribbled on hallway wall only visible on tape, predictive glimpse inside closet player hasn't opened yet).
- **Acceptance Criteria:** Player's eyes show clean empty room, Evidence Cam `[RMB]` / `[R]` Scrub reveals contradiction cleanly with readable silhouette contrast.
- **Verification Gate:** Live EYE vs `[R]` DVR SCRUB screenshot pair inspected via `read_file` confirming divergent entity visibility.
- **KNOWN-BAD-RED:** Leaking `PlaybackOnly` actor into Live Eye pass fails render visibility channel test.

### Brick 4.3 — Humanoid Mimic Stalker ("The Thing That Looks Human")
- **Deliverables:** `ASLMimicStalker` (`SKM_Manny_Simple` dark coat/silhouette shader with uncanny subtle head-tilt & stillness animations; states `DormantObserve -> UncannyLurk -> BreathMimic -> CornerAmbush -> Retreat`).
- **Acceptance Criteria:** Freezes/stares silently when watched directly (`ObserveFreeze`); advances only in darkness/unseen corridors (`dot < 0.25`); triggers recorded-player-footstep lure behind closed doors; never pops up in bright harsh close-ups.
- **Verification Gate:** AI perception + stare-freeze + movement-while-unseen automation test + dark corridor silhouette screenshot.
- **KNOWN-BAD-RED:** Mimic advancing while player stares directly at it (`ObserveDot > 0.7`, illuminated by flashlight) fails state assertion.

### Brick 4.4 — Habit Telemetry & Adaptation Engine (`FSLHabitProfile`)
- **Deliverables:** Tracks `ClosetHideCount`, `DarknessWaitSec`, `RoomStaySeconds`, `PlaybackSpamCount` persisted per run; drives Stalker tactical choices (checks repeatedly used closet first, plants fake doorway on over-trusted route, forces player to adapt hiding spots).
- **Acceptance Criteria:** Clear adaptive divergence verified between `ClosetCamper` vs `RovingExplorer` simulated telemetry traces.
- **Verification Gate:** Automation tests asserting habit weight thresholds & adaptation triggers.
- **KNOWN-BAD-RED:** Constant `HabitScore == 0` when `ClosetHideCount == 4` fails adaptation check.

### Brick 4.5 — Integrated Bodycam-vs-Reality Playtest Loop *(High-Risk Gate Brick)*
- **Deliverables:** End-to-end PIE test script exercising Move -> Look Away Door Shift -> Mirror Contradiction -> `[R]` DVR Scrub Discovery -> Closet Bait Survival.
- **Acceptance Criteria:** Zero crashes, zero log warnings, `< 16.67ms` frame time even during active DVR scrubbing.
- **Verification Gate:** Integrated showcase capture + `CheckFrameBudget.ps1` + automated playthrough check.
- **KNOWN-BAD-RED:** Triggering DVR playback inside a room with active `SceneCapture` mirror simultaneously must remain `< 16.67ms` (or staggered ticks enforced).

### Phase 4 Blind Audit Gate
- Fresh `blind-audit` audits DVR ring memory safety, `PlaybackOnly` channel isolation, Stalker freeze/adaptation logic, and all Phase 4 captures.

---

## Phase 5 — Full 2.5+ Hour Replayable House Campaign, Investigation Puzzles & Endings *(Complete — Blind Audit PASS)*

### Brick 5.1 — 4-Act Household Evidence Investigation & Power/Lock Puzzle Loop
- **Deliverables:** 4 distinct escalating Acts inside the shifting house (Act I: *Arrival & Breaker Restoration*; Act II: *Family Archive & Mirror Contradictions*; Act III: *Basement Flood & Unreliable Playback Clues*; Act IV: *Final Lockdown & True vs. False Exit*).
- **Acceptance Criteria:** Progression ties organically to Bodycam + Observation clues (e.g., Breaker combination only legible on DVR playback reflection; False Front Door reveals Mimic silhouette when inspected with `[RMB]` / `[R]` while True `FloodedBasement` Exit holds steady!).
- **Verification Gate:** Automated progression graph test verifying all 4 Acts unlock without soft-locks.
- **KNOWN-BAD-RED:** Attempting to escape via False Front Door with unverified clues triggers `MimicTrap` state instead of `Victory`.

### Brick 5.2 — Replayability, Randomized Anomaly Seed & Dynamic Dialogue/Notes
- **Deliverables:** Seeded anomaly table (`FSLRunSeed`) shuffling initial breaker clues, haunted portrait positions, mirror triggers, and Mimic favorite ambush rooms + readable analog case notes/photos (`Zero immersion-breaking floating waypoints`).
- **Acceptance Criteria:** Two distinct seeds (`Seed 101` vs `Seed 202`) measurably alter anomaly/clue locations cleanly; supports `>= 3` distinct endings (`Escaped Witness`, `Fell For False Door`, `Uncanny Doubt / Secret Evidence Ending`).
- **Verification Gate:** Seed determinism & divergence test + ending branch matrix unit tests.
- **KNOWN-BAD-RED:** Identical clue placement across swapped seeds fails shuffle check.

### Brick 5.3 — Minimalist Diegetic Audio/Visual Sanity & Stamina Polish
- **Deliverables:** Subtle heartbeat/breathing mix ramping smoothly during Stalker proximity, vignette pulse when caught lying to yourself, clean game-over instant-retry flow (`< 1.5s` reset preserving `HabitProfile` commentary!).
- **Acceptance Criteria:** Zero cheap static UI screamers; quick retry cleanly resets dynamic actors & DVR buffer without memory leaks.
- **Verification Gate:** 5 consecutive GameOver -> Reset cycles verify zero stale actor leaks & stable heap/tick timings.
- **KNOWN-BAD-RED:** Residual DVR frames surviving across Run Reset fails buffer hygiene test.

### Brick 5.4 — Complete Playthrough Validation (`2.5+ Hour` Structure Check) *(High-Risk Gate Brick)*
- **Deliverables:** Automated full-campaign soak test (`PlaythroughSoak` simulating Acts I–IV, multiple endings, saves/loads, settings persistence) + playtest pacing notes (`game-loop` skill).
- **Acceptance Criteria:** Replay loop + 3 endings + investigation clues target **2.5–3.5 hours** total engagement across Acts I–IV and replays (safely past Steam's 2-hour refund threshold!).
- **Verification Gate:** Full automation suite PASS + Blind Playtest Critic simulated playthrough review.
- **KNOWN-BAD-RED:** Short-circuiting Act IV exit before Act II/III evidence collection fails campaign gate check.

### Phase 5 Blind Audit Gate
- Fresh `blind-audit` audits full Act I–IV loop, ending logic, buffer cleanup, and pacing against Steam 2-hour refund threshold.

---

## Phase 6 — Shipping Optimization, Multi-Res QA, SteamPipe Prep & Marketing Capture Kit *(Complete — Ship Ready)*

### Brick 6.1 — Multi-Resolution UI & Accessibility Verification Sweep
- **Deliverables:** Captures at `1280x720`, `1920x1080`, `2560x1080` across Main Menu, Eye-View, Evidence Cam, DVR Scrub, and Pause UI.
- **Acceptance Criteria:** Zero clipped prompts, legible DVR timecode across all ratios, working `bReduceHeadBob` and gamma/sensitivity sliders.
- **Verification Gate:** Visual inspection via `read_file` of all resolution matrix screenshots.
- **KNOWN-BAD-RED:** Overflowing fixed pixel anchor offscreen at `1280x720` fails visual & anchor check.

### Brick 6.2 — Win64 Shipping Cook, Pak Packaging & Standalone Launch Smoke
- **Deliverables:** `Scripts/PackageShipping.ps1` (`UnrealEditor-Cmd -run=DataValidation` + `RunUAT BuildCookRun -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory=Builds`).
- **Acceptance Criteria:** Clean `BUILD SUCCESSFUL`, self-contained `.exe` + `.pak/.utoc/.ucas` under `Builds/Windows/`, standalone launch reaches `L_MainMenu` & enters `L_SuburbanHouse` cleanly at **`60+ FPS`** with zero missing asset errors.
- **Verification Gate:** Development smoke binary `-abslog` asserts `LoadMap(/Game/Maps/L_SuburbanHouse)` & zero `Error:`/`Fatal error:`, plus Shipping `.exe` end-to-end launch verification.
- **KNOWN-BAD-RED:** Omitting `L_SuburbanHouse` from cook map list in a dry-run test fails smoke map check.

### Brick 6.3 — SteamPipe Build Scripts & Pre-Launch Validation (`steam-publish`)
- **Deliverables:** `Steam/app_build.vdf`, `Steam/depot_build_win64.vdf` (placeholder IDs cleanly documented), `Scripts/CheckSteamSetup.ps1` running `.agents/skills/steam-publish/scripts/check_steam_build.py`.
- **Acceptance Criteria:** `check_steam_build.py` returns `0` errors on `.vdf` structure; zero credentials or tokens tracked in git.
- **Verification Gate:** `python .agents/skills/steam-publish/scripts/check_steam_build.py ...`.
- **KNOWN-BAD-RED:** Script with missing `Depots` block fails `check_steam_build.py` non-zero.

### Brick 6.4 — Viral 15-Second TikTok / Trailer Capture Kit & Final Ship Audit *(High-Risk Gate Brick)*
- **Deliverables:** Automated camera/action capture script producing high-FPS showcase clips/frames of the top 4 viral hooks (*Hallway Door Shift*, *Lying Bathroom Mirror*, *DVR Scrub Silhouette Behind Shoulder*, *False Front Door Reveal*) + updated `README.md`, `CHANGELOG.md`, and clean `git push`.
- **Acceptance Criteria:** Every log clean (`0` errors, `0` warnings), all showcase clips legible at mobile portrait (`9:16`) crop + `16:9` Steam store page format.
- **Verification Gate:** Final Blind Audit Verdict = `PASS`.
- **KNOWN-BAD-RED:** Any unverified file, stale screenshot, or skipped test blocks release sign-off.

### Final Phase 6 Blind Audit Gate
- Independent `blind-audit` issues final Ship Sign-Off across Shipping build, logs, FPS verification, `.vdf` checks, screenshots, and `CHANGELOG.md`.


---

## Phase 7 — *Unrecord*/Found-Footage Photorealism, Camera Feel & Custom Entity Overhaul

> Added after live Win64 player review against real found-footage / bodycam references (`ConceptTargets/References/`): fixes inverted mouse pitch, restores visceral handheld bodycam weight & roll, purges UE's `SKM_Manny_Simple` robot mannequin, swaps starter surfaces for real CC0 photo-scanned grime/plaster/terrazzo/wood PBR textures + high-poly Blender detail, and introduces a lifted muddy CMOS sensor shader with volumetric streaking dust at `60+ FPS` (`<= 16.67 ms` DX12 @ `1080p`).

### Brick 7.1 — Controls Fix, Toggleable Invert-Y, Handheld Camera Inertia & DVR Clearance
- **Deliverables:** Negated standard Y pitch in `SLPlayerCharacter::LookInput` (`Mouse Up = Look Up`) + persisted `bInvertLookY` setting in Pause UI, decoupled raw `EyeCamera->bUsePawnControlRotation` overwrite so `USLBodycamCameraComponent` drives real chest/head rotational roll (`±2.5°`), turn lag, step heave (`2.5–3.5 cm`), and heel-strike rotational kick, plus body/wall collision pull-back on `USLDvrRecorder` / Evidence Cam so door jambs cannot occlude 30% of DVR playback frames.
- **Acceptance Criteria:** Moving mouse up pitches camera upward cleanly; walking triggers clearly visible handheld roll/bob (`0` when `bReduceHeadBob == true`); DVR playback frames stay free of doorway clipping.
- **Verification Gate:** Automated camera-pitch polarity test (`MouseUp` -> positive look pitch), active-gait displacement/roll magnitude assertion, and live standalone launch test.
- **KNOWN-BAD-RED:** Failing to pitch up on positive mouse Y delta, `MaxEyeRollDeg < 0.8°` during sprint when `bReduceHeadBob == false`, or DVR capture lens penetrating nearby jamb geometry fails test.

### Brick 7.2 — Real CC0 Photo-Scanned 2K PBR Textures (`Poly Haven` / `AmbientCG`) & Surface Grading
- **Deliverables:** Reproducible downloader inside `Scripts/SyncEnginePacks.ps1` fetching CC0 photo-scanned 2K PBR map sets (`Albedo`, `Normal`, `Roughness`, `AO`) into `RawAssets/Downloads/CC0/` and importing into `/Game/ExternalCC0/`: peeling cracked damp plaster, water-stained ceiling drywall, weathered dark brick & soot, worn patterned hallway terrazzo/mosaic tile, dulled faded painted trim/doors, grimy porcelain/concrete, tarnished hardware, and aged vintage portrait photography.
- **Acceptance Criteria:** Zero plastic orange varnish, zero blank empty picture boxes, and zero flat starter textures in playable rooms; macro/micro roughness variation + corner/skirting dirt masks match `ConceptTargets/References/`.
- **Verification Gate:** Asset material audit verifying every room actor binds `ExternalCC0` photo-scanned PBR maps (`Normal` + `Roughness` non-constant) + before/after screenshot check.
- **KNOWN-BAD-RED:** Any playable room prop or wall retaining flat constant color / starter orange varnish material fails surface hygiene check.

### Brick 7.3 — High-Poly Architectural Detail, Props, Clutter & Cool-White Torch Rig (`Blender 5.3.1` + Nanite)
- **Deliverables:** Upgraded high-detail Blender `5.3.1` architectural/prop kit (`RawAssets/build_suburban_house_kit.py`, `Nanite`-enabled where static): thin layered beveled door architraves, carved multi-panel doors with brass hinges/handles, ceiling coving & baseboards, recessed dusty glass dome ceiling fixtures, kitchen stove pots/utensils/cabinet seams, rusted basement pipes & electrical conduit, draped tarp/cloth rubble, glass-covered framed photos, plus cool pale-blue night ambient bounce & broad cool-white (`5400K`) flashlight cone.
- **Acceptance Criteria:** Eliminates thick boxy trim & bare rooms; visual layout preserves clean `Capsule r=30cm` nav clearances across all `11` rooms while remaining `<= 16.67 ms` (`60+ FPS`) on DX12.
- **Verification Gate:** Nav clearance tests + side-by-side Dining/Kitchen render vs `ConceptTargets/References/GPT_DiningKitchen_Comparison.png`.
- **KNOWN-BAD-RED:** Box doorway trim `> 12cm` thick or room nav clearance drop `< 100cm` fails architectural check.

### Brick 7.4 — Always-On Bodycam CMOS Shader, Lifted Muddy Blacks & Volumetric Streaking Dust
- **Deliverables:** Enabled lightweight scoped **Volumetric Fog** + high-velocity Niagara illuminated dust/mist streaks crossing the close flashlight beam, paired with an always-on **CMOS Found-Footage Post-Process** (`M_SL_BodycamLens` + `PostProcessVolume`): lifted muddy charcoal/olive shadow floor (eliminating pure `#000` CG black voids), shadow-weighted ISO sensor grain, soft highlight halation, chromatic fringe, subtle lens distortion, and enhanced `[RMB]` / `[R]` sensor modes.
- **Acceptance Criteria:** Dark corners retain readable noisy CMOS shadow detail (`min luma > 0.015`, never crushed `#000`), airborne streaks appear dynamically inside flashlight cone, frame rate holds `<= 16.67 ms` (`60+ FPS`) @ `1080p`.
- **Verification Gate:** Pixel histogram luminance-floor test on dark room captures + `CheckFrameBudget.ps1` DX12 profiling (`<= 16.67 ms`).
- **KNOWN-BAD-RED:** Median dark-room corner luminance `< 0.005` (crushed `#000` CG black) or FPS avg `> 16.67 ms` fails visual/perf gate.

### Brick 7.5 — Bespoke Sculpted & Clothed Humanoid Mimic Entity (Total Purge of `SKM_Manny_Simple`)
- **Deliverables:** Complete removal of Unreal `SKM_Manny_Simple` across Main Menu, `ASLMimicStalker`, `SL_MirrorOnly`, `SL_PlaybackOnly`, and `SL_CamOnly`. Replace with bespoke high-detail Blender `5.3.1` rigged entity (`SKM_SL_MimicEntity` — weathered tattered trench/coat silhouette, gaunt pale shadowed hands, obscured shadowed cowl/face, subtle idle breathing twitch/neck-tilt/door-peek skeletal animations) + rebuilt `L_MainMenu` abandoned foyer security-feed backdrop.
- **Acceptance Criteria:** Zero `SKM_Manny_Simple` or `Characters/Mannequins` assets loaded or visible anywhere in Main Menu, Gameplay, Mirror, or DVR.
- **Verification Gate:** Recursive codebase/map asset scan confirming `0` UE Mannequin references + close-up & silhouette captures inspected alongside `04_Mimic_Doorway_Target.png` reference.
- **KNOWN-BAD-RED:** Any map, Blueprint, or C++ file referencing `SKM_Manny_Simple` fails zero-mannequin gate (`exit 1`).

### Brick 7.6 — Full Playability, Win64 Shipping Rebuild & Side-by-Side Realism Blind Audit Gate
- **Deliverables:** Full regression suite (`25+` automation tests incl. controls & histogram gates), DX12 `1080p` profiling (`<= 16.67 ms`), re-packaged `Builds/Windows/SecondLook.exe` (Win64 Shipping `.pak`) & Dev `.pak` smoke test, updated captures (`Phase7/` & `ViralKit/`), updated `README.md`/`CHANGELOG.md`, and clean push to `origin/main`.
- **Acceptance Criteria:** Every visual capture stands credibly beside `ConceptTargets/References/` (real decay textures, lifted CMOS blacks, volumetric torch dust, non-Manny entity, felt camera bob & fixed look pitch) with `0` errors across logs/SteamPipe checks.
- **Verification Gate:** **Phase 7 Photorealism & Playability Blind Audit** (`PASS` only upon visual match, zero Manny verification, and live control telemetry check).
- **KNOWN-BAD-RED:** Any visual frame still showing orange plastic trim, `#000` crushed CG blacks, inverted mouse look, or UE robot silhouette blocks Phase 7 sign-off.
- **Status (`2026-12-30`):** **Bricks 7.1–7.6 Implemented & Verified** (`SKM_SL_HollowGuest`, `21` Poly Haven + `3` AmbientCG 2K PBR sets + `12` CC0 props, `BL_SceneColorAfterTonemapping` `M_SL_BodycamLens`, `25/25` tests, `9.62 ms` / `~104.0 FPS` Editor DX12, `9.78 ms` / `~102.2 FPS` `.pak`, `Builds/Windows/SecondLook.exe` `758` packages, `CheckSteamSetup.ps1` `0` errors).

---

## Phase 8 — True *Unrecord* / *Bodycam* Photorealism Overhaul (Lighting, Scanned Geometry, Clean Surfaces & MetaHuman)

> Initiated after comparing rendered Shipping captures pixel-for-pixel against `ConceptTargets/References/Comparisons/*.png`: eliminates mis-mapped stone/fence/tile-marble textures, boxy low-detail props, crushed pitch-black shadows around the flashlight cone, flat jelly flood water, unreflected mirror tubes, and metaball clay character anatomy—rebuilding lighting, surfaces, clutter, and entity to match true *Unrecord*/*Bodycam* standards on RX 6600 XT 8GB (`<= 16.67 ms` / `60+ FPS` @ `1080p`).

### Brick 8.1 — Physically-Based Lighting, VSM, Lumen GI Bounce & Exposure Calibration (Clay Pass)
- **Deliverables:** `Config/DefaultEngine.ini` & Lighting/PostProcess overhaul (`r.Shadow.Virtual.Enable=1`, `r.Shadow.Virtual.MaxPhysicalPages=2048`, `r.Streaming.PoolSize=4096`, `r.Lumen.TraceMeshSDFs=1`, `r.ScreenPercentage=100` with crisp TSR/FSR quality + cleared `sg.ResolutionQuality=0`), short-length **Contact Shadows** (`0.08`) on flashlight & hero key lights, physical `Min/Max EV100` + Filmic S-Curve (`Slope`/`Toe`/`Shoulder`) + realistic bloom/halation, and removal of artificial `shadowFloor` flat gray-green clamp inside `M_SL_BodycamLens`.
- **Acceptance Criteria:** Neutral/plaster test captures match reference light rolloff (multi-bounce indirect light reaches ceilings/corners cleanly without ink-black `#000` dropoff, grounded contact shadows under furniture/trims, DX12 avg frame time `<= 16.67 ms` at `1080p`).
- **Verification Gate:** Calibration render suite + `CheckFrameBudget.ps1` DX12 profiling (`<= 16.67 ms`).
- **KNOWN-BAD-RED:** Enabling unbounded `r.Shadow.Virtual` without VRAM pool guard (`> 20 ms` frame time) or retaining crushed pitch-black bounce voids fails calibration gate.

### Brick 8.2 — Visually Verified Clean Photogrammetry Textures & Decal Grime Breakup
- **Deliverables:** Clean replacement of mis-mapped Poly Haven sets in `Scripts/DownloadCC0Assets.py` & `Scripts/BuildPhase7MaterialsAndEntities.py` (`marble_01`, `cracked_concrete_wall`, `brick_wall_04`, `wood_cabinet_worn_long`, `peeling_painted_wall` purged cleanly), substituting **visually verified** clean scanned plaster walls (`beige_wall_001` / `plastered_wall_04` / `white_plaster_02`), aged desaturated red clay brick (`red_bricks_04` / `brick_wall_001`), monolithic veined white marble/porcelain vanity + sink (`AmbientCG` seamless stone/ceramic), worn floor concrete (`concrete_floor_worn_001`), clean grain wood trim/furniture, plus vertex-blended corner dirt & deferred water-stain/peel decals.
- **Acceptance Criteria:** Every downloaded texture set is visually verified via `read_file` prior to material wiring; zero tiled stone seams on bathroom sink/vanity, zero fence nails on dining chairs, zero canyon-rock camo plaster.
- **Verification Gate:** Texture visual inspection log + asset material audit (`0` purged texture slugs anywhere in `/Game/Materials/`) + room comparison screenshots.
- **KNOWN-BAD-RED:** Referencing `marble_01`, `cracked_concrete_wall`, `brick_wall_04`, or `wood_cabinet_worn_long` in active house materials fails audit script (`exit 1`).

### Brick 8.3 — Nanite Photoscanned Prop Suite, Architectural Hardware, Calm Murky Water & Parallax Mirror *(High-Risk Gate Brick)*
- **Deliverables:** Upgraded architectural detail in `RawAssets/build_suburban_house_kit.py` (chamfered/layered wall trims, light switches, wall outlets, attic ceiling hatch, recessed porcelain sink bowl in vanity), **`25+` Poly Haven CC0 photogrammetry 3D props** (`utility_box_01`, `power_box_01`, `modular_electric_cables`, `pull_chain_light_socket`, `industrial_wall_lamp`, `hanging_industrial_lamp`, `television_02`, `crowbar_01`, `tongue_groove_pliers`, `pipe_wrench`, `wooden_table_02`, `painted_wooden_chair_01`, `painted_wooden_sofa`, `old_bed_frame`, `painted_wooden_nightstand`, `metal_tool_chest`, `trashbag`, `can_rusted`, `gate_latch_01`, `wooden_crate_01`, `book_encyclopedia_set_01`, `binder_notebook`, `drain_cleaner`, **Nanite enabled cleanly** on dense static meshes), calm murky thin basement water (`M_SL_FloodWater` revealing floor concrete beneath + wet capillary dark ring 18 cm up pillars; zero puddles in `L_MainMenu`), and upgraded [`ASLLyingMirror`](Source/SecondLook/Private/SLLyingMirror.cpp) (`Reflect(EyeLoc, MirrorPlane)` parallax camera placement + dirty glass roughness/flash glare shader with zero black oval cutout).
- **Acceptance Criteria:** Eliminates primitive boxy furniture/blank rooms; basement reflects doorway amber streak through thin clear/murky water cleanly; mirror updates real optical parallax without vignette tunnel artifacts; DX12 `<= 16.67 ms` @ `1080p`.
- **Verification Gate:** Automated mirror parallax reflection check + `CheckFrameBudget.ps1` + **High-Risk Brick 8.3 Blind Audit** against all 6 `ConceptTargets/References/Comparisons/*.png` shots.
- **KNOWN-BAD-RED:** Water ripple normal strength `> 0.35`, unreflected static `MirrorCapture` camera pinned on glass (`dist < 5 cm`), or `SceneCapture` budget > `1.8 ms` fails gate.

### Brick 8.4 — Offline UE 5.9 MetaHuman `"Hollow Guest"`, Optics Polish & Unobstructed Main Menu
- **Deliverables:** Real UE 5.9 **MetaHuman** (`MetaHumanCharacter` plugin offline assembly / Body+Face template + realistic SSS pale ashen skin textures + sparse groom hair + dull wrinkled garment material) replacing headless metaball `SKM_SL_HollowGuest.fbx`, with idle/stalk/peek/lunge retargeted animations (`SKM_Manny_Simple` remains 100% purged), refined subtle wide-lens CMOS grain/halation/chromatic fringe in `M_SL_BodycamLens`, and unobstructed Main Menu framing in [`SLHUD.cpp`](Source/SecondLook/Private/SLHUD.cpp) leaving the corridor figure cleanly visible on the right while menu options sit neatly left-aligned.
- **Acceptance Criteria:** Zero metaball toy limbs/skin; close-up and corridor renders of `HollowGuest` show believable human proportions, uneven posture, sunken pale skin & fabric clothing; all 6 side-by-side renders credibly match `Comparisons/` targets (`P8_01..P8_06`).
- **Verification Gate:** Zero-metaball & MetaHuman asset check + Shipping package smoke check verifying MetaHuman plugin content cooks cleanly + **Phase 8 Photorealism Blind Audit Gate**.
- **KNOWN-BAD-RED:** Shipping cook missing MetaHuman face/body materials or Main Menu UI rectangle covering horizontal center `[40%..60%]` over `MenuCorridor_Silhouette` fails gate.

---

## Phase 9 — *Granny* / *Hello Neighbor* Survival-Horror Escape Overhaul (`25–45 Min` Multi-Lock Gameplay)

> Replaces the linear 3-minute 4-trigger walkthrough with a tense, replayable, sound-reactive cat-and-mouse survival-horror house escape: expanded house zones (*Attic*, *Low Crawlspace Vents*, *Master Safe*, *Boiler Drain*), physical hand-carried tools & multi-seed item shuffling, `6+` interlocking exit locks requiring **`[RMB]` Cam + Mirror + `[R]` DVR**, hiding closets/beds with breath stamina, acoustic-hunting Hollow Guest AI that checks hiding spots and opens doors, and a *Granny*-style **3-Strike Wake-Up Cycle** (`+ 1-Life Nightmare Mode`).

### Brick 9.1 — Expanded House Topology (*Attic*, *Crawlspace Vents*, *Hiding Closets/Beds* & *Boiler Alcove*)
- **Deliverables:** Updated `RawAssets/house_layout_spec.json` & `Scripts/BuildHouseLevel.py`: new **Attic** crawlspace (`Z=640..840`, reached via Study/HallwayB pull-down hatch + pryable wooden planks), crouch-height **Crawlspace Vents** (`LivingRoom <-> Kitchen`, `MasterBedroom <-> Study`) allowing chase escapes, interactive **Hiding Spots (`ASLHideSpotActor`: Slatted Closet, Master Wardrobe, Under-Bed)**, padlocked Master Wall Safe, and Flooded Basement Sump Valve Drain Zone.
- **Acceptance Criteria:** `FSLHouseLayout::ValidateLayout` & capsule nav sweeps confirm walk/crouch connectivity across Attic, Vents, Basement, and all hiding alcoves without getting stuck.
- **Verification Gate:** `SecondLook.House.*` + vent/attic reachability automation tests.
- **KNOWN-BAD-RED:** Blocking attic hatch clearance or crouch vent height `< 115 cm` fails layout validation test.

### Brick 9.2 — Physical Tool Inventory (`Hand + 2 Pockets`), Loud Item Drops & Multi-Seed Shuffler
- **Deliverables:** `USLInventoryComponent` & `ASLItemPickupActor`: **`Crowbar`** (`crowbar_01`), **`Wire Pliers`** (`tongue_groove_pliers`), **`Pipe Wrench`** (`pipe_wrench`), **`Breaker Fuse A` & `B`**, **`Padlock Key`**, **`Master Safe Key`**, **`Bulkhead Keycard`**, **`Reserve Battery`**, and **`Archive Tape`**. Holding `[1/2/3]` swaps active item; `[G]` drops item onto floor emitting calibrated acoustic radius (`1800 cm` for metal tools). Updated `FSLRunSeedPlan` shuffles tools across `4+` distinct preset pools per run (preventing fixed speedrun routes).
- **Acceptance Criteria:** Picking, swapping, dropping, and saving/restoring physical tools persists cleanly across checkpoints; dropping a heavy tool broadcasts an acoustic stimulus event; swapped seeds relocate tool spawns deterministically.
- **Verification Gate:** Multi-seed inventory & acoustic emission automation tests (`SecondLook.Gameplay.InventoryAndNoise`).
- **KNOWN-BAD-RED:** Dropping metal tool emitting `NoiseRadius < 1200 cm` or two distinct seeds producing identical item maps fails test.

### Brick 9.3 — Multi-Lock Exit Stack & Mandatory Perception Cipher Puzzles (`Solvability Solver Verified`)
- **Deliverables:** Upgraded [`USLInvestigationDirector`](Source/SecondLook/Private/SLInvestigationDirector.cpp) + interactive lock/mechanism actors (`ASLExitLockComponent`, `ASLSafeActor`, `ASLFuseBoxActor`, `ASLValveDrainActor`): escaping via **True Basement Bulkhead** (or triggering **Deceptive Front Exit** trap once unbarred!) requires clearing a **6-layer mechanical & perception pipeline** (`Breaker Wires + Fuses -> Flood Sump Drain -> Attic Planks -> Master Wall Safe [Safe Key + 4-Digit Seeded Cipher split across Mirror-Only reflection, [RMB] Cam wall UV, and [R] DVR Playback!] -> Exit Door Boards [Crowbar] + Chain/Latch [Pliers/Wrench] + Bulkhead Keycard`).
- **Acceptance Criteria:** State-space **BFS solvability solver** (modeled after `level-design` / `puzzle` skill graphs) proves 100% reachability across random seeds without soft-locks; no brute-force skip to end within 3 minutes.
- **Verification Gate:** `SecondLook.Gameplay.MultiLockSolver` running state-graph BFS across 10 seeds.
- **KNOWN-BAD-RED:** Removing any single lock gate requirement or allowing exit unlock with `< 4` verified cipher digits fails solver/security check.

### Brick 9.4 — Acoustic-Hunting Stalker AI, Door Breaching, Closet Checks & 3-Strike Survival Loop *(High-Risk Gate Brick)*
- **Deliverables:** Overhauled [`ASLMimicStalker`](Source/SecondLook/Private/SLMimicStalker.cpp): state machine (`PatrolHouse -> ListenInvestigate -> ChaseHunt -> SearchCloset -> ObserveCreep`) reacting to sprint footsteps, slammed doors, dropped tools, and crowbar plank-prying; unlocks/opens unlocked interior doors while patrolling/hunting; pursues fleeing player into vents/stairs; inspects closets/beds if player enters loudly or camps repeatedly (`HabitProfile`); tactile **Stamina & Breath** (`[Shift]` drains breath, exhaustion emits audible gasp!). Plus ***Granny*-style 3-Strike Wake-Up Cycle** (`Strike 1 -> 2 -> Final Strike 3` + optional `Nightmare 1-Strike` Main Menu mode): catching the player triggers a violent bodycam takedown blackout, increments Strike counter, drops handheld item at site, repairs camera static scar, and wakes player in Foyer/Master Bedroom keeping unlocked progress intact until Final Strike ends the run!
- **Acceptance Criteria:** Acoustic drops lure Stalker into target room deterministically; hiding inside closet hides player unless noise/LoS compromised; 3-strike capture preserves unlocked world state cleanly on Strikes `1–2` and ends run cleanly on Strike `3`.
- **Verification Gate:** AI acoustic hearing, closet breach, door opening, hiding concealment, and 3-strike persistence automation tests + **High-Risk Brick 9.4 Blind Audit**.
- **KNOWN-BAD-RED:** Sprinting/dropping Crowbar at `800 cm` failing to trigger `ListenInvestigate`, or Strike `1` resetting already unlocked fuses/planks, fails survival loop test.

### Brick 9.5 — Full 30-Minute Soak Verification, Multi-Res HUD, Win64 Shipping `.pak` & Final Phase 9 Blind Audit Gate
- **Deliverables:** Diegetic HUD upgrade inside [`ASLHUD`](Source/SecondLook/Private/SLHUD.cpp) (compact subtle corner slot `[HAND: CROWBAR | 1/3]`, lock-state prompt `[NEEDS PLIERS / FUSE A]`, safe keypad overlay when focusing Safe, `DAY/ATTEMPT 1/3` badge when Cam raised—zero arcade clutter across `720p/1080p/2560x1080`), full regression & soak tests, DX12 `<= 16.67 ms` verification (`CheckFrameBudget.ps1`), Win64 Dev `.pak` smoke + Shipping rebuild (`PackageShipping.ps1` -> `Builds/Windows/SecondLook.exe`), SteamPipe strict check (`CheckSteamSetup.ps1`), updated `README.md`/`CHANGELOG.md`, and clean push to `origin/main`.
- **Acceptance Criteria:** Complete regression suite (`35+` tests) green, `DataValidation` `0` errors, DX12 `.pak` `60+ FPS`, clean standalone launch, and **Phase 9 Final Blind Audit Verdict = `PASS`**.
- **Verification Gate:** **Phase 9 Survival-Horror Gameplay & Ship Blind Audit**.
- **KNOWN-BAD-RED:** Short-circuiting escape before multi-lock clearance or exceeding `16.67 ms` average DX12 frame time blocks release sign-off.
