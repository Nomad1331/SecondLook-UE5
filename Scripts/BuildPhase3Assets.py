"""
Second Look — Phase 3 Perception-Breaking House, Lying Mirrors & Anomaly Assets
==============================================================================
1. Imports SM_SL_MirrorQuad.fbx -> /Game/Meshes/House/SM_SL_MirrorQuad.
2. Creates 512x512 RenderTargets: RT_SL_Mirror_Bathroom, RT_SL_Mirror_HallB.
3. Creates PBR/Unlit SM6-clean materials: M_SL_PortraitCalm, M_SL_PortraitDefaced,
   M_SL_MirrorOnlySilhouette (used_with_skeletal_mesh=True), M_SL_MirrorCapture.
4. Places HallA_Portrait_Anomaly_0, Dining_Chair_Anomaly, HallA_Door_Anomaly,
   Mirror_Bathroom, Mirror_HallB, and MirrorOnly_BathroomWatcher in L_SuburbanHouse.
"""
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FBX_PATH = os.path.join(PROJECT_ROOT, "RawAssets", "FBX", "SM_SL_MirrorQuad.fbx")

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mat_lib = unreal.MaterialEditingLibrary


def import_mirror_quad_mesh():
    assert os.path.exists(FBX_PATH), f"Missing FBX {FBX_PATH}; run build_phase3_meshes.py first!"
    dest_asset = "/Game/Meshes/House/SM_SL_MirrorQuad"
    task = unreal.AssetImportTask()
    task.filename = FBX_PATH
    task.destination_path = "/Game/Meshes/House"
    task.destination_name = "SM_SL_MirrorQuad"
    task.replace_existing = True
    task.automated = True
    task.save = True

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_textures = False
    opts.import_materials = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.generate_lightmap_u_vs = True
    opts.static_mesh_import_data.auto_generate_collision = False
    task.options = opts

    asset_tools.import_asset_tasks([task])
    mesh = editor_asset_lib.load_asset(dest_asset)
    assert mesh is not None, "Failed importing SM_SL_MirrorQuad"
    ns = mesh.get_editor_property("nanite_settings")
    ns.enabled = False
    mesh.set_editor_property("nanite_settings", ns)
    editor_asset_lib.save_asset(dest_asset)
    unreal.log("SL_PHASE3: Imported /Game/Meshes/House/SM_SL_MirrorQuad cleanly")
    return mesh


