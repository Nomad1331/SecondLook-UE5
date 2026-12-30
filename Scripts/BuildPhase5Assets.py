"""
Second Look — Phase 5 Atmospheric Main Menu & 4-Act Campaign Evidence / Exit Builder
=====================================================================================
1. Rebuilds /Game/Maps/L_MainMenu as a dimly lit analog concrete corridor with Mimic silhouette
   + PlayerStart_Menu facing down the hall cleanly behind the Main Menu UI.
2. Populates /Game/Maps/L_SuburbanHouse (idempotently) with:
   - Door_True_BasementExit (steel North Bulkhead Exit inside FloodedBasement)
   - Basement_CipherCrate & Closet_SecretCrate grounded surfaces
   - 4 physical ASLEvidenceActor clues spanning Acts 1 -> 4 + Secret Archive Tape
"""
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_lib = unreal.EditorLevelLibrary
mat_lib = unreal.MaterialEditingLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def make_rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def spawn_mesh(mesh, loc, rot=None, scale=(1.0, 1.0, 1.0), label="Mesh", mat=None, collision="BlockAll"):
    if rot is None:
        rot = make_rot()
    actor = level_lib.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rot)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    if mat is not None:
        smc.set_material(0, mat)
    smc.set_collision_profile_name(collision)
    return actor


def spawn_pendant_spot(loc, color_rgb, intensity, radius, label, pitch=-82.0, yaw=0.0, outer_cone=74.0):
    spot = level_lib.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(*loc), make_rot(pitch=pitch, yaw=yaw))
    spot.set_actor_label(label)
    slc = spot.spot_light_component
    slc.set_editor_property("intensity", intensity)
    slc.set_editor_property("light_color", unreal.Color(
        r=int(color_rgb[0] * 255), g=int(color_rgb[1] * 255), b=int(color_rgb[2] * 255), a=255))
    slc.set_editor_property("attenuation_radius", radius)
    slc.set_editor_property("inner_cone_angle", 16.0)
    slc.set_editor_property("outer_cone_angle", outer_cone)
    slc.set_editor_property("cast_shadows", False)
    return spot


