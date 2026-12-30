"""
Second Look — Phase 7 Reference-Matched Photorealism Visual Capture Script
=========================================================================
Captures all 8 signature shots matching ConceptTargets/References/ in full 1920x1080 PIE:
  1. P7_01_MainMenu.png         (matches MainMenu_Vista1.png)
  2. P7_02_DiningKitchen.png    (matches GPT_DiningKitchen_Target.png)
  3. P7_03_HallwayPortraits.png (matches Reel_Ref_01 & uploaded_media_1 fix)
  4. P7_04_MimicDoorway.png     (matches Mimic_Doorway_Target.png)
  5. P7_05_BathroomMirror.png   (matches Bathroom_Mirror.png)
  6. P7_06_FloodedBasement.png  (matches FloodedBasement_Breaker.png)
  7. P7_07_FoyerDoor.png        (matches Foyer_Door1.png)
  8. P7_08_DvrPlayback.png      (DVR Tape Contradiction w/ Hollow Guest)
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "Saved", "Screenshots", "Phase7")
os.makedirs(OUT_DIR, exist_ok=True)
FLAG = os.path.join(OUT_DIR, "P7_VISUALS_DONE.flag")
if os.path.exists(FLAG):
    os.remove(FLAG)

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
auto_lib = unreal.AutomationLibrary

state = {"phase": "load_menu", "wait": 0, "task": None, "tick_handle": None}


def snap(filename, w=1920, h=1080):
    path = os.path.join(OUT_DIR, filename)
    unreal.log(f"SL_P7_CAP: Snapping {filename} at {w}x{h}")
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


def set_pose(gw, x, y, z, pitch, yaw, raised=False, scrub=False, flashlight=True):
    p = unreal.GameplayStatics.get_player_character(gw, 0)
    pc = unreal.GameplayStatics.get_player_controller(gw, 0)
    if p and pc:
        p.set_actor_location(unreal.Vector(x, y, z), False, True)
        pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
        p.set_evidence_cam_raised(raised)
        p.set_dvr_scrub_active(scrub)
        fl = p.get_editor_property("Flashlight")
        if fl:
            fl.set_visibility(flashlight)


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
        state["phase"] = "menu_pie"
        state["wait"] = 0
    elif phase == "menu_pie" and state["wait"] >= 35:
        level_sub.editor_request_begin_play()
        state["phase"] = "menu_snap"
        state["wait"] = 0
    elif phase == "menu_snap" and gw is not None and state["wait"] >= 45:
        snap("P7_01_MainMenu.png")
        state["phase"] = "menu_end"
        state["wait"] = 0
    elif phase == "menu_end" and state["wait"] >= 10:
        level_sub.editor_request_end_play()
        state["phase"] = "load_house"
        state["wait"] = 0
    elif phase == "load_house" and state["wait"] >= 35:
        assert level_sub.load_level("/Game/Maps/L_SuburbanHouse")
        state["phase"] = "house_pie"
        state["wait"] = 0
    elif phase == "house_pie" and state["wait"] >= 35:
        level_sub.editor_request_begin_play()
        state["phase"] = "shot_dining"
        state["wait"] = 0

    # 2. Dining -> Plaster Kitchen doorway & exposed Brick right Dining wall (matches GPT_DiningKitchen_Target.png)
    elif phase == "shot_dining" and gw is not None and state["wait"] == 10:
        set_pose(gw, -68.0, 355.0, 92.0, -6.5, 11.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_dining" and gw is not None and state["wait"] >= 40:
        snap("P7_02_DiningKitchen.png")
        state["phase"] = "shot_hall"
        state["wait"] = 0

    # 3. HallwayA mosaic + damp plaster + museum oil portraits
    elif phase == "shot_hall" and gw is not None and state["wait"] == 10:
        set_pose(gw, -28.0, -180.0, 92.0, -3.5, 62.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_hall" and gw is not None and state["wait"] >= 35:
        snap("P7_03_HallwayPortraits.png")
        state["phase"] = "shot_mimic"
        state["wait"] = 0

    # 4. Hollow Guest peeking around doorway (matches Mimic_Doorway_Target.png, faces camera at yaw=-52)
    elif phase == "shot_mimic" and gw is not None and state["wait"] == 10:
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLDoorActor):
            if d.get_editor_property("DoorId") == "D_Living_HallA":
                d.set_door_open_fraction(0.88, True)
        for m in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLMimicStalker):
            m.reset_stalker(unreal.Vector(-128.0, 134.0, 2.0), unreal.Rotator(pitch=0.0, yaw=-52.0, roll=0.0))
        set_pose(gw, 18.0, -55.0, 92.0, -2.0, 134.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_mimic" and gw is not None and state["wait"] >= 35:
        snap("P7_04_MimicDoorway.png")
        state["phase"] = "shot_bathroom"
        state["wait"] = 0

    # 5. Bathroom slate tile + vanity + Hollow Guest reflection (matches Bathroom_Mirror.png)
    elif phase == "shot_bathroom" and gw is not None and state["wait"] == 10:
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLDoorActor):
            if d.get_editor_property("DoorId") == "D_HallB_Bathroom":
                d.set_door_open_fraction(0.92, True)
        set_pose(gw, 360.0, 415.0, 412.0, -4.0, 90.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_bathroom" and gw is not None and state["wait"] == 20:
        for mir in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLLyingMirror):
            mc = mir.get_editor_property("MirrorCapture")
            if mc:
                mc.capture_scene()
    elif phase == "shot_bathroom" and gw is not None and state["wait"] >= 40:
        snap("P7_05_BathroomMirror.png")
        state["phase"] = "shot_basement"
        state["wait"] = 0

    # 6. Flooded Basement wet reflections & breaker glow (matches FloodedBasement_Breaker.png, clear diagonal view between pillars!)
    elif phase == "shot_basement" and gw is not None and state["wait"] == 10:
        set_pose(gw, -280.0, 10.0, -205.0, -7.0, -22.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_basement" and gw is not None and state["wait"] >= 35:
        snap("P7_06_FloodedBasement.png")
        state["phase"] = "shot_foyer"
        state["wait"] = 0

    # 7. Foyer slightly cracked door & plaster (matches Foyer_Door1.png)
    elif phase == "shot_foyer" and gw is not None and state["wait"] == 10:
        for d in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLDoorActor):
            if d.get_editor_property("DoorId") == "D_Foyer_HallA":
                d.set_door_open_fraction(0.45, True)
        for m in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLMimicStalker):
            m.reset_stalker(unreal.Vector(28.0, -305.0, 2.0), unreal.Rotator(pitch=0.0, yaw=180.0, roll=0.0))
        set_pose(gw, -250.0, -330.0, 92.0, -2.0, 3.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_foyer" and gw is not None and state["wait"] >= 35:
        snap("P7_07_FoyerDoor.png")
        state["phase"] = "shot_dvr_rec"
        state["wait"] = 0

    # 8. DVR Tape Contradiction w/ Hollow Guest standing down HallwayA
    elif phase == "shot_dvr_rec" and gw is not None and state["wait"] == 10:
        for m in unreal.GameplayStatics.get_all_actors_of_class(gw, unreal.SLMimicStalker):
            m.reset_stalker(unreal.Vector(40.0, 220.0, 322.0), unreal.Rotator(pitch=0.0, yaw=-90.0, roll=0.0))
        set_pose(gw, 10.0, -270.0, 92.0, -2.0, 90.0, raised=False, scrub=False, flashlight=True)
    elif phase == "shot_dvr_rec" and gw is not None and state["wait"] in (22, 28, 34, 40, 46):
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        pc = unreal.GameplayStatics.get_player_controller(gw, 0)
        if p and pc and p.get_editor_property("DvrRecorder"):
            dvr = p.get_editor_property("DvrRecorder")
            eye = p.get_editor_property("EyeCamera")
            dvr.capture_next_slot(float(state["wait"]) * 0.25, eye.get_world_location(), pc.get_control_rotation(), True)
    elif phase == "shot_dvr_rec" and gw is not None and state["wait"] == 52:
        p = unreal.GameplayStatics.get_player_character(gw, 0)
        if p:
            p.set_dvr_scrub_active(True)
            p.step_dvr_scrub(-2)
    elif phase == "shot_dvr_rec" and gw is not None and state["wait"] >= 70:
        snap("P7_08_DvrPlayback.png")
        state["phase"] = "done"
        state["wait"] = 0

    elif phase == "done" and state["wait"] >= 15:
        finish()


def main():
    state["tick_handle"] = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    main()
