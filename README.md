# SECOND LOOK (Unreal Engine 5.9)

> *"Don't trust what you saw the first time. Don't trust the recording either."*

**Second Look** is a first-person psychological and bodycam perception horror game set inside a dense 11-room modern suburban home, built in Unreal Engine `5.9.0` around **natural *Unrecord*-style human eye-view**, an **on-demand Evidence Camera (`[RMB]`) & scrubbable 12-second DVR buffer (`[R]`)**, **look-away doorway/hallway contradictions**, **lying mirror reflections**, **CC0 photo-scanned 2K PBR surfaces + lifted CMOS optics + volumetric dust**, and a custom rigged **Hollow Guest (`SKM_SL_HollowGuest`)** Mimic stalker running at **`100+ FPS`** on `1920x1080` DX12.

---

## Core Mechanics & 4-Act Campaign Loop

- **Two-Layer Perception (`Eye-View` vs `Evidence Cam` / `12s DVR`):** Explore naturally through eye-view, hold **`RMB`** to raise the chest bodycam (`CamOnly` entities & sensor reticle), or hold **`R` + `A/D`/Wheel** to scrub backwards/forwards through a rolling 48-slot (`12s @ 4 Hz`) DVR ring containing `PlaybackOnly` evidence and intruders.
- **Observer-Locked Contradictions (`IsPlayerObserving`):** Stared-at rooms stay deterministic; peripheral/occluded doorways, portraits, and hallways shift silently behind you.
- **Lying Mirror Reflections (`ASLLyingMirror`):** `512x512` throttled `SceneCaptureComponent2D` bathroom/hallway reflections reveal `MirrorOnly` figures contradicting the empty room behind you (`<= 1.8 ms` GPU delta).
- **Habit-Learning Mimic Stalker (`ASLMimicStalker`):** Freezes silently when held in direct sight/light, tracks hiding and camp frequency (`FSLHabitProfile`), navigates cross-floor doorway graphs via BFS, and baits closets/doorways with recorded footsteps.
- **4-Act Seeded House Investigation & 4 Endings:** Restore power (`Act I`), recover family archive clues (`Act II`), decode DVR-only basement cipher (`Act III`), and disarm locks (`Act IV`) to reach **`Truth_Escaped`**, **`UncannyDoubt_Secret`**, **`Deceived_Loop`** (False Front Door trap), or **`Assimilated_Caught`**.

---

## Controls

| Action | Binding | Purpose |
|---|---|---|
| Move / Strafe | `W A S D` | Grounded indoor walk (`210 cm/s`) |
| Sprint | `Left Shift` | Brisk escape burst (`380 cm/s`) |
| Crouch / Stealth | `C` / `Left Ctrl` | Lowers eye height (`68 -> 38 cm`) & footstep volume |
| Flashlight | `F` | Primary narrow tactical beam (sole dynamic shadow-caster) |
| Interact | `E` | Push/peek hinged doors, inspect clues, toggle breaker/exit bulkhead |
| Evidence Cam | `Right Mouse` (Hold) | Wide-angle bodycam sensor revealing `CamOnly` anomalies |
| DVR Playback | `R` (Hold) + `A/D` or Wheel | Scrub rolling 12-second footage ring (`-11.75s` to `0.00s`) |
| Pause / Options | `Esc` | Sensitivity, `Invert Y`, gamma, `Reduce Head-Bob`, atomic `.tmp`/`.bak` save |

---

## Build, Verification & Packaging Commands (`I:` Drive Toolchain)

> All build caches (`TEMP`, `TMP`, `LOCALAPPDATA`, `UE_LocalDataCachePath`, `uebp_LogFolder`) route strictly to `I:\Tools\*` / `Saved\Logs\` via the project PowerShell scripts.

1. **CC0 Textures/Props + Full Automation + Validation (`25/25` tests):**
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts/DownloadCC0Assets.py
   powershell -ExecutionPolicy Bypass -File Scripts/RunSLPipeline.ps1
   ```
   Negative `KNOWN-BAD-RED` log & realism gate checks:
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts/RunSLPipeline.ps1 -SelfTest
   python Scripts/VerifyPhase7Realism.py
   ```
2. **DX12 `1920x1080` Frame-Budget Benchmark (`<= 16.67 ms`):**
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts/CheckFrameBudget.ps1 -MapName "/Game/Maps/L_SuburbanHouse" -CsvLabel "Phase7Final"
   powershell -ExecutionPolicy Bypass -File Scripts/CheckFrameBudget.ps1 -SelfTest
   ```