def rebuild_main_menu_level():
    target = "/Game/Maps/L_MainMenu"
    assert editor_asset_lib.does_asset_exist(target), f"Missing {target}"
    assert level_sub.load_level(target), f"Failed loading {target}"

    keep_tokens = ("WorldSettings", "Brush", "PhysicsVolume", "NavigationData", "RecastNavMesh")
    for a in list(actor_sub.get_all_level_actors()):
        if any(tok in a.get_class().get_name() for tok in keep_tokens):
            continue
        actor_sub.destroy_actor(a)

    wall_m = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_WallPanel_1m")
    slab_m = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_FloorSlab_1m")
    shade_m = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_LampShade")
    door_m = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_Door")
    mat_grime = editor_asset_lib.load_asset("/Game/Materials/M_SL_BasementGrime")
    mat_brick = editor_asset_lib.load_asset("/Game/Materials/M_SL_BrickInterior")
    mat_drywall = editor_asset_lib.load_asset("/Game/Materials/M_SL_DrywallMatte")
    mat_steel = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Metal_Steel")
    mat_walnut = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Wood_Walnut")
    manny_sk = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
    mat_mimic = editor_asset_lib.load_asset("/Game/Materials/M_SL_MimicSilhouette")

    # Dark concrete corridor shell X=[-420..520], Y=[-135..135], Z=[0..275]
    floor_actor = spawn_mesh(slab_m, (50, 0, 0), scale=(9.6, 2.9, 1.0), label="MenuCorridor_Floor", mat=mat_grime)
    f_orig, f_ext = floor_actor.get_actor_bounds(False)
    floor_top_z = f_orig.z + f_ext.z
    spawn_mesh(slab_m, (50, 0, 275), scale=(9.6, 2.9, 1.0), label="MenuCorridor_Ceiling", mat=mat_drywall)
    spawn_mesh(wall_m, (50, -135, 0), scale=(9.6, 1.0, 0.92), label="MenuCorridor_SouthWall", mat=mat_brick)
    spawn_mesh(wall_m, (50, 135, 0), scale=(9.6, 1.0, 0.92), label="MenuCorridor_NorthWall", mat=mat_brick)
    spawn_mesh(wall_m, (520, 0, 0), rot=make_rot(yaw=90.0), scale=(2.9, 1.0, 0.92), label="MenuCorridor_EndWall", mat=mat_grime)
    spawn_mesh(wall_m, (-420, 0, 0), rot=make_rot(yaw=90.0), scale=(2.9, 1.0, 0.92), label="MenuCorridor_BackWall", mat=mat_brick)
    spawn_mesh(door_m, (508, -56, floor_top_z + 1.0), rot=make_rot(yaw=90.0), scale=(1.0, 1.0, 1.0), label="MenuCorridor_FarDoor", mat=mat_walnut)

    # Overhead amber corridor lamp + dark backlit silhouette in corridor depth
    spawn_mesh(shade_m, (210, 0, 260), scale=(1.1, 1.1, 1.1), label="MenuCorridor_LampShade", mat=mat_steel, collision="NoCollision")
    spawn_pendant_spot((210, 0, 245), (1.0, 0.64, 0.34), 120.0, 340.0, "MenuCorridor_LampSpot", pitch=-84.0, yaw=0.0, outer_cone=70.0)
    spawn_pendant_spot((390, 0, 235), (0.34, 0.48, 0.65), 42.0, 260.0, "MenuCorridor_RimFill", pitch=-75.0, yaw=180.0, outer_cone=68.0)

    if manny_sk:
        sk_actor = level_lib.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(285, 36, floor_top_z + 1.0), make_rot(yaw=90.0))
        sk_actor.set_actor_label("MenuCorridor_Silhouette")
        skc = sk_actor.skeletal_mesh_component
        skc.set_skeletal_mesh_asset(manny_sk)
        if mat_mimic:
            for i in range(skc.get_num_materials()):
                skc.set_material(i, mat_mimic)
        if idle_anim:
            skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            skc.override_animation_data(idle_anim, True, True)

    pp = level_lib.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("MenuCorridor_PP")
    pp.set_editor_property("unbound", True)
    settings = pp.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", -0.25)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.52)
    pp.set_editor_property("settings", settings)

    ps = level_lib.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-260, 0, 95), make_rot(pitch=-3.0, yaw=3.0))
    ps.set_actor_label("PlayerStart_MainMenu")

    # Replace legacy Phase 2 crimson cube block with an eerie dark crimson-fresnel CamOnly silhouette beside D_Living_HallA
    cam_mat_path = "/Game/Materials/M_SL_CamOnlyCrimson"
    if editor_asset_lib.does_asset_exist(cam_mat_path):
        editor_asset_lib.delete_asset(cam_mat_path)
    cam_mat = asset_tools.create_asset("M_SL_CamOnlyCrimson", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    cam_mat.set_editor_property("used_with_skeletal_mesh", True)
    c_base = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant3Vector, -360, -80)
    c_base.set_editor_property("constant", unreal.LinearColor(0.015, 0.005, 0.005, 1.0))
    c_rough = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant, -360, 40)
    c_rough.set_editor_property("r", 0.90)
    c_fres = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionFresnel, -380, 140)
    c_fres.set_editor_property("exponent", 3.6)
    c_rim = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant3Vector, -380, 240)
    c_rim.set_editor_property("constant", unreal.LinearColor(0.45, 0.04, 0.04, 1.0))
    c_mul = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionMultiply, -180, 160)
    mat_lib.connect_material_expressions(c_fres, "", c_mul, "A")
    mat_lib.connect_material_expressions(c_rim, "", c_mul, "B")
    mat_lib.connect_material_property(c_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(c_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.connect_material_property(c_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(cam_mat)
    editor_asset_lib.save_asset(cam_mat_path)

    manny_sk = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
    if manny_sk:
        cam_actor = level_lib.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(-52.0, 95.0, 2.0), make_rot(yaw=-135.0))
        cam_actor.set_actor_label("CamOnly_HallA_Marker")
        cam_actor.tags = [unreal.Name("SL_CamOnly")]
        cam_actor.set_actor_hidden_in_game(True)
        c_skc = cam_actor.skeletal_mesh_component
        c_skc.set_skeletal_mesh_asset(manny_sk)
        for i in range(c_skc.get_num_materials()):
            c_skc.set_material(i, cam_mat)
        if idle_anim:
            c_skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            c_skc.override_animation_data(idle_anim, True, True)

    level_sub.save_current_level()
    unreal.log("SL_PHASE5: Built atmospheric L_MainMenu corridor + Mimic silhouette.")


def spawn_evidence_actor(ev_cls, ev_id, ev_kind, loc, mesh, mat, mesh_scale, min_act, unlocks_act,
                         title, body, is_secret=False, req_sensor=False):
    ev = level_lib.spawn_actor_from_class(ev_cls, unreal.Vector(*loc), make_rot())
    ev.set_actor_label(f"Evidence_{ev_id}")
    ev.set_editor_property("EvidenceId", ev_id)
    ev.set_editor_property("EvidenceKind", ev_kind)
    ev.set_editor_property("MinRequiredAct", min_act)
    ev.set_editor_property("UnlocksAct", unlocks_act)
    ev.set_editor_property("bIsSecretClue", is_secret)
    ev.set_editor_property("bRequiresSensorInspection", req_sensor)
    ev.set_editor_property("PromptTitle", title)
    ev.set_editor_property("NoteBody", body)

    smc = ev.get_editor_property("EvidenceMesh")
    smc.set_static_mesh(mesh)
    smc.set_relative_scale3d(unreal.Vector(*mesh_scale))
    if mat:
        smc.set_material(0, mat)
    smc.set_collision_profile_name("BlockAll")
    return ev


def populate_house_campaign():
    target = "/Game/Maps/L_SuburbanHouse"
    assert level_sub.load_level(target), f"Failed loading {target}"

    cleanup_labels = {
        "Door_Door_True_BasementExit", "Bulkhead_JambL", "Bulkhead_JambR", "Bulkhead_Header",
        "Bulb_BasementBulkhead", "Basement_CipherCrate", "Closet_SecretCrate",
        "Living_ClueCrate", "HallB_SecretCrate", "CamOnly_HallA_Marker",
    }
    ev_cls = unreal.load_class(None, "/Script/SecondLook.SLEvidenceActor")
    door_cls = unreal.load_class(None, "/Script/SecondLook.SLDoorActor")
    for a in list(actor_sub.get_all_level_actors()):
        if isinstance(a, unreal.SLEvidenceActor) or a.get_actor_label() in cleanup_labels or a.get_actor_label().startswith("Evidence_"):
            actor_sub.destroy_actor(a)

    cube = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    door_sm = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_Door")
    jamb_sm = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_DoorJamb")
    hdr_sm = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_DoorHeader")

    mat_steel = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Metal_Steel")
    mat_rust = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Metal_Rust")
    mat_walnut = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Wood_Walnut")
    mat_oak = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Wood_Oak")
    mat_paper = editor_asset_lib.load_asset("/Game/Materials/M_SL_DrywallMatte")
    mat_dark = editor_asset_lib.load_asset("/Game/Materials/M_SL_PortraitArt")

    # Ensure sculpted multi-part furniture uses exact per-poly collision so tabletop clues never sit inside convex tents
    for mesh_name in ("SM_SL_StudyDesk", "SM_SL_KitchenCounter", "SM_SL_BathroomVanity", "SM_SL_DiningTable"):
        sm_path = f"/Game/Meshes/House/{mesh_name}"
        sm = editor_asset_lib.load_asset(sm_path)
        if sm:
            bs = sm.get_editor_property("body_setup")
            if bs and bs.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                editor_asset_lib.save_asset(sm_path)

    # 2. Grounded Clue Pedestals / Crates across seeded candidate rooms
    spawn_mesh(cube, (-320, 210, 28), scale=(0.56, 0.56, 0.56), label="Living_ClueCrate", mat=mat_oak)
    spawn_mesh(cube, (-20, 460, 348), scale=(0.56, 0.56, 0.56), label="HallB_SecretCrate", mat=mat_walnut)
    spawn_mesh(cube, (-140, 120, -260), scale=(0.68, 0.56, 0.70), label="Basement_CipherCrate", mat=mat_steel)
    spawn_mesh(cube, (-350, -340, 355), scale=(0.65, 0.52, 0.65), label="Closet_SecretCrate", mat=mat_oak)

    # 3. True Basement Bulkhead Exit at North Basement wall (-350, 534, -300)
    spawn_mesh(jamb_sm, (-410, 534, -300), scale=(1.0, 1.0, 1.0), label="Bulkhead_JambL", mat=mat_rust)
    spawn_mesh(jamb_sm, (-290, 534, -300), scale=(1.0, 1.0, 1.0), label="Bulkhead_JambR", mat=mat_rust)
    spawn_mesh(hdr_sm, (-350, 534, -71), scale=(1.0, 1.0, 1.0), label="Bulkhead_Header", mat=mat_rust)

    bulkhead_door = level_lib.spawn_actor_from_class(door_cls, unreal.Vector(-408, 534, -299), make_rot(yaw=0.0))
    bulkhead_door.set_actor_label("Door_Door_True_BasementExit")
    bulkhead_door.set_editor_property("DoorId", "Door_True_BasementExit")
    bulkhead_door.set_editor_property("bLocked", True)
    bulkhead_door.set_editor_property("SwingSign", -1.0)
    leaf = bulkhead_door.get_editor_property("DoorLeafMesh")
    leaf.set_static_mesh(door_sm)
    leaf.set_material(0, mat_steel)

    # Subtle steel bulkhead indicator spot strictly below ceiling Z=-20
    spawn_pendant_spot((-350, 445, -80), (0.60, 0.90, 0.72), 45.0, 210.0,
                       "Bulb_BasementBulkhead", pitch=-55.0, yaw=90.0, outer_cone=70.0)

    # 4. Physical 4-Act Investigation Evidence Actors + Secret Tape (relocated deterministically at BeginPlay by SeedPlan)
    spawn_evidence_actor(
        ev_cls, "Ev_Act1_Breaker", unreal.SLEvidenceKind.BREAKER_SWITCH,
        (-320, 210, 58.5), cube, mat_rust, (0.28, 0.14, 0.34),
        1, 2,
        "ACT I // RECOVER BREAKER FUSE",
        "Relay fuse armed in {ACT1}. Inspect missing Family Ledger in {ACT2}."
    )
    spawn_evidence_actor(
        ev_cls, "Ev_Act2_Ledger", unreal.SLEvidenceKind.ARCHIVE_LEDGER,
        (305, -432, 399.5), cube, mat_walnut, (0.34, 0.25, 0.05),
        2, 3,
        "ACT II // INSPECT FAMILY LEDGER",
        "Mimic copies the Front Exit during lockdown. Verify Basement crate tape via [RMB] or [R] (code {CODE})."
    )
    spawn_evidence_actor(
        ev_cls, "Ev_Act3_DvrCipher", unreal.SLEvidenceKind.DVR_CIPHER_CLUE,
        (-140, 120, -222), cube, mat_paper, (0.26, 0.18, 0.06),
        3, 4,
        "ACT III // VERIFY DVR CIPHER REEL",
        "Sensor verification matched ({CODE}). NORTH BASEMENT BULKHEAD unlocked — avoid Foyer Front Door!",
        is_secret=False, req_sensor=True
    )
    spawn_evidence_actor(
        ev_cls, "Ev_Secret_ReelTape", unreal.SLEvidenceKind.SECRET_REEL_TAPE,
        (-350, -340, 392), cube, mat_dark, (0.20, 0.14, 0.05),
        1, 1,
        "RECOVER HIDDEN ARCHIVE TAPE",
        "Uncut tape in {SECRET}: bodycam firmware has been masking an extra door for 11 days.",
        is_secret=True, req_sensor=False
    )

    # Replace legacy Phase 2 crimson cube block with an eerie dark crimson-fresnel CamOnly silhouette beside D_Living_HallA
    cam_mat_path = "/Game/Materials/M_SL_CamOnlyCrimson"
    if editor_asset_lib.does_asset_exist(cam_mat_path):
        editor_asset_lib.delete_asset(cam_mat_path)
    cam_mat = asset_tools.create_asset("M_SL_CamOnlyCrimson", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    cam_mat.set_editor_property("used_with_skeletal_mesh", True)
    c_base = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant3Vector, -360, -80)
    c_base.set_editor_property("constant", unreal.LinearColor(0.015, 0.005, 0.005, 1.0))
    c_rough = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant, -360, 40)
    c_rough.set_editor_property("r", 0.90)
    c_fres = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionFresnel, -380, 140)
    c_fres.set_editor_property("exponent", 3.6)
    c_rim = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionConstant3Vector, -380, 240)
    c_rim.set_editor_property("constant", unreal.LinearColor(0.45, 0.04, 0.04, 1.0))
    c_mul = mat_lib.create_material_expression(cam_mat, unreal.MaterialExpressionMultiply, -180, 160)
    mat_lib.connect_material_expressions(c_fres, "", c_mul, "A")
    mat_lib.connect_material_expressions(c_rim, "", c_mul, "B")
    mat_lib.connect_material_property(c_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(c_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.connect_material_property(c_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(cam_mat)
    editor_asset_lib.save_asset(cam_mat_path)

    manny_sk = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
    if manny_sk:
        cam_actor = level_lib.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(-52.0, 95.0, 2.0), make_rot(yaw=-135.0))
        cam_actor.set_actor_label("CamOnly_HallA_Marker")
        cam_actor.tags = [unreal.Name("SL_CamOnly")]
        cam_actor.set_actor_hidden_in_game(True)
        c_skc = cam_actor.skeletal_mesh_component
        c_skc.set_skeletal_mesh_asset(manny_sk)
        for i in range(c_skc.get_num_materials()):
            c_skc.set_material(i, cam_mat)
        if idle_anim:
            c_skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            c_skc.override_animation_data(idle_anim, True, True)

    level_sub.save_current_level()
    unreal.log("SL_PHASE5: Populated 4-Act Evidence clues + True Basement Bulkhead in L_SuburbanHouse.")


def main():
    rebuild_main_menu_level()
    populate_house_campaign()
    unreal.log("SL_PHASE5_MAP_BUILD_OK=1")


if __name__ == "__main__":
    main()
