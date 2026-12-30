# Project Context — SECOND LOOK (UE 5.9)

> **Working Title:** *Second Look* (verified free of Steam *horror game* conflicts as of 2026-12-29; only an unrelated Steam utility overlay shares the phrase)  
> **Genre:** Photorealistic First-Person Psychological & Bodycam Perception Horror  
> **Engine:** Unreal Engine `5.9.0` (C++ Primary + Minimal Blueprints, Forward/Deferred SM6)  
> **Status:** **Phase 8–9 In Progress (`Photorealism & Granny/Hello-Neighbor Survival-Horror Overhaul`)**

---

## 1. Core Creative Vision & Differentiation

> *"Don't trust what you saw the first time. Don't trust the recording either."*

### The Three-Layer Psychological Hook (`A + B + C`)
1. **Natural *Unrecord* Eye-View + On-Demand Evidence Camera:**
   - By default, the player explores through realistic human vision (subtle handheld inertia, natural dark-room eye adaptation, crisp narrow flashlight cone, minimal HUD).
   - Raising the **Evidence Cam (`[RMB]`)** or reviewing the **12-second DVR ring (`[R]`)** switches perspective to a chest/handheld wide-angle bodycam sensor—creating an unforgettable contrast between **what your eyes think is in the room** and **what the camera / mirror actually captures**.
2. **Perception-Breaking House (`Look-Away Rules` & `Lying Mirrors`):**
   - **Observer Lock:** Objects and entities stared at directly (`dot >= 0.616` / `±52 deg` cone with LOS) behave completely normally. `0.25 <= dot < 0.616` acts as a peripheral hysteresis guard (stays locked so objects never pop near screen edges).
   - **Peripheral Shift:** Look away from an unlatched doorway, portrait, or hallway length (`dot < 0.25` OR occluded/unrendered), and subtle impossible state mutations occur silently behind you—never popping visibly on screen.
   - **Contradicting Reflections & Playback:** Mirrors (`SceneCapture2D`) and DVR playback selectively reveal `MirrorOnly` / `PlaybackOnly` entities standing directly behind your shoulder or hidden inside your favorite closet.
3. **"The Thing That Looks Human" (`Habit-Learning Mimic Stalker`):**
   - An unsettling human-proportioned figure hiding at corridor edges, seated silently in dark chairs, or peeking behind half-open doors.
   - **Anti-Uncanny-Valley Rule:** Never illuminated harshly at close range with stiff talking facial morphs; sculpted through silhouette lighting, backlit doorframes, peripheral motion, and grainy sensor playback.
   - **Behavioral Deception:** Tracks `HabitTelemetry` (`ClosetHideCount`, `RoomCampSeconds`, `BacktrackCount`, `PlaybackScrubCount`). If you camp a closet twice, it inspects the closet beside yours to bait panic—or waits in the doorway of the room you assume is "safe." Mimics audio timestamps of your own footsteps in rooms behind you.

---

## 2. Strictly Enforced Infrastructure & Drive Isolation (`I:` Only)

- **Repository Root:** `I:\Career\SecondLook_UE5` (isolated standalone `.git`; `git rev-parse --show-toplevel === I:/Career/SecondLook_UE5`).
- **Zero `C:` Drive Writes Policy:** All temporary build files, DDC, IDE caches, assets, and captures route to `I:`:
  - Engine Source & Binaries: `I:\Tools\UE_5.9_Src`
  - Derived Data Cache: `I:\Tools\UE_DDC`
  - Temp / LocalAppData: `I:\Tools\Temp`, `I:\Tools\LocalAppData`
  - Toolchain: `I:\Tools\VS_BuildTools` (writable MSVC `14.44.35230`; reads system Win11 SDK `10.0.26100.0` installed under read-only `C:\Program Files (x86)\Windows Kits\10`)
  - Procedural 3D Kit: `I:\Tools\Blender` (`Blender 5.3.1`)
  - Compiled UBT flags required on this workspace: `-NoUBA -NoAdaptiveUnity -DisableAdaptiveUnity`.

---

## 3. 60+ FPS Technical & Performance Specification

Lessons applied from RX 6600 XT 8GB verification, *Unrecord* / *Bodycam* UE5 pipelines, and comparing Phase 7 renders against `ConceptTargets/References/Comparisons/`:
- **Frame Budget Target:** **`<= 16.67 ms` (`60 FPS` sustained)** at `1920x1080` on DX12 (`stat unit`, `csvprofile` verification in Phase 8 & Phase 9).
- **Expanded Multi-Story Survival House:** 3-level Modern Suburban House + Basement + **Attic Crawlspace & Crouch Vents** (`Foyer, LivingRoom, Kitchen, Dining, HallwayA, HallwayB, Bathroom, MasterBedroom, Closet, Study, Attic, FloodedBasement`), interconnected for stealth loops and chase escapes while keeping tight indoor occlusion culling.
- **True *Unrecord* Photorealism Pipeline (`Phase 8` Targets):**
  - **Lighting & Shadows:** `r.Shadow.Virtual.Enable=1` (`r.Shadow.Virtual.MaxPhysicalPages=2048` VRAM-capped for 8GB GPUs), `r.Streaming.PoolSize=4096`, `r.Lumen.TraceMeshSDFs=1`, short-length **Contact Shadows** (`0.08`) on flashlight/key lights, native `r.ScreenPercentage=100` (with crisp TSR), physical `Min/Max EV100` + Filmic S-Curve (`Slope`/`Toe`/`Shoulder`) + realistic bloom/halation (zero artificial green/gray `shadowFloor` shader clamp).
  - **Clean Scanned Assets & Nanite Clutter:** Zero boulder/gravel/fence-nail/floor-tile texture mismatches (`beige_wall_001` / `plastered_wall_04`, desaturated red clay brick, monolithic marble/porcelain vanities, worn concrete); **`25+` Nanite-enabled Poly Haven photogrammetry clutter props** (switches, breakers, sagging electrical cables, lamps, tools, furniture); calm murky shallow basement water w/ capillary pillar stain (`0` water in Main Menu); optical reflected-eye parallax glass mirror (`Reflect(EyeLoc, MirrorPlane)`); offline UE 5.9 **MetaHuman** `"Hollow Guest"` (`SKM_Manny_Simple` & metaball dolls strictly prohibited).
