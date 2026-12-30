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
    door_m = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_Door")
    pipes_m = editor_asset_lib.load_asset("/Game/ExternalCC0/Props/SM_CC0_modular_pipes")
    mat_grime = editor_asset_lib.load_asset("/Game/Materials/M_SL_BasementGrime")
    mat_concrete = editor_asset_lib.load_asset("/Game/Materials/M_SL_ConcretePoured")
    mat_brick = editor_asset_lib.load_asset("/Game/Materials/M_SL_BrickInterior")
    mat_water = editor_asset_lib.load_asset("/Game/Materials/M_SL_FloodWater")
    mat_darkwood = editor_asset_lib.load_asset("/Game/Materials/M_SL_DarkWoodDoor")
    hollow_sk = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/SKM_SL_HollowGuest")
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/Anim_HG_Idle")

    # Damp industrial concrete + brick corridor matching MainMenu_Vista1.png!
    floor_actor = spawn_mesh(slab_m, (50, 0, 0), scale=(9.6, 2.9, 1.0), label="MenuCorridor_Floor", mat=mat_grime)
    f_orig, f_ext = floor_actor.get_actor_bounds(False)
    floor_top_z = f_orig.z + f_ext.z
    water_plane = editor_asset_lib.load_asset("/Engine/BasicShapes/Plane.Plane")
    if water_plane and mat_water:
        spawn_mesh(water_plane, (160, 10, floor_top_z + 0.35), scale=(4.8, 2.2, 1.0), label="MenuCorridor_WetSheen", mat=mat_water, collision="NoCollision")
    spawn_mesh(slab_m, (50, 0, 275), scale=(9.6, 2.9, 1.0), label="MenuCorridor_Ceiling", mat=mat_grime)
    for w_lbl, w_loc, w_rot, w_sc in (
        ("MenuCorridor_SouthWall", (50, -135, 0), make_rot(), (9.6, 1.0, 0.92)),
        ("MenuCorridor_NorthWall", (50, 135, 0), make_rot(), (9.6, 1.0, 0.92)),
        ("MenuCorridor_BackWall", (-420, 0, 0), make_rot(yaw=90.0), (2.9, 1.0, 0.92)),
    ):
        wa = spawn_mesh(wall_m, w_loc, rot=w_rot, scale=w_sc, label=w_lbl, mat=mat_brick)
        if wa.static_mesh_component.get_num_materials() > 1:
            wa.static_mesh_component.set_material(1, mat_brick)
    ea = spawn_mesh(wall_m, (520, 0, 0), rot=make_rot(yaw=90.0), scale=(2.9, 1.0, 0.92), label="MenuCorridor_EndWall", mat=mat_concrete)
    if ea.static_mesh_component.get_num_materials() > 1:
        ea.static_mesh_component.set_material(1, mat_concrete)
    spawn_mesh(door_m, (508, -56, floor_top_z + 1.0), rot=make_rot(yaw=90.0), scale=(1.0, 1.0, 1.0), label="MenuCorridor_FarDoor", mat=mat_darkwood)

    # Match MainMenu_Vista1.png: off-axis cool-white handheld flashlight grazing right wall + ambient corridor visibility (ZERO orange!)
    sky = level_lib.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 400))
    sky.set_actor_label("MenuCorridor_SkyLight")
    sky.light_component.set_editor_property("intensity", 0.34)
    sky.light_component.set_editor_property("light_color", unreal.Color(156, 168, 162, 255))
    sky.light_component.set_editor_property("cast_shadows", False)

    beam = spawn_pendant_spot((-245, -10, 130), (0.91, 0.94, 0.90), 290.0, 1050.0, "MenuCorridor_Flashlight", pitch=-4.0, yaw=8.5, outer_cone=46.0)
    beam.spot_light_component.set_editor_property("inner_cone_angle", 14.0)
    beam.spot_light_component.set_editor_property("cast_shadows", True)
    spawn_pendant_spot((260, 15, 225), (0.74, 0.79, 0.76), 34.0, 440.0, "MenuCorridor_DepthFill", pitch=-78.0, yaw=180.0, outer_cone=84.0)

    fog = level_lib.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 140))
    fog.set_actor_label("MenuCorridor_Fog")
    fc = fog.component
    fc.set_fog_density(0.010)
    fc.set_fog_height_falloff(0.12)
    fc.set_fog_inscattering_color(unreal.LinearColor(0.025, 0.028, 0.026, 1.0))
    fc.set_volumetric_fog(True)
    fc.set_volumetric_fog_scattering_distribution(0.70)
    fc.set_volumetric_fog_albedo(unreal.Color(145, 155, 148, 255))

    if hollow_sk:
        # Hollow Guest faces camera (-X -> local +Y @ yaw=+90) clearly visible beside panel!
        sk_actor = level_lib.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(280, 48, floor_top_z + 1.0), make_rot(yaw=90.0))
        sk_actor.set_actor_label("MenuCorridor_Silhouette")
        skc = sk_actor.skeletal_mesh_component
        skc.set_skeletal_mesh_asset(hollow_sk)
        if idle_anim:
            skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            skc.override_animation_data(idle_anim, True, True)

    dust_asset = editor_asset_lib.load_asset("/Game/StarterContent/Particles/P_Ambient_Dust")
    if dust_asset:
        for d_idx, d_loc in enumerate(((-90, 0, 130), (140, 10, 130))):
            em = level_lib.spawn_actor_from_class(unreal.Emitter, unreal.Vector(*d_loc))
            em.set_actor_label(f"MenuCorridor_Dust_{d_idx}")
            psc = em.get_editor_property("particle_system_component")
            if psc:
                psc.set_template(dust_asset)

    pp = level_lib.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("MenuCorridor_PP")
    pp.set_editor_property("unbound", True)
    settings = pp.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 0.25)
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 0.14)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.16)
    pp.set_editor_property("settings", settings)

    ps = level_lib.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-260, 0, 95), make_rot(pitch=-3.0, yaw=3.0))
    ps.set_actor_label("PlayerStart_MainMenu")

    level_sub.save_current_level()
    unreal.log("SL_PHASE5: Built atmospheric L_MainMenu corridor + Hollow Guest silhouette.")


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
    mat_rust = editor_asset_lib.load_asset("/Game/Materials/M_SL_MetalRust")
    mat_walnut = editor_asset_lib.load_asset("/Game/Materials/M_SL_DarkWoodDoor")
    mat_oak = editor_asset_lib.load_asset("/Game/Materials/M_SL_FurnitureWood")
    mat_paper = editor_asset_lib.load_asset("/Game/Materials/M_SL_DrywallMatte")
    mat_dark = editor_asset_lib.load_asset("/Game/Materials/M_SL_TornFabric")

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

    hollow_sk = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/SKM_SL_HollowGuest")
    peek_anim = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/Anim_HG_DoorPeek")
    if hollow_sk:
        # Hollow Guest visible ONLY when Evidence Cam is raised (local +Y @ yaw=-135 faces SE toward HallwayA!)
        cam_actor = level_lib.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(-52.0, 95.0, 2.0), make_rot(yaw=-135.0))
        cam_actor.set_actor_label("CamOnly_HallA_Marker")
        cam_actor.tags = [unreal.Name("SL_CamOnly")]
        cam_actor.set_actor_hidden_in_game(True)
        c_skc = cam_actor.skeletal_mesh_component
        c_skc.set_skeletal_mesh_asset(hollow_sk)
        if peek_anim:
            c_skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            c_skc.override_animation_data(peek_anim, True, True)

    level_sub.save_current_level()
    unreal.log("SL_PHASE5: Populated 4-Act Evidence clues + True Basement Bulkhead in L_SuburbanHouse.")


def main():
    rebuild_main_menu_level()
    populate_house_campaign()
    unreal.log("SL_PHASE5_MAP_BUILD_OK=1")


if __name__ == "__main__":
    main()
