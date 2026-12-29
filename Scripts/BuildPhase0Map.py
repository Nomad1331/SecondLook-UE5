"""
Second Look — Phase 0 Benchmark Corridor Builder (L_BenchmarkHouse)
====================================================================
Builds a fast, zero-warning indoor benchmark room/hallway with 1 practical bulb +
PlayerStart + Cube geometry for DataValidation, MapCheck, and 60+ FPS profiling.

Run via:
UnrealEditor-Cmd.exe SecondLook.uproject -AllowCommandletRendering -ExecutePythonScript=Scripts/BuildPhase0Map.py -unattended -nop4 -nosplash
"""
import unreal

editor_asset_lib = unreal.EditorAssetLibrary
level_lib = unreal.EditorLevelLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def make_rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def spawn_box(cube_mesh, loc_cm, scale_xyz, label, mat=None):
    actor = level_lib.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc_cm), make_rot())
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_static_mesh(cube_mesh)
    actor.set_actor_scale3d(unreal.Vector(*scale_xyz))
    if mat:
        smc.set_material(0, mat)
    return actor


def main():
    unreal.log("SL_PHASE0: Building /Game/Maps/L_BenchmarkHouse...")
    cube_mesh = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    floor_mat = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Wood_Oak")
    wall_mat = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Concrete_Panels")

    target_map = "/Game/Maps/L_BenchmarkHouse"
    if editor_asset_lib.does_asset_exist(target_map):
        editor_asset_lib.delete_asset(target_map)

    assert level_sub.new_level(target_map), "Failed to create L_BenchmarkHouse"

    # Ground, ceiling & enclosing corridor walls (14m x 4m x 3m indoor shell)
    spawn_box(cube_mesh, (0, 0, -25), (16.0, 5.0, 0.5), "CorridorFloor", floor_mat)
    spawn_box(cube_mesh, (0, 0, 325), (16.0, 5.0, 0.5), "CorridorCeiling", wall_mat)
    spawn_box(cube_mesh, (0, -260, 150), (16.0, 0.4, 3.2), "WallLeft", wall_mat)
    spawn_box(cube_mesh, (0, 260, 150), (16.0, 0.4, 3.2), "WallRight", wall_mat)
    spawn_box(cube_mesh, (-800, 0, 150), (0.4, 5.4, 3.2), "WallBack", wall_mat)
    spawn_box(cube_mesh, (800, 0, 150), (0.4, 5.4, 3.2), "WallFront", wall_mat)

    # Single practical tungsten bulb (non-shadow-casting per 60+ FPS indoor budget!)
    bulb = level_lib.spawn_actor_from_class(unreal.PointLight, unreal.Vector(220, 0, 275))
    bulb.set_actor_label("HallwayPracticalBulb")
    plc = bulb.point_light_component
    plc.set_intensity(140.0)
    plc.set_light_color(unreal.LinearColor(1.0, 0.78, 0.54))
    plc.set_attenuation_radius(950.0)
    plc.set_cast_shadows(False)

    pp = level_lib.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("BenchmarkPostProcess")
    pp.set_editor_property("unbound", True)

    ps = level_lib.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-520, 0, 95), make_rot(yaw=0))
    ps.set_actor_label("PlayerStart_Corridor")

    level_sub.save_current_level()
    unreal.log("SL_PHASE0_MAP_BUILD_OK=1")


if __name__ == "__main__":
    main()