- **Survival-Horror Gameplay Loop (`Phase 9` *Granny* / *Hello Neighbor* Targets):**
  - **Active Hand + 2 Pocket Slots:** Carry/drop noisy metal tools (`Crowbar`, `Wire Pliers`, `Pipe Wrench`, `Fuse A/B`, `Padlock Key`, `Safe Key`, `Bulkhead Keycard`, `Battery`, `Tape`).
  - **6-Layer Exit Security + Mandatory Perception Ciphers:** House power/wires -> Flood drain valve -> Nailed attic planks -> 4-digit Seeded Safe (`Mirror + [RMB] Cam + [R] DVR` clues) -> Barred/chained basement bulkhead escape (or deceptive Front Exit trap).
  - **Acoustic Stalker AI & 3-Strike Survival:** Sound propagation lures the Hollow Guest across rooms & unlocked doors; closet/wardrobe/under-bed hiding + breathing stamina; 3-Strike wake-up persistence (`+ Nightmare 1-Strike` toggle).

---

## 4. Canonical Controls Specification

| Action | Key / Mouse | Behavior |
|---|---|---|
| Move / Strafe | `W A S D` | Grounded realistic acceleration (`210 cm/s` walk, `380 cm/s` brisk/tense sprint) |
| Look | Mouse (raw delta) | Coupled with inertial camera spring lag (`Unrecord` body-weight feel) |
| Crouch / Slow Peek | `C` / `Left Ctrl` | Lowers eye height & footstep noise; enables peeking into closet slats |
| Sprint | `Left Shift` | Stamina-paced burst; loud footstep signature alerts Stalker & feeds audio mimicry |
| Flashlight | `F` | Tactile mechanical click; realistic narrow beam + subtle battery flicker during proximity |
| Raise Evidence Cam | `Right Mouse` (Hold) | Brings up wide-angle sensor view + timecode overlay (`REC ●`), reveals cam-only discrepancies |
| Scrub DVR Playback | `R` (Hold) + `A/D` or Mouse Wheel | Raises handheld screen and scrubs backward/forward across the rolling **12-second buffer** (`0.5s` freeze-frame inspection) |
| Interact / Hide / Lock | `E` | Smooth physical door push/crack, inspect evidence photos, enter/peek closets, flip breakers |
| Pause / Accessibility | `Esc` | Clean minimal pause UI (sensitivity, reduce motion/head-bob toggle, gamma calibration, atomic save) |

---

## 5. Installed Agent Skills Matrix (`28` Skills in `.agents/skills/`)

- **UE 5.9 Specialist Guides (`awesome-gamedev-agent-skills`):** `unreal-cpp-gameplay` (`TObjectPtr`, GC safety, `Tests/`), `unreal-enhanced-input`, `unreal-behavior-trees` (EQS/StateTree), `unreal-niagara` (dust motes, breath/rain, electrical arcs), `unreal-blueprints`, `unreal-packaging` (`RunUAT BuildCookRun -pak`, `DataValidation`).
- **Core Game Design & Quality:** `game-docs`, `game-loop`, `prototype-fast`, `level-design`, `puzzle`, `game-ai`, `ai-behavior-trees-utility-ai`, `camera-systems`, `game-feel`, `game-visuals`, `shader-programming`, `create-game-assets`, `audio-design`, `game-ui-ux`, `input-systems`, `dialogue-systems`, `save-systems`, `physics-tuning`, `procedural-gen`, `performance-optimization`, `steam-publish`, and `blind-audit`.

---

## 6. Art & Asset Provenance Rules

- **Permissive & Clean Sources Only:** `21` Poly Haven + `3` AmbientCG 2K CC0 PBR texture sets (`Albedos`, `NormalDX`, `ARM`/`Roughness`) + `12` CC0 3D props (`/Game/ExternalCC0/`, reproducibly downloaded via `Scripts/DownloadCC0Assets.py`), custom headless Blender `5.3.1` architectural/furniture kit & rigged `SKM_SL_HollowGuest` entity (`RawAssets/build_suburban_house_kit.py`, `RawAssets/build_hollow_guest.py`), oil portrait/grime textures (`Scripts/BuildPortraitAndDecalArt.py`), `M_SL_BodycamLens` SM6 CMOS shader, and UE `5.9.0` `StarterContent` ambient particles & brushed metal accents (zero `SKM_Manny_Simple` mannequins or orange starter wood varnish anywhere in packaged content).
- **Zero Shipped AI Slop Textures/Faces:** Every hero room (Dining/Kitchen brick & plaster, Hallway oil portraits, Bathroom slate tile & Mirror, Flooded Basement wet puddles & Breaker Hall) pairs world-space triplanar CC0 2K PBR maps with vertical damp wall staining and weathered `M_SL_TrimWood` / `M_SL_DarkWoodDoor` framing.
