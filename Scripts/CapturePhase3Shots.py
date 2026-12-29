"""
Second Look — Phase 3 Perception, Anomaly Shift & Lying Mirror Captures
=========================================================================
Captures 4 PIE frames verifying Bricks 3.2 & 3.3:
  - P3_BeforeShift_HallA.png       (Calm portrait facing East in HallwayA)
  - P3_AfterLookAway_Shifted.png   (Pan 180 deg West -> Director shifts portrait -> pan back East!)
  - P3_MirrorShowsFigure.png       (Bathroom sink facing Mirror_Bathroom -> shows Doorway Figure!)
  - P3_TurnedAround_EmptyHall.png  (Spun 180 deg South -> doorway is EMPTY in real eyes!)
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase3")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P3_CAPTURE_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w=1920, h=1080):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P3_CAPTURE: Snapping {filename} at {w}x{h}")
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


def set_pose(gw, x, y, z, pitch, yaw):
    p = unreal.GameplayStatics.get_player_character(gw, 0)
    pc = unreal.GameplayStatics.get_player_controller(gw, 0)
    if p and pc:
        p.set_actor_location(unreal.Vector(x, y, z), False, True)
        pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
        p.set_evidence_cam_raised(False)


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
        state["phase"] = "before_shift"
        state["wait"] = 0
    elif phase == "before_shift" and gw is not None and state["wait"] == 10:
        # Look straight East (Yaw=0) at HallA_Portrait_Anomaly_0 (104.2, 20, 165)
        set_pose(gw, -35.0, 20.0, 92.0, -2.0, 0.0)
    elif phase == "before_shift" and gw is not None and state["wait"] >= 50:
        snap("P3_BeforeShift_HallA.png")
        state["phase"] = "look_away"
        state["wait"] = 0
    elif phase == "look_away" and gw is not None and state["wait"] == 5:
        # Turn 180 deg West away from portrait so PerceptionDirector mutates HallA_Portrait_Anomaly_0 cleanly
        set_pose(gw, -35.0, 20.0, 92.0, -2.0, 180.0)
    elif phase == "look_away" and gw is not None and state["wait"] >= 35:
        # Turn back East (Yaw=0) after shift has fired
        set_pose(gw, -35.0, 20.0, 92.0, -2.0, 0.0)
        state["phase"] = "after_shift"
        state["wait"] = 0
    elif phase == "after_shift" and gw is not None and state["wait"] >= 35:
        snap("P3_AfterLookAway_Shifted.png")
        state["phase"] = "prep_bathroom"
        state["wait"] = 0
    elif phase == "prep_bathroom" and gw is not None and state["wait"] == 5:
        # Open D_HallB_Bathroom cleanly & ensure Mirror_Bathroom captures fresh reflections
        door_cls = unreal.load_class(None, "/Script/SecondLook.SLDoorActor")
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, door_cls):
            if d.get_editor_property("DoorId") == "D_HallB_Bathroom":
                d.set_door_open_fraction(0.88, True)
        set_pose(gw, 360.0, 390.0, 412.0, 1.0, 90.0)  # Stand at sink facing North into Mirror_Bathroom
    elif phase == "prep_bathroom" and gw is not None and state["wait"] >= 60:
        snap("P3_MirrorShowsFigure.png")
        state["phase"] = "turn_around"
        state["wait"] = 0
    elif phase == "turn_around" and gw is not None and state["wait"] == 5:
        set_pose(gw, 360.0, 390.0, 412.0, -2.0, -90.0)  # Spin 180 deg South toward D_HallB_Bathroom doorway
    elif phase == "turn_around" and gw is not None and state["wait"] >= 45:
        snap("P3_TurnedAround_EmptyHall.png")
        state["phase"] = "end_pie"
        state["wait"] = 0
    elif phase == "end_pie" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "done"
        state["wait"] = 0
    elif phase == "done" and state["wait"] >= 20:
        finish()


state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)
