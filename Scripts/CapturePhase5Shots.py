"""
Second Look — Phase 5 Main Menu, HUD Case Notes, Investigation & Ending Captures
=================================================================================
Captures 3 1080p PIE screenshots verifying Bricks 5.1, 5.2 & 5.3:
  - P5_MainMenu_1080p.png            (L_MainMenu dark analog corridor + menu overlay)
  - P5_InvestigationHUD_Act2_1080p.png (Study desk: Objective strip + [E] clue prompt + active Note card)
  - P5_EndingDeceivedOrRetry_1080p.png (Act 4 False Front Door trap -> Deceived Loop Ending + Retry/Menu)
"""
import math
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase5")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P5_CAPTURE_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load_menu", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w=1920, h=1080):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P5_CAPTURE: Snapping {filename} at {w}x{h}")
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

    if phase == "load_menu":
        assert level_sub.load_level("/Game/Maps/L_MainMenu"), "Failed loading L_MainMenu"
        state["phase"] = "start_menu_pie"
        state["wait"] = 0
    elif phase == "start_menu_pie" and state["wait"] >= 35:
        level_sub.editor_request_begin_play()
        state["phase"] = "snap_menu"
        state["wait"] = 0
    elif phase == "snap_menu" and gw is not None and state["wait"] >= 45:
        snap("P5_MainMenu_1080p.png")
        state["phase"] = "stop_menu_pie"
        state["wait"] = 0
    elif phase == "stop_menu_pie" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "load_house"
        state["wait"] = 0
    elif phase == "load_house" and state["wait"] >= 30:
        assert level_sub.load_level("/Game/Maps/L_SuburbanHouse"), "Failed loading L_SuburbanHouse"
        state["phase"] = "start_house_pie"
        state["wait"] = 0
    elif phase == "start_house_pie" and state["wait"] >= 40:
        level_sub.editor_request_begin_play()
        state["phase"] = "pose_act2"
        state["wait"] = 0
    elif phase == "pose_act2" and gw is not None and state["wait"] == 10:
        # Advance Act 1 -> Act 2 via Ev_Act1_Breaker, then frame Ev_Act2_Ledger dynamically inside its seeded room
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        ev2_loc = unreal.Vector(305.0, -432.0, 399.5)
        for ev in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLEvidenceActor):
            ev_id = ev.get_editor_property("EvidenceId")
            if ev_id == "Ev_Act1_Breaker":
                ev.interact_collect(p)
            elif ev_id == "Ev_Act2_Ledger":
                ev2_loc = ev.get_actor_location()

        # Choose clean interior room vantage ~95cm from Ev_Act2_Ledger aimed dead-center on its mesh
        eye_z = 480.0
        if ev2_loc.y > 450.0:  # Bathroom Vanity at (396, 504, 408)
            cam_pos = (ev2_loc.x, ev2_loc.y - 95.0, 412.0)
            horiz_dist, pose_yaw = 95.0, 90.0
        elif ev2_loc.x < -400.0:  # MasterBedroom Nightstand at (-545, 75, 387.5)
            cam_pos = (ev2_loc.x + 100.0, ev2_loc.y, 412.0)
            horiz_dist, pose_yaw = 100.0, 180.0
        else:  # Study Desk at (305, -432, 399.5)
            cam_pos = (ev2_loc.x, ev2_loc.y + 92.0, 412.0)
            horiz_dist, pose_yaw = 92.0, -90.0
        pose_pitch = math.degrees(math.atan2(ev2_loc.z - eye_z, horiz_dist))
        set_pose(gw, cam_pos[0], cam_pos[1], cam_pos[2], pose_pitch, pose_yaw)
    elif phase == "pose_act2" and gw is not None and state["wait"] >= 45:
        snap("P5_InvestigationHUD_Act2_1080p.png")
        state["phase"] = "pose_deceived"
        state["wait"] = 0
    elif phase == "pose_deceived" and gw is not None and state["wait"] == 10:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_evidence_cam_raised(True)
            p.set_evidence_cam_raised(False)
        for ev_id in ("Ev_Act2_Ledger", "Ev_Act3_DvrCipher"):
            for ev in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLEvidenceActor):
                if ev.get_editor_property("EvidenceId") == ev_id:
                    ev.interact_collect(p)
                    break
        # Stand at Front_FalseExit & trigger trapped front door escape attempt!
        set_pose(gw, -350.0, -455.0, 92.0, -4.0, -90.0)
    elif phase == "pose_deceived" and gw is not None and state["wait"] == 25:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.trigger_interact()
    elif phase == "pose_deceived" and gw is not None and state["wait"] >= 55:
        snap("P5_EndingDeceivedOrRetry_1080p.png")
        state["phase"] = "done"
        state["wait"] = 0
    elif phase == "done" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        finish()


def main():
    state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    main()
