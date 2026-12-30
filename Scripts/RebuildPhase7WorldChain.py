"""
Second Look — Phase 7 Single-Session World Rebuild Orchestrator
=================================================================
Runs the full idempotent rebuild sequence in one UnrealEditor-Cmd session:
  1. BuildPhase7MaterialsAndEntities (CC0 textures, props, HollowGuest, M_SL_*, M_SL_BodycamLens)
  2. BuildHouseLevel                 (3-level L_SuburbanHouse shell, trim, props, cool fog/lights)
  3. BuildPhase3Assets               (Anomalies, LyingMirrors, MirrorOnly_BathroomWatcher=HollowGuest)
  4. BuildPhase4Assets               (IMC look mappings, PlaybackOnly=HollowGuest, MimicStalker_Main)
  5. BuildPhase5Assets               (L_MainMenu brick/puddle/flashlight/HollowGuest + 4-Act clues + CamOnly=HollowGuest)
"""
import importlib.util
import os
import sys
import unreal

SCRIPTS_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

CHAIN = [
    "BuildPhase7MaterialsAndEntities",
    "BuildHouseLevel",
    "BuildPhase3Assets",
    "BuildPhase4Assets",
    "BuildPhase5Assets",
]


def run_step(mod_name: str):
    path = os.path.join(SCRIPTS_DIR, f"{mod_name}.py")
    spec = importlib.util.spec_from_file_location(mod_name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    unreal.log(f"SL_CHAIN: Executing {mod_name}.main()...")
    mod.main()


def main():
    for name in CHAIN:
        run_step(name)
    unreal.log("SL_P7_WORLD_CHAIN_OK=1")


if __name__ == "__main__":
    main()
