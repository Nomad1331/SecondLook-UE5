"""
Second Look — Phase 2 Visual & Multi-Resolution UI Capture
=========================================================
Captures 4 PIE frames verifying Brick 2.2 (Eye-View vs Evidence Cam + CamOnly visibility)
and Brick 2.4 (Zero-Clutter HUD + Responsive Pause Menu across 1080p & 720p):
  - P2_EyeView_1080p.png      (1920x1080 clean natural vision, CamOnly entity HIDDEN)
  - P2_EvidenceCam_1080p.png  (1920x1080 [RMB] lens PP + REC [CAM_01] + CamOnly REVEALED)
  - P2_PauseMenu_1080p.png    (1920x1080 Pause/Settings overlay)
  - P2_PauseMenu_720p.png     (1280x720 Pause/Settings overlay via viewport resize)
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase2")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P2_CAPTURE_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w=1920, h=1080):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P2_CAPTURE: Snapping {filename} at {w}x{h}")
    state["task"] = auto_lib.take_high_res_screenshot(w, h, path, delay=0.0, force_game_view=False)
    state["wait"] = 0


def finish():
    if state["tick_handle"]:
        unreal.unregister_slate_post_tick_callback(state["tick_handle"])
        state["tick_handle"] = None
    with open(FLAG, "w", encoding="utf-8") as fp:
        fp.write("OK\n")
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


def tick(delta):
    state["wait"] += 1
    if state["task"] is not None:
        if not state["task"].is_task_done():
            return
        state["task"] = None
        state["wait"] = 0

    phase = state["phase"]
    gw = ue_sub.get_game_world() if ue_sub else None

    if phase == "load":
        level_sub.load_level("/Game/Maps/L_SuburbanHouse")
        state["phase"] = "start_pie"
        state["wait"] = 0
    elif phase == "start_pie" and state["wait"] >= 35:
        level_sub.editor_request_begin_play()
        state["phase"] = "pose_eye"
        state["wait"] = 0
    elif phase == "pose_eye" and gw is not None and state["wait"] == 20:
        # Place player inside HallwayA looking straight North at empty corridor vs revealed CamOnly entity
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if p and pc:
            p.set_actor_location(unreal.Vector(10.0, -290.0, 92.0), False, True)
            pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=-4.0, yaw=90.0))
            p.set_evidence_cam_raised(False)
    elif phase == "pose_eye" and gw is not None and state["wait"] >= 55:
        snap("P2_EyeView_1080p.png", 1920, 1080)
        state["phase"] = "raise_cam"
        state["wait"] = 0
    elif phase == "raise_cam" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_evidence_cam_raised(True)
    elif phase == "raise_cam" and gw is not None and state["wait"] >= 35:
        snap("P2_EvidenceCam_1080p.png", 1920, 1080)
        state["phase"] = "pause_1080"
        state["wait"] = 0
    elif phase == "pause_1080" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.toggle_pause_menu()
    elif phase == "pause_1080" and gw is not None and state["wait"] >= 40:
        snap("P2_PauseMenu_1080p.png", 1920, 1080)
        state["phase"] = "pause_720"
        state["wait"] = 0
    elif phase == "pause_720" and gw is not None and state["wait"] >= 15:
        snap("P2_PauseMenu_720p.png", 1280, 720)
        state["phase"] = "end_pie"
        state["wait"] = 0
    elif phase == "end_pie" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "done"
        state["wait"] = 0
    elif phase == "done" and state["wait"] >= 20:
        finish()


state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)