def create_render_target(name):
    path = f"/Game/RenderTargets/{name}"
    if editor_asset_lib.does_asset_exist(path):
        rt = editor_asset_lib.load_asset(path)
    else:
        rt = asset_tools.create_asset(name, "/Game/RenderTargets", unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    assert rt is not None, f"Failed creating RenderTarget {name}"
    rt.set_editor_property("size_x", 512)
    rt.set_editor_property("size_y", 512)
    rt.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    rt.set_editor_property("auto_generate_mips", False)
    editor_asset_lib.save_asset(path)
    return rt


def create_portrait_materials():
    # Calm portrait: warm muted sepia landscape oil canvas (horizon + quiet house silhouette)
    calm_path = "/Game/Materials/M_SL_PortraitCalm"
    if editor_asset_lib.does_asset_exist(calm_path):
        editor_asset_lib.delete_asset(calm_path)
    calm = asset_tools.create_asset("M_SL_PortraitCalm", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    tc_c = mat_lib.create_material_expression(calm, unreal.MaterialExpressionTextureCoordinate, -640, 0)
    custom_c = mat_lib.create_material_expression(calm, unreal.MaterialExpressionCustom, -380, 0)
    custom_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ci_c = unreal.CustomInput()
    ci_c.set_editor_property("input_name", "UV")
    custom_c.set_editor_property("inputs", [ci_c])
    custom_c.set_editor_property(
        "code",
        "float2 u = UV;\n"
        "float3 sky = lerp(float3(0.28, 0.24, 0.18), float3(0.16, 0.13, 0.10), u.y);\n"
        "float gnd = step(0.58, u.y);\n"
        "float house = step(abs(u.x - 0.50), 0.14) * step(0.42, u.y) * step(u.y, 0.60);\n"
        "float3 col = lerp(sky, float3(0.08, 0.07, 0.05), gnd);\n"
        "col = lerp(col, float3(0.11, 0.09, 0.07), house);\n"
        "float vig = 1.0 - smoothstep(0.35, 0.72, length(u - 0.5));\n"
        "return col * (0.65 + 0.35 * vig);"
    )
    mat_lib.connect_material_expressions(tc_c, "", custom_c, "UV")
    rough = mat_lib.create_material_expression(calm, unreal.MaterialExpressionConstant, -360, 120)
    rough.set_editor_property("r", 0.88)
    mat_lib.connect_material_property(custom_c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.recompile_material(calm)
    editor_asset_lib.save_asset(calm_path)

    # Shifted/defaced portrait: gritty dark charred oil canvas w/ gaunt tall silhouette & sunken hollow sockets
    def_path = "/Game/Materials/M_SL_PortraitDefaced"
    if editor_asset_lib.does_asset_exist(def_path):
        editor_asset_lib.delete_asset(def_path)
    defaced = asset_tools.create_asset("M_SL_PortraitDefaced", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    tc = mat_lib.create_material_expression(defaced, unreal.MaterialExpressionTextureCoordinate, -640, 0)
    custom = mat_lib.create_material_expression(defaced, unreal.MaterialExpressionCustom, -380, 0)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", "UV")
    custom.set_editor_property("inputs", [ci])
    custom.set_editor_property(
        "code",
        "float2 u = UV;\n"
        "float3 bg = lerp(float3(0.065, 0.058, 0.052), float3(0.025, 0.020, 0.018), smoothstep(0.2, 0.7, length(u - 0.5)));\n"
        "float shoulders = smoothstep(0.28, 0.24, length((u - float2(0.50, 0.72)) * float2(1.2, 0.65)));\n"
        "float head = smoothstep(0.14, 0.11, length((u - float2(0.50, 0.36)) * float2(1.4, 1.0)));\n"
        "float sil = max(shoulders, head);\n"
        "float sockL = 1.0 - smoothstep(0.012, 0.028, length(u - float2(0.46, 0.35)));\n"
        "float sockR = 1.0 - smoothstep(0.012, 0.028, length(u - float2(0.54, 0.35)));\n"
        "float smear = (1.0 - smoothstep(0.008, 0.022, abs(u.x - 0.49 - 0.03 * sin(u.y * 12.0)))) * step(0.32, u.y) * step(u.y, 0.85);\n"
        "float3 col = lerp(bg, float3(0.006, 0.006, 0.008), sil);\n"
        "col = lerp(col, float3(0.24, 0.22, 0.20), max(sockL, sockR) * 0.65);\n"
        "col = lerp(col, float3(0.12, 0.02, 0.02), smear * 0.55);\n"
        "return col;"
    )
    mat_lib.connect_material_expressions(tc, "", custom, "UV")

    emissive_scale = mat_lib.create_material_expression(defaced, unreal.MaterialExpressionMultiply, -140, 120)
    em_gain = mat_lib.create_material_expression(defaced, unreal.MaterialExpressionConstant, -320, 180)
    em_gain.set_editor_property("r", 0.14)
    mat_lib.connect_material_expressions(custom, "", emissive_scale, "A")
    mat_lib.connect_material_expressions(em_gain, "", emissive_scale, "B")

    rough_d = mat_lib.create_material_expression(defaced, unreal.MaterialExpressionConstant, -200, 260)
    rough_d.set_editor_property("r", 0.92)
    mat_lib.connect_material_property(custom, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(emissive_scale, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.connect_material_property(rough_d, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.recompile_material(defaced)
    editor_asset_lib.save_asset(def_path)
    return calm, defaced


def create_mirror_only_silhouette_material():
    path = "/Game/Materials/M_SL_MirrorOnlySilhouette"
    if editor_asset_lib.does_asset_exist(path):
        editor_asset_lib.delete_asset(path)
    mat = asset_tools.create_asset("M_SL_MirrorOnlySilhouette", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)

    dark_col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -360, -80)
    dark_col.set_editor_property("constant", unreal.LinearColor(0.010, 0.010, 0.014, 1.0))
    rough = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, 60)
    rough.set_editor_property("r", 0.95)
    spec = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, 120)
    spec.set_editor_property("r", 0.05)
    # Very restrained rim shadow so silhouette reads ominous & dark against doorway without glowing bright white
    fresnel = mat_lib.create_material_expression(mat, unreal.MaterialExpressionFresnel, -420, 220)
    fresnel.set_editor_property("exponent", 4.5)
    rim_col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -420, 320)
    rim_col.set_editor_property("constant", unreal.LinearColor(0.020, 0.025, 0.032, 1.0))
    rim_mul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 240)
    mat_lib.connect_material_expressions(fresnel, "", rim_mul, "A")
    mat_lib.connect_material_expressions(rim_col, "", rim_mul, "B")

    mat_lib.connect_material_property(dark_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mat_lib.connect_material_property(rim_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(path)
    return mat


def create_mirror_capture_material(default_rt):
    path = "/Game/Materials/M_SL_MirrorCapture"
    if editor_asset_lib.does_asset_exist(path):
        editor_asset_lib.delete_asset(path)
    mat = asset_tools.create_asset("M_SL_MirrorCapture", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    samp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -520, -40)
    samp.set_editor_property("parameter_name", "MirrorRT")
    samp.set_editor_property("texture", default_rt)

    tint = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -520, 160)
    tint.set_editor_property("constant", unreal.LinearColor(0.84, 0.91, 0.88, 1.0))
    tinted = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, -20)
    mat_lib.connect_material_expressions(samp, "RGB", tinted, "A")
    mat_lib.connect_material_expressions(tint, "", tinted, "B")

    # Subtle frosted border tarnish keeping edge dark and zero specular light-orb glare
    tc = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -520, 260)
    edge = mat_lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 260)
    edge.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", "UV")
    edge.set_editor_property("inputs", [ci])
    edge.set_editor_property("code", "return 1.0 - smoothstep(0.36, 0.72, length(UV - float2(0.5, 0.5))) * 0.45;")
    mat_lib.connect_material_expressions(tc, "", edge, "UV")

    emissive = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -80, 80)
    mat_lib.connect_material_expressions(tinted, "", emissive, "A")
    mat_lib.connect_material_expressions(edge, "", emissive, "B")

    mat_lib.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(path)
    return mat


