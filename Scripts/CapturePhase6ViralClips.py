"""
Second Look — Phase 6 Brick 6.4 Viral 15s Clip & Store Capsule Capture Kit (16:9 & 9:16)
=========================================================================================
Captures the 4 signature Second Look marketing hooks in both Steam Store 16:9 (1920x1080)
and mobile Shorts / TikTok 9:16 (1080x1920):
  1. Hallway Door Shift + Mimic Peer
  2. Lying Bathroom Mirror Reflection Contradiction
  3. Rolling 12s Bodycam DVR Intruder Reveal
  4. Act 4 Unlocked False Front Door Trap (Ending III)
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "ViralKit")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P6_VIRAL_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w, h):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P6_VIRAL: Snapping {filename} at {w}x{h}")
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
        assert level_sub.load_level("/Game/Maps/L_SuburbanHouse")
        state["phase"] = "start_pie"
        state["wait"] = 0
    elif phase == "start_pie" and state["wait"] >= 40:
        level_sub.editor_request_begin_play()
        state["phase"] = "hook1_setup"
        state["wait"] = 0

    # Hook 1: Hallway Door Shift + Mimic silhouette peeking through cracked Foyer->HallA door
    elif phase == "hook1_setup" and gw is not None and state["wait"] == 5:
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLDoorActor):
            if d.get_editor_property("DoorId") == "D_Foyer_HallA":
                d.set_door_open_fraction(0.42, True)
        for m in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLMimicStalker):
            m.reset_stalker(unreal.Vector(28.0, -305.0, 2.0), unreal.Rotator(pitch=0.0, yaw=180.0, roll=0.0))
        set_pose(gw, -245.0, -335.0, 92.0, -2.0, 4.0)
    elif phase == "hook1_setup" and gw is not None and state["wait"] >= 35:
        snap("Clip1_DoorShift_16x9.png", 1920, 1080)
        state["phase"] = "hook1_9x16"
        state["wait"] = 0
    elif phase == "hook1_9x16" and gw is not None and state["wait"] >= 20:
        snap("Clip1_DoorShift_9x16.png", 1080, 1920)
        state["phase"] = "hook2_setup"
        state["wait"] = 0

    # Hook 2: Lying Bathroom Mirror contradiction (explicit capture trigger ensures live reflection before 16:9 snap)
    elif phase == "hook2_setup" and gw is not None and state["wait"] == 20:
        for m in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLMimicStalker):
            m.reset_stalker(unreal.Vector(-350.0, 200.0, 0.0), unreal.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLDoorActor):
            if d.get_editor_property("DoorId") == "D_HallB_Bathroom":
                d.set_door_open_fraction(0.88, True)
        set_pose(gw, 360.0, 390.0, 412.0, 1.0, 90.0)
    elif phase == "hook2_setup" and gw is not None and state["wait"] in (35, 55):
        for mir in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLLyingMirror):
            mir.capture_mirror_frame_if_eligible(unreal.Vector(360.0, 390.0, 480.0), unreal.Vector(0.0, 1.0, 0.0), 1.0)
    elif phase == "hook2_setup" and gw is not None and state["wait"] >= 70:
        snap("Clip2_LyingMirror_16x9.png", 1920, 1080)
        state["phase"] = "hook2_9x16"
        state["wait"] = 0
    elif phase == "hook2_9x16" and gw is not None and state["wait"] >= 25:
        snap("Clip2_LyingMirror_9x16.png", 1080, 1920)
        state["phase"] = "hook3_setup"
        state["wait"] = 0

    # Hook 3: Rolling [R] DVR reveals PlaybackOnly HallwayA Intruder
    elif phase == "hook3_setup" and gw is not None and state["wait"] == 20:
        set_pose(gw, 10.0, -290.0, 92.0, -2.0, 90.0)
    elif phase == "hook3_setup" and gw is not None and state["wait"] in (30, 38, 46, 54):
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if p and pc and p.get_editor_property("DvrRecorder"):
            dvr = p.get_editor_property("DvrRecorder")
            eye = p.get_editor_property("EyeCamera")
            dvr.capture_next_slot(float(state["wait"]) * 0.25, eye.get_world_location(), pc.get_control_rotation(), True)
    elif phase == "hook3_setup" and gw is not None and state["wait"] == 62:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_dvr_scrub_active(True)
            p.step_dvr_scrub(-2)
    elif phase == "hook3_setup" and gw is not None and state["wait"] >= 80:
        snap("Clip3_DvrReveal_16x9.png", 1920, 1080)
        state["phase"] = "hook3_9x16"
        state["wait"] = 0
    elif phase == "hook3_9x16" and gw is not None and state["wait"] >= 25:
        snap("Clip3_DvrReveal_9x16.png", 1080, 1920)
        state["phase"] = "reset_pie_hook4"
        state["wait"] = 0

    elif phase == "reset_pie_hook4" and state["wait"] >= 15:
        level_sub.editor_request_end_play()
        state["phase"] = "start_pie_hook4"
        state["wait"] = 0
    elif phase == "start_pie_hook4" and state["wait"] >= 30:
        level_sub.editor_request_begin_play()
        state["phase"] = "hook4_setup"
        state["wait"] = 0

    # Hook 4: Act 4 False Front Door Trap reveal (Ending III Deceived Loop)
    elif phase == "hook4_setup" and gw is not None and state["wait"] == 10:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_evidence_cam_raised(True)
            p.set_evidence_cam_raised(False)
        for ev_id in ("Ev_Act1_Breaker", "Ev_Act2_Ledger", "Ev_Act3_DvrCipher"):
            for ev in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLEvidenceActor):
                if ev.get_editor_property("EvidenceId") == ev_id:
                    ev.interact_collect(p)
                    break
        set_pose(gw, -350.0, -455.0, 92.0, -4.0, -90.0)
    elif phase == "hook4_setup" and gw is not None and state["wait"] in (25, 35, 45):
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        gm = unreal.GameplayStatics.get_game_mode(gw)
        if p and gm and not gm.is_menu_overlay_active():
            set_pose(gw, -350.0, -455.0, 92.0, -4.0, -90.0)
            door = p.find_focused_door(240.0)
            unreal.log(f"SL_P6_VIRAL: FocusDoor={door.get_editor_property('DoorId') if door else 'NONE'} Locked={door.get_editor_property('bLocked') if door else 'NA'}")
            p.trigger_interact()
            unreal.log(f"SL_P6_VIRAL: PostTrigger MenuOverlay={gm.is_menu_overlay_active()}")
    elif phase == "hook4_setup" and gw is not None and state["wait"] >= 65:
        snap("Clip4_FalseDoorTrap_16x9.png", 1920, 1080)
        state["phase"] = "hook4_9x16"
        state["wait"] = 0
    elif phase == "hook4_9x16" and gw is not None and state["wait"] >= 25:
        snap("Clip4_FalseDoorTrap_9x16.png", 1080, 1920)
        state["phase"] = "done"
        state["wait"] = 0

    elif phase == "done" and state["wait"] >= 25:
        level_sub.editor_request_end_play()
        finish()


def main():
    state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    main()
