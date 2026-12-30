"""
Second Look — Phase 4 Bodycam DVR Input, PlaybackOnly Contradictions & Mimic Stalker
=====================================================================================
1. Adds /Game/Input/IA_SL_DvrScrub (R) and IA_SL_ScrubWheel (MouseWheelAxis) to IMC_SL_Default.
2. Creates M_SL_MimicSilhouette & M_SL_PlaybackOnlyContradiction (used_with_skeletal_mesh=True).
3. Spawns PlaybackOnly_HallATapeWatcher (SL_PlaybackOnly) & MimicStalker_Main (ASLMimicStalker) in L_SuburbanHouse.
"""
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mat_lib = unreal.MaterialEditingLibrary


def ensure_input_action(name, val_type):
    path = f"/Game/Input/{name}"
    if editor_asset_lib.does_asset_exist(path):
        ia = editor_asset_lib.load_asset(path)
    else:
        ia = asset_tools.create_asset(name, "/Game/Input", unreal.InputAction, None)
    assert ia is not None, f"Failed creating InputAction {name}"
    ia.set_editor_property("value_type", val_type)
    editor_asset_lib.save_asset(path)
    return ia


def update_input_mapping_context():
    ia_dvr = ensure_input_action("IA_SL_DvrScrub", unreal.InputActionValueType.BOOLEAN)
    ia_wheel = ensure_input_action("IA_SL_ScrubWheel", unreal.InputActionValueType.AXIS1D)

    imc = editor_asset_lib.load_asset("/Game/Input/IMC_SL_Default")
    assert imc is not None, "Missing /Game/Input/IMC_SL_Default"

    dkm = imc.get_editor_property("default_key_mappings")
    existing = list(dkm.get_editor_property("mappings"))
    mapped_actions = {m.get_editor_property("action") for m in existing}

    imc.modify()
    for ia, key_name in ((ia_dvr, "R"), (ia_wheel, "MouseWheelAxis")):
        if ia not in mapped_actions:
            k = unreal.Key()
            k.import_text(key_name)
            imc.map_key(ia, k)

    # Re-assign default_key_mappings & force save even if UObject dirty tracking missed map_key()
    re_dkm = imc.get_editor_property("default_key_mappings")
    imc.set_editor_property("default_key_mappings", re_dkm)
    saved_ok = editor_asset_lib.save_asset("/Game/Input/IMC_SL_Default", only_if_is_dirty=False)
    assert saved_ok, "Failed saving updated IMC_SL_Default"

    reloaded = editor_asset_lib.load_asset("/Game/Input/IMC_SL_Default")
    reloaded_names = {
        m.get_editor_property("action").get_name()
        for m in reloaded.get_editor_property("default_key_mappings").get_editor_property("mappings")
        if m.get_editor_property("action") is not None
    }
    assert "IA_SL_DvrScrub" in reloaded_names and "IA_SL_ScrubWheel" in reloaded_names, (
        f"IMC_SL_Default verification failed! Present actions: {sorted(reloaded_names)}"
    )
    unreal.log("SL_PHASE4: Verified IMC_SL_Default saved with IA_SL_DvrScrub (R) + IA_SL_ScrubWheel (MouseWheelAxis)")


def create_stalker_material(mat_name, base_col, rim_col):
    path = f"/Game/Materials/{mat_name}"
    if editor_asset_lib.does_asset_exist(path):
        editor_asset_lib.delete_asset(path)
    mat = asset_tools.create_asset(mat_name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)

    base = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -380, -80)
    base.set_editor_property("constant", unreal.LinearColor(*base_col, 1.0))
    rough = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 50)
    rough.set_editor_property("r", 0.92)
    spec = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 120)
    spec.set_editor_property("r", 0.08)

    fresnel = mat_lib.create_material_expression(mat, unreal.MaterialExpressionFresnel, -420, 220)
    fresnel.set_editor_property("exponent", 3.8)
    rim = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -420, 320)
    rim.set_editor_property("constant", unreal.LinearColor(*rim_col, 1.0))
    rim_mul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 240)
    mat_lib.connect_material_expressions(fresnel, "", rim_mul, "A")
    mat_lib.connect_material_expressions(rim, "", rim_mul, "B")

    mat_lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mat_lib.connect_material_property(rim_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(path)
    return mat


def populate_phase4_house(m_mimic, m_playback):
    assert level_sub.load_level("/Game/Maps/L_SuburbanHouse"), "Failed loading L_SuburbanHouse"

    cleanup = {"PlaybackOnly_HallATapeWatcher", "MimicStalker_Main"}
    for a in list(actor_sub.get_all_level_actors()):
        if a and a.get_actor_label() in cleanup:
            actor_sub.destroy_actor(a)

    hollow_mesh = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/SKM_SL_HollowGuest")
    idle_anim = editor_asset_lib.load_asset("/Game/Characters/HollowGuest/Anim_HG_Idle")
    assert hollow_mesh is not None, "Missing SKM_SL_HollowGuest"

    # 1. PlaybackOnly Hollow Guest in center HallwayA (local +Y @ yaw=180 faces South -Y toward DVR camera at Y=-270)
    # Strictly invisible in Live Eye-View & Mirrors; visible ONLY inside DVR Playback buffer!
    tape_watcher = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkeletalMeshActor, unreal.Vector(10.0, -40.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=180.0))
    tape_watcher.set_actor_label("PlaybackOnly_HallATapeWatcher")
    tape_watcher.tags = [unreal.Name("SL_PlaybackOnly")]
    tape_watcher.set_actor_hidden_in_game(False)
    skm = tape_watcher.skeletal_mesh_component
    skm.set_skeletal_mesh_asset(hollow_mesh)
    if idle_anim is not None:
        skm.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        skm.override_animation_data(idle_anim, is_looping=True, is_playing=True)
    # Keep native 4 matte CC0 materials (caught on tape with natural human clothing/ashen skin!)
    skm.set_collision_profile_name("NoCollision")
    skm.set_hidden_in_game(False)
    skm.set_visible_in_scene_capture_only(True)

    # 2. Live Humanoid Mimic Stalker starting dormant upstairs in dark HallwayB
    stalker_cls = unreal.load_class(None, "/Script/SecondLook.SLMimicStalker")
    stalker = unreal.EditorLevelLibrary.spawn_actor_from_class(
        stalker_cls, unreal.Vector(40.0, 180.0, 320.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    stalker.set_actor_label("MimicStalker_Main")

    level_sub.save_current_level()
    unreal.log("SL_PHASE4: Populated L_SuburbanHouse with PlaybackOnly_HallATapeWatcher + MimicStalker_Main")


def main():
    update_input_mapping_context()
    m_mimic = create_stalker_material("M_SL_MimicSilhouette", (0.012, 0.012, 0.015), (0.018, 0.022, 0.028))
    m_playback = create_stalker_material("M_SL_PlaybackOnlyContradiction", (0.018, 0.022, 0.020), (0.065, 0.085, 0.075))
    populate_phase4_house(m_mimic, m_playback)
    unreal.log("SL_PHASE4_ASSETS_OK=1")


if __name__ == "__main__":
    main()
