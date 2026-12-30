"""
Second Look — Phase 6 Brick 6.1 Multi-Resolution UI & Mode Sweep (720p / 1080p / 2560x1080)
===========================================================================================
Captures 7 screenshots across 1280x720, 1920x1080, and 2560x1080 covering Main Menu,
Controls & Brief, Evidence Cam [RMB], DVR Scrub [R], and Pause UI.
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase6")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P6_MULTIRES_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load_menu", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w, h):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P6_MULTIRES: Snapping {filename} at {w}x{h}")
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
        assert level_sub.load_level("/Game/Maps/L_MainMenu")
        state["phase"] = "start_menu_pie"
        state["wait"] = 0
    elif phase == "start_menu_pie" and state["wait"] >= 35:
        level_sub.editor_request_begin_play()
        state["phase"] = "snap_720p_menu"
        state["wait"] = 0
    elif phase == "snap_720p_menu" and gw is not None and state["wait"] >= 45:
        snap("P6_720p_MainMenu.png", 1280, 720)
        state["phase"] = "open_controls_720p"
        state["wait"] = 0
    elif phase == "open_controls_720p" and gw is not None and state["wait"] == 5:
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if pc:
            hud = pc.get_hud()
            if hud:
                hud.set_editor_property("FocusedMenuIndex", 1)
                hud.activate_focused_menu_item()
    elif phase == "open_controls_720p" and gw is not None and state["wait"] >= 25:
        snap("P6_720p_ControlsBrief.png", 1280, 720)
        state["phase"] = "stop_menu_pie"
        state["wait"] = 0
    elif phase == "stop_menu_pie" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "load_house"
        state["wait"] = 0
    elif phase == "load_house" and state["wait"] >= 30:
        assert level_sub.load_level("/Game/Maps/L_SuburbanHouse")
        state["phase"] = "start_house_pie"
        state["wait"] = 0
    elif phase == "start_house_pie" and state["wait"] >= 40:
        level_sub.editor_request_begin_play()
        state["phase"] = "pose_cam_1080p"
        state["wait"] = 0
    elif phase == "pose_cam_1080p" and gw is not None and state["wait"] == 10:
        set_pose(gw, 10.0, -290.0, 92.0, -2.0, 90.0)
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_evidence_cam_raised(True)
    elif phase == "pose_cam_1080p" and gw is not None and state["wait"] in (15, 25, 35, 45):
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if p and pc and p.get_editor_property("DvrRecorder"):
            dvr = p.get_editor_property("DvrRecorder")
            eye = p.get_editor_property("EyeCamera")
            dvr.capture_next_slot(float(state["wait"]) * 0.25, eye.get_world_location(), pc.get_control_rotation(), True)
    elif phase == "pose_cam_1080p" and gw is not None and state["wait"] >= 55:
        snap("P6_1080p_EvidenceCam.png", 1920, 1080)
        state["phase"] = "snap_dvr_1080p"
        state["wait"] = 0
    elif phase == "snap_dvr_1080p" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_evidence_cam_raised(False)
            p.set_dvr_scrub_active(True)
            p.step_dvr_scrub(-2)
    elif phase == "snap_dvr_1080p" and gw is not None and state["wait"] >= 25:
        snap("P6_1080p_DvrScrub.png", 1920, 1080)
        state["phase"] = "snap_dvr_2560"
        state["wait"] = 0
    elif phase == "snap_dvr_2560" and gw is not None and state["wait"] >= 10:
        snap("P6_2560x1080_DvrScrub.png", 2560, 1080)
        state["phase"] = "snap_pause_720p"
        state["wait"] = 0
    elif phase == "snap_pause_720p" and gw is not None and state["wait"] == 5:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_dvr_scrub_active(False)
        gm = unreal.GameplayStatics.get_game_mode(gw)
        if gm:
            gm.set_pause_menu_open(True)
    elif phase == "snap_pause_720p" and gw is not None and state["wait"] >= 20:
        snap("P6_720p_PauseUI.png", 1280, 720)
        state["phase"] = "snap_pause_2560"
        state["wait"] = 0
    elif phase == "snap_pause_2560" and gw is not None and state["wait"] >= 15:
        snap("P6_2560x1080_PauseUI.png", 2560, 1080)
        state["phase"] = "done"
        state["wait"] = 0
    elif phase == "done" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        finish()


def main():
    state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    main()
