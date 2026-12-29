"""
Second Look — Phase 1 Interior Showcase & Playtest Capture
============================================================
Loads /Game/Maps/L_SuburbanHouse, waits cleanly for camera + Lumen/Exposure settle
BEFORE snapping each shot (zero camera/capture overlap), and tests PIE movement + [E] door toggle.
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase1")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P1_CAPTURE_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

SHOTS = [
    ("P1_Foyer.png", (-360.0, -385.0, 154.0), -4.0, 14.0),
    ("P1_HallwayA.png", (10.0, -290.0, 156.0), -4.0, 90.0),
    ("P1_Kitchen.png", (335.0, 155.0, 158.0), -9.0, 58.0),
    ("P1_BathroomMirror.png", (360.0, 315.0, 478.0), -4.0, 90.0),
    ("P1_FloodedBasement.png", (140.0, 380.0, -145.0), -8.0, -138.0),
]

state = {"idx": 0, "phase": "load", "wait": 0, "task": None, "tick_handle": None}


def set_cam(loc, pitch, yaw):
    key = level_sub.get_active_viewport_config_key()
    level_sub.set_level_viewport_camera_info(unreal.Vector(*loc), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw), key)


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
    idx = state["idx"]

    if phase == "load":
        level_sub.load_level("/Game/Maps/L_SuburbanHouse")
        set_cam(*SHOTS[0][1:])
        state["phase"] = "position"
        state["wait"] = 0
    elif phase == "position":
        if idx < len(SHOTS):
            name, loc, p, y = SHOTS[idx]
            if state["wait"] == 5:
                set_cam(loc, p, y)
            elif state["wait"] >= 50:
                path = os.path.join(OUT_DIR, name)
                unreal.log(f"SL_P1_CAPTURE: Snapping {name} at {loc}")
                state["task"] = auto_lib.take_high_res_screenshot(1920, 1080, path, delay=0.0, force_game_view=True)
                state["phase"] = "post_snap"
                state["wait"] = 0
        else:
            level_sub.editor_request_begin_play()
            state["phase"] = "pie"
            state["wait"] = 0
    elif phase == "post_snap" and state["wait"] >= 5:
        state["idx"] += 1
        state["phase"] = "position"
        state["wait"] = 0
    elif phase == "pie":
        gw = ue_sub.get_game_world() if ue_sub else None
        if gw is not None and 15 <= state["wait"] <= 45:
            p = unreal.GameplayStatics.get_player_character(gw, 0)
            if p:
                p.add_movement_input(p.get_actor_forward_vector(), 1.0, True)
        if gw is not None and state["wait"] == 50:
            p = unreal.GameplayStatics.get_player_character(gw, 0)
            if p:
                unreal.log(f"SL_P1_PIE_WALK: final_loc={p.get_actor_location()}")
                p.trigger_interact()
            level_sub.editor_request_end_play()
            state["phase"] = "done"
            state["wait"] = 0
    elif phase == "done" and state["wait"] >= 20:
        finish()


state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)
