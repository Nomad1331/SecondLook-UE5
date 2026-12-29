"""
Second Look — Phase 2 Materials, Enhanced Input & CamOnly Evidence Marker Builder
===============================================================================
1. Creates /Game/Materials/M_SL_BodycamLens (PostProcess material with CamWeight=0 clean pass-through
   and CamWeight=1 subtle wide-lens CMOS vignette, cool sensor tint, and micro grain).
2. Creates /Game/Input/IA_SL_* and /Game/Input/IMC_SL_Default Enhanced Input assets.
3. Adds one tagged 'SL_CamOnly' clue plaque to /Game/Maps/L_SuburbanHouse for Phase 2 visibility tests.

Run via:
UnrealEditor-Cmd.exe SecondLook.uproject -AllowCommandletRendering -ExecutePythonScript=Scripts/BuildPhase2Assets.py -unattended -nop4 -nosplash
"""
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mat_lib = unreal.MaterialEditingLibrary


def create_bodycam_lens_material():
    mat_path = "/Game/Materials/M_SL_BodycamLens"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)

    mat = asset_tools.create_asset("M_SL_BodycamLens", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)

    # Unwarped eye-view scene RGB (ComponentMask R,G,B converts SceneTexture float4 -> float3 avoiding SM6 float4*float3 error)
    scene_tex_clean = mat_lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -920, -240)
    scene_tex_clean.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    clean_rgb = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -680, -240)
    clean_rgb.set_editor_property("r", True)
    clean_rgb.set_editor_property("g", True)
    clean_rgb.set_editor_property("b", True)
    clean_rgb.set_editor_property("a", False)
    mat_lib.connect_material_expressions(scene_tex_clean, "Color", clean_rgb, "Input")

    # Subtle optical barrel warp in ViewportUV converted cleanly via ViewportUVToSceneTextureUV (r.ScreenPercentage=85 safe!)
    barrel_uv = mat_lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -1180, 60)
    barrel_uv.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    barrel_uv.set_editor_property("inputs", [])
    barrel_uv.set_editor_property(
        "code",
        "float2 uv = GetViewportUV(Parameters);\n"
        "float2 d = uv - float2(0.5, 0.5);\n"
        "float2 w = clamp(uv - d * (dot(d, d) * 0.10), float2(0.002, 0.002), float2(0.998, 0.998));\n"
        "return ViewportUVToSceneTextureUV(w, 14);"
    )

    scene_tex_warp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -920, 60)
    scene_tex_warp.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    mat_lib.connect_material_expressions(barrel_uv, "", scene_tex_warp, "Coordinates")

    warp_rgb = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -680, 60)
    warp_rgb.set_editor_property("r", True)
    warp_rgb.set_editor_property("g", True)
    warp_rgb.set_editor_property("b", True)
    warp_rgb.set_editor_property("a", False)
    mat_lib.connect_material_expressions(scene_tex_warp, "Color", warp_rgb, "Input")

    # Cool low-light CMOS tint (float3 * float3 = valid SM6)
    tint = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -680, 220)
    tint.set_editor_property("constant", unreal.LinearColor(0.88, 1.02, 0.94, 1.0))
    graded = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -440, 80)
    mat_lib.connect_material_expressions(warp_rgb, "", graded, "A")
    mat_lib.connect_material_expressions(tint, "", graded, "B")

    cam_weight = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -440, 260)
    cam_weight.set_editor_property("parameter_name", "CamWeight")
    cam_weight.set_editor_property("default_value", 0.0)

    lerp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -180, -40)
    mat_lib.connect_material_expressions(clean_rgb, "", lerp, "A")
    mat_lib.connect_material_expressions(graded, "", lerp, "B")
    mat_lib.connect_material_expressions(cam_weight, "", lerp, "Alpha")

    mat_lib.connect_material_property(lerp, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    unreal.log("SL_PHASE2: Created /Game/Materials/M_SL_BodycamLens")
    return mat


def create_input_action(name, val_type):
    path = f"/Game/Input/{name}"
    if editor_asset_lib.does_asset_exist(path):
        ia = editor_asset_lib.load_asset(path)
    else:
        ia = asset_tools.create_asset(name, "/Game/Input", unreal.InputAction, None)
    assert ia is not None, f"Failed creating InputAction {name}"
    ia.set_editor_property("value_type", val_type)
    editor_asset_lib.save_asset(path)
    return ia


def make_key(key_name):
    k = unreal.Key()
    k.import_text(key_name)
    return k


def add_mapping_with_modifiers(imc, ia, key_name, negate=False, swizzle=False):
    k = make_key(key_name)
    imc.map_key(ia, k)
    if negate or swizzle:
        dkm = imc.get_editor_property("default_key_mappings")
        mappings = list(dkm.get_editor_property("mappings"))
        last = mappings[-1]
        mods = []
        if swizzle:
            mods.append(unreal.InputModifierSwizzleAxis(outer=imc))
        if negate:
            mods.append(unreal.InputModifierNegate(outer=imc))
        last.set_editor_property("modifiers", mods)
        mappings[-1] = last
        dkm.set_editor_property("mappings", mappings)
        imc.set_editor_property("default_key_mappings", dkm)


def create_enhanced_input_assets():
    ia_move = create_input_action("IA_SL_Move", unreal.InputActionValueType.AXIS2D)
    ia_look = create_input_action("IA_SL_Look", unreal.InputActionValueType.AXIS2D)
    ia_sprint = create_input_action("IA_SL_Sprint", unreal.InputActionValueType.BOOLEAN)
    ia_crouch = create_input_action("IA_SL_Crouch", unreal.InputActionValueType.BOOLEAN)
    ia_flash = create_input_action("IA_SL_Flashlight", unreal.InputActionValueType.BOOLEAN)
    ia_interact = create_input_action("IA_SL_Interact", unreal.InputActionValueType.BOOLEAN)
    ia_raise = create_input_action("IA_SL_RaiseCam", unreal.InputActionValueType.BOOLEAN)
    ia_pause = create_input_action("IA_SL_Pause", unreal.InputActionValueType.BOOLEAN)

    imc_path = "/Game/Input/IMC_SL_Default"
    if editor_asset_lib.does_asset_exist(imc_path):
        editor_asset_lib.delete_asset(imc_path)
    imc = asset_tools.create_asset("IMC_SL_Default", "/Game/Input", unreal.InputMappingContext, None)
    assert imc is not None, "Failed creating IMC_SL_Default"

    add_mapping_with_modifiers(imc, ia_move, "W", negate=False, swizzle=True)
    add_mapping_with_modifiers(imc, ia_move, "S", negate=True, swizzle=True)
    add_mapping_with_modifiers(imc, ia_move, "D", negate=False, swizzle=False)
    add_mapping_with_modifiers(imc, ia_move, "A", negate=True, swizzle=False)
    add_mapping_with_modifiers(imc, ia_look, "Mouse2D", negate=False, swizzle=False)
    add_mapping_with_modifiers(imc, ia_sprint, "LeftShift")
    add_mapping_with_modifiers(imc, ia_crouch, "C")
    add_mapping_with_modifiers(imc, ia_crouch, "LeftControl")
    add_mapping_with_modifiers(imc, ia_flash, "F")
    add_mapping_with_modifiers(imc, ia_interact, "E")
    add_mapping_with_modifiers(imc, ia_raise, "RightMouseButton")
    add_mapping_with_modifiers(imc, ia_pause, "Escape")

    editor_asset_lib.save_asset(imc_path)
    unreal.log("SL_PHASE2: Created /Game/Input/IMC_SL_Default + 8 IA_SL_* assets")


def place_cam_only_evidence_in_house():
    mat_path = "/Game/Materials/M_SL_CamOnlyCrimson"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset("M_SL_CamOnlyCrimson", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -280, -80)
    col.set_editor_property("constant", unreal.LinearColor(0.85, 0.08, 0.08, 1.0))
    mat_lib.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)

    assert level_sub.load_level("/Game/Maps/L_SuburbanHouse"), "Failed loading L_SuburbanHouse"
    for a in list(actor_sub.get_all_level_actors()):
        if a and a.get_actor_label() == "CamOnly_HallA_Marker":
            actor_sub.destroy_actor(a)

    cube = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    # Tall eerie crimson CamOnly silhouette marker in center of HallwayA (hidden in Eye-View, revealed on [RMB]!)
    marker = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(10.0, 20.0, 128.0), unreal.Rotator(0.0, 0.0, 0.0))
    marker.set_actor_label("CamOnly_HallA_Marker")
    marker.tags = [unreal.Name("SL_CamOnly")]
    marker.set_actor_hidden_in_game(True)
    smc = marker.static_mesh_component
    smc.set_static_mesh(cube)
    marker.set_actor_scale3d(unreal.Vector(0.32, 0.32, 1.85))
    smc.set_material(0, mat)
    smc.set_collision_profile_name("NoCollision")
    level_sub.save_current_level()
    unreal.log("SL_PHASE2: Placed CamOnly_HallA_Marker in L_SuburbanHouse")


def main():
    create_bodycam_lens_material()
    create_enhanced_input_assets()
    place_cam_only_evidence_in_house()
    unreal.log("SL_PHASE2_ASSETS_OK=1")


if __name__ == "__main__":
    main()