def populate_phase3_house(mirror_quad, rt_bath, rt_hall, m_mirror, m_calm, m_defaced, m_sil):
    assert level_sub.load_level("/Game/Maps/L_SuburbanHouse"), "Failed loading L_SuburbanHouse"

    # Remove old static replacements or prior Phase 3 actors cleanly
    destroy_labels = {
        "HallA_PortraitCanvas_1",
        "Dining_Chair_30_340",
        "Bathroom_MirrorGlass",
        "HallB_NorthMirrorGlass",
        "HallA_Portrait_Anomaly_0",
        "Dining_Chair_Anomaly",
        "HallA_Door_Anomaly",
        "Mirror_Bathroom",
        "Mirror_HallB",
        "MirrorOnly_BathroomWatcher",
        "Bulb_Landing_Backlight",
    }
    for a in list(actor_sub.get_all_level_actors()):
        if not a:
            continue
        lbl = a.get_actor_label()
        if lbl in destroy_labels:
            actor_sub.destroy_actor(a)
        elif lbl in ("Bathroom_MirrorFrame", "HallB_NorthMirrorFrame"):
            tags = list(a.tags)
            if unreal.Name("SL_MirrorFrame") not in tags:
                tags.append(unreal.Name("SL_MirrorFrame"))
                a.tags = tags

    anomaly_cls = unreal.load_class(None, "/Script/SecondLook.SLAnomalyProp")
    mirror_cls = unreal.load_class(None, "/Script/SecondLook.SLLyingMirror")
    cube_mesh = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    chair_mesh = editor_asset_lib.load_asset("/Game/Meshes/House/SM_SL_Chair")
    oak_mat = editor_asset_lib.load_asset("/Game/Materials/M_SL_HardwoodFloorPolished")
    manny_mesh = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")

    # 1. Portrait Anomaly inside HallA middle frame (rotates slightly crooked & turns defaced on look-away)
    p_anom = unreal.EditorLevelLibrary.spawn_actor_from_class(
        anomaly_cls, unreal.Vector(104.2, 20.0, 165.0), unreal.Rotator(0.0, 0.0, 0.0))
    p_anom.set_actor_label("HallA_Portrait_Anomaly_0")
    p_anom.set_editor_property("AnomalyId", "HallA_Portrait_1")
    p_anom.set_editor_property("AnomalyKind", unreal.SLAnomalyKind.PORTRAIT_SWAP)
    p_anom.set_editor_property("NormalMaterial", m_calm)
    p_anom.set_editor_property("ShiftedMaterial", m_defaced)
    p_anom.set_editor_property("ShiftedRelativeRot", unreal.Rotator(roll=7.0, pitch=0.0, yaw=0.0))
    p_anom.set_editor_property("bRequireSeenOnceBeforeShift", True)
    p_anom.set_editor_property("DirectorPriority", 10)
    pm = p_anom.get_editor_property("PropMesh")
    pm.set_static_mesh(cube_mesh)
    pm.set_relative_scale3d(unreal.Vector(0.015, 0.54, 0.76))
    pm.set_material(0, m_calm)

    # 2. Dining Chair Anomaly (slides out into sightline & pivots toward HallwayA when unseen)
    c_anom = unreal.EditorLevelLibrary.spawn_actor_from_class(
        anomaly_cls, unreal.Vector(30.0, 340.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
    c_anom.set_actor_label("Dining_Chair_Anomaly")
    c_anom.set_editor_property("AnomalyId", "Dining_Chair_0")
    c_anom.set_editor_property("AnomalyKind", unreal.SLAnomalyKind.FURNITURE_DISPLACEMENT)
    c_anom.set_editor_property("NormalMaterial", oak_mat)
    c_anom.set_editor_property("ShiftedMaterial", oak_mat)
    c_anom.set_editor_property("NormalRelativeRot", unreal.Rotator(roll=0.0, pitch=0.0, yaw=180.0))
    c_anom.set_editor_property("ShiftedRelativeOffset", unreal.Vector(42.0, -82.0, 0.0))
    c_anom.set_editor_property("ShiftedRelativeRot", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-112.0))
    c_anom.set_editor_property("bRequireSeenOnceBeforeShift", True)
    c_anom.set_editor_property("DirectorPriority", 6)
    cm = c_anom.get_editor_property("PropMesh")
    cm.set_static_mesh(chair_mesh)
    cm.set_relative_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=180.0), False, True)
    cm.set_material(0, oak_mat)

    # 3. Silent Behind-Player Door Anomaly (creaks D_Living_HallA open when unseen)
    d_anom = unreal.EditorLevelLibrary.spawn_actor_from_class(
        anomaly_cls, unreal.Vector(-95.0, 120.0, 115.0), unreal.Rotator(0.0, 0.0, 0.0))
    d_anom.set_actor_label("HallA_Door_Anomaly")
    d_anom.set_editor_property("AnomalyId", "HallA_LivingDoor")
    d_anom.set_editor_property("AnomalyKind", unreal.SLAnomalyKind.DOOR_BEHIND_SHIFT)
    d_anom.set_editor_property("TargetDoorId", "D_Living_HallA")
    d_anom.set_editor_property("DoorShiftFraction", 0.65)
    d_anom.set_editor_property("bRequireSeenOnceBeforeShift", True)
    d_anom.set_editor_property("DirectorPriority", 3)

    # 4. Lying Mirrors (Bathroom + HallB North) — Yaw=-90 puts +X normal pointing South (-Y) into room
    for m_label, m_loc, rt in (
        ("Mirror_Bathroom", (360.0, 530.5, 485.0), rt_bath),
        ("Mirror_HallB", (40.0, 530.5, 485.0), rt_hall),
    ):
        mir = unreal.EditorLevelLibrary.spawn_actor_from_class(
            mirror_cls, unreal.Vector(*m_loc), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
        mir.set_actor_label(m_label)
        mir.set_editor_property("MirrorId", m_label)
        mir.set_editor_property("RenderTargetAsset", rt)
        mir.set_editor_property("MirrorBaseMaterial", m_mirror)
        mir.set_editor_property("MaxActiveDistanceCm", 700.0)
        mir.set_editor_property("CaptureSize", 512)
        surf = mir.get_editor_property("MirrorSurfaceMesh")
        surf.set_static_mesh(mirror_quad)
        surf.set_relative_rotation(unreal.Rotator(0.0, 0.0, 0.0), False, True)
        surf.set_material(0, m_mirror)

    # 5. MirrorOnly Mimic Watcher standing silently in open HallB->Bathroom doorway (Y=252, X=360, Z=320) facing North
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
    watcher = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkeletalMeshActor, unreal.Vector(360.0, 252.0, 320.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    watcher.set_actor_label("MirrorOnly_BathroomWatcher")
    watcher.tags = [unreal.Name("SL_MirrorOnly")]
    watcher.set_actor_hidden_in_game(False)
    skm = watcher.skeletal_mesh_component
    skm.set_skeletal_mesh_asset(manny_mesh)
    if idle_anim is not None:
        skm.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        skm.override_animation_data(idle_anim, is_looping=True, is_playing=True)
    for idx in range(skm.get_num_materials()):
        skm.set_material(idx, m_sil)
    skm.set_collision_profile_name("NoCollision")
    skm.set_hidden_in_game(False)
    skm.set_visible_in_scene_capture_only(True)

    # 6. Dim cold Landing backlight (non-shadow-casting, radius=265cm contained on upper floor Z>=303)
    # Silhouettes the watcher cleanly against the lit corridor wall behind it inside Bathroom mirror!
    spot = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SpotLight, unreal.Vector(330.0, 175.0, 568.0), unreal.Rotator(roll=0.0, pitch=-82.0, yaw=0.0))
    spot.set_actor_label("Bulb_Landing_Backlight")
    slc = spot.spot_light_component
    slc.set_editor_property("intensity", 65.0)
    slc.set_editor_property("attenuation_radius", 265.0)
    slc.set_editor_property("outer_cone_angle", 80.0)
    slc.set_editor_property("inner_cone_angle", 28.0)
    slc.set_editor_property("light_color", unreal.Color(175, 205, 240, 255))
    slc.set_editor_property("cast_shadows", False)

    level_sub.save_current_level()
    unreal.log("SL_PHASE3: Populated L_SuburbanHouse with Anomalies, LyingMirrors, and MirrorOnlyWatcher")


def main():
    mirror_quad = import_mirror_quad_mesh()
    rt_bath = create_render_target("RT_SL_Mirror_Bathroom")
    rt_hall = create_render_target("RT_SL_Mirror_HallB")
    m_calm, m_defaced = create_portrait_materials()
    m_sil = create_mirror_only_silhouette_material()
    m_mirror = create_mirror_capture_material(rt_bath)
    populate_phase3_house(mirror_quad, rt_bath, rt_hall, m_mirror, m_calm, m_defaced, m_sil)
    unreal.log("SL_PHASE3_ASSETS_OK=1")


if __name__ == "__main__":
    main()
