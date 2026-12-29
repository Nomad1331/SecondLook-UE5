"""
Second Look — Phase 4 Live Eye vs [R] DVR Scrub & Mimic Dark Corridor Captures
===============================================================================
Captures 3 PIE frames verifying Bricks 4.1, 4.2 & 4.3:
  - P4_LiveEye_EmptyHall.png         (HallwayA Eye-View -> empty hall; PlaybackOnly strictly hidden)
  - P4_DvrScrub_RevealsIntruder.png  (Hold [R] + scrub back -> DVR LCD reveals PlaybackOnly intruder!)
  - P4_MimicDarkCorridor.png         (Uncanny dark MimicStalker_Main silhouette frozen in Living->HallA threshold)
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase4")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P4_CAPTURE_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w=1920, h=1080):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P4_CAPTURE: Snapping {filename} at {w}x{h}")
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
        p.set_dvr_scrub_active(False)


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
        state["phase"] = "pose_hall"
        state["wait"] = 0
    elif phase == "pose_hall" and gw is not None and state["wait"] == 5:
        # Stand at south end of HallwayA looking North (+Y, yaw=90) while DvrRecorder captures frames cleanly
        set_pose(gw, 10.0, -290.0, 92.0, -2.0, 90.0)
    elif phase == "pose_hall" and gw is not None and state["wait"] in (15, 25, 35, 45):
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if p and pc and p.get_editor_property("DvrRecorder"):
            dvr = p.get_editor_property("DvrRecorder")
            eye = p.get_editor_property("EyeCamera")
            dvr.capture_next_slot(float(state["wait"]) * 0.25, eye.get_world_location(), pc.get_control_rotation(), True)
    elif phase == "pose_hall" and gw is not None and state["wait"] >= 60:
        snap("P4_LiveEye_EmptyHall.png")
        state["phase"] = "dvr_scrub"
        state["wait"] = 0
    elif phase == "dvr_scrub" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_dvr_scrub_active(True)
            p.step_dvr_scrub(-2)
    elif phase == "dvr_scrub" and gw is not None and state["wait"] >= 35:
        snap("P4_DvrScrub_RevealsIntruder.png")
        state["phase"] = "mimic_corridor"
        state["wait"] = 0
    elif phase == "mimic_corridor" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_dvr_scrub_active(False)
        # Open D_Living_HallA & pose MimicStalker_Main peeking eerily out from the dark Living Room edge!
        door_cls = unreal.load_class(None, "/Script/SecondLook.SLDoorActor")
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, door_cls):
            if d.get_editor_property("DoorId") == "D_Living_HallA":
                d.set_door_open_fraction(0.85, True)
        stalker_cls = unreal.load_class(None, "/Script/SecondLook.SLMimicStalker")
        for s in unreal.GameplayStatics.get_all_actors_of_class(gw, stalker_cls):
            s.reset_stalker(unreal.Vector(-108.0, 128.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-35.0))
        set_pose(gw, 55.0, -40.0, 92.0, 1.0, 136.0)  # Aim beam diagonally NW toward Living doorway threshold
    elif phase == "mimic_corridor" and gw is not None and state["wait"] >= 45:
        snap("P4_MimicDarkCorridor.png")
        state["phase"] = "end_pie"
        state["wait"] = 0
    elif phase == "end_pie" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "done"
        state["wait"] = 0
    elif phase == "done" and state["wait"] >= 20:
        finish()


state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)