3. **Win64 Development Smoke `.pak` + Win64 Shipping Package (`Builds/Windows/`):**
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts/PackageShipping.ps1
   powershell -ExecutionPolicy Bypass -File Scripts/PackageShipping.ps1 -SelfTest
   ```
4. **SteamPipe VDF Validation & Preview Dry-Run:**
   - Update placeholder App/Depot IDs (`480` / `481`) in [`Steam/app_build.vdf`](Steam/app_build.vdf) and [`Steam/depot_build_win64.vdf`](Steam/depot_build_win64.vdf), remove `"Preview" "1"` when ready for live beta upload, then run:
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts/CheckSteamSetup.ps1
   powershell -ExecutionPolicy Bypass -File Scripts/CheckSteamSetup.ps1 -SelfTest
   ```
   Upload with Valve Steamworks `steamcmd` (never commit account credentials or login tokens):
   ```bat
   tools\ContentBuilder\builder\steamcmd.exe +login <build_account> +run_app_build ..\scripts\app_build.vdf +quit
   ```
5. **Phase 7 Found-Footage Visual Capture & Quantitative Realism Verification:**
   - [`Scripts/CapturePhase7Visuals.py`](Scripts/CapturePhase7Visuals.py) -> `Saved/Screenshots/Phase7/` (`1920x1080` MainMenu, Dining/Kitchen, Hallway Portraits, Mimic Doorway, Bathroom Mirror, Flooded Basement, Foyer Door, DVR Playback)
   - [`Scripts/VerifyPhase7Realism.py`](Scripts/VerifyPhase7Realism.py) -> shadow-floor & desaturation gate (`-SelfTest` `KNOWN-BAD-RED`)

---

## Verification Snapshot (Phase 7 Photorealism & Playability Ready)

- **Automation Suite:** `25/25` `Result={Success}` (`SecondLook.*` across Core, House, Camera, Audio, UI, Perception, DVR, AI, Campaign, RetryHygiene, ZeroMannequinAssetPurge, CmosShadowFloorContract)
- **Content Validation:** `DataValidation` `0` errors across `611` assets
- **Editor DX12 (`1920x1080`):** `9.62 ms` avg / `10.64 ms` p95 (`~104.0 FPS`)
- **Packaged Win64 Dev `.pak` (`1920x1080`):** `9.78 ms` avg / `10.83 ms` p95 (`~102.2 FPS`), clean `LoadMap(/Game/Maps/L_MainMenu)` and `LoadMap(/Game/Maps/L_SuburbanHouse)`
- **Win64 Shipping Archive (`Builds/Windows/SecondLook.exe`):** `758` cooked packages (`2536` chunks, `536.34 MiB` `SecondLook-Windows` IoStore + `3.69 MiB` `global`), standalone launch verified cleanly
- **SteamPipe VDF (`CheckSteamSetup.ps1 --strict`):** `0` errors, `0` warnings (`29` files / `792.3 MiB` staged under `Builds/Windows`)
- **Visual Realism (`VerifyPhase7Realism.py`):** `8/8` `1920x1080` captures pass (`p05_luma=0.0412..0.0605`, `mean_sat=0.162..0.233`), `KNOWN-BAD-RED` rejects `#000000` black & orange wash inputs

## Planning & Engineering Documents
- **[ROADMAP.md](ROADMAP.md)** — Phased execution roadmap (Pre-Phase 0 + Phases 0–7), acceptance criteria, `KNOWN-BAD-RED` gates, and Blind Audit checkpoints.
- **[PROJECT_CONTEXT.md](PROJECT_CONTEXT.md)** — Technical architecture, `60+ FPS` UE 5.9 rendering spec, `I:` drive isolation rules, controls, and installed 28-skill matrix.
- **[COMMERCIAL_MARKET_REPORT.md](COMMERCIAL_MARKET_REPORT.md)** — Verified 2024–2026 Steam indie horror benchmarks, discoverability thresholds, refund protection, pricing, and launch playbook.
- **[CHANGELOG.md](CHANGELOG.md)** — Append-only chronological ledger of planning, code, verification, and audit updates.

## Asset & Code Provenance
- C++ game systems (`Source/SecondLook/`), headless Blender `5.3.1` suburban architecture, beveled trim & custom rigged entity `SKM_SL_HollowGuest` (`RawAssets/`), `21` Poly Haven + `3` AmbientCG 2K CC0 PBR texture sets + `12` CC0 3D props (`/Game/ExternalCC0/`), museum oil portrait & grime textures (`Scripts/BuildPortraitAndDecalArt.py`), `M_SL_BodycamLens` CMOS optics, synthesized 48 kHz PCM SFX, and UE `5.9.0` `StarterContent` particles/hardware accents (zero `SKM_Manny_Simple` mannequins in levels/AI/UI).
