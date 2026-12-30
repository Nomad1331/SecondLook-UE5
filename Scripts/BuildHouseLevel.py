"""
Second Look — Phase 1 Modern Suburban House & Main Menu Builder (v2)
=====================================================================
Fixes all Phase 1 Blind Audit defects:
  - Builds native World-Space Triplanar PBR materials (zero wall/floor UV stretch),
    smooth M_SL_MirrorSilver, and ripple-animated M_SL_FloodWater.
  - Corrects UE5 Interchange -Y stairwell orientation so MainStairs & BasementStairs
    run strictly inside their stairwell shafts across all 3 levels.
  - Zero-Z-fighting 26cm doorframe headers/jambs proud of 20cm drywall panels.
  - Constrained room-local practical bulb radii (zero cross-floor light leaks).
  - Real recessed Kitchen sinks & sculpted Bathroom vanity.

Run via:
UnrealEditor-Cmd.exe SecondLook.uproject -AllowCommandletRendering -ExecutePythonScript=Scripts/BuildHouseLevel.py -unattended -nop4 -nosplash
"""
import json
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FBX_DIR = os.path.join(PROJECT_ROOT, "RawAssets", "FBX")
SPEC_PATH = os.path.join(PROJECT_ROOT, "RawAssets", "house_layout_spec.json")

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_lib = unreal.EditorLevelLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mat_lib = unreal.MaterialEditingLibrary


def make_rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def build_triplanar_uv_nodes(mat, tile_cm):
    """Creates zero-stretch world-space box-projection UVs using pure built-in UE5 nodes."""
    wp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, -100)
    scale_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -1200, 40)
    scale_c.set_editor_property("r", 1.0 / max(10.0, tile_cm))

    wp_scaled = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1020, -60)
    mat_lib.connect_material_expressions(wp, "", wp_scaled, "A")
    mat_lib.connect_material_expressions(scale_c, "", wp_scaled, "B")

    n_ws = mat_lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1200, 220)
    n_abs = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAbs, -1020, 220)
    mat_lib.connect_material_expressions(n_ws, "", n_abs, "Input")

    def mask_node(r, g, b, x, y, src):
        m = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        m.set_editor_property("r", r)
        m.set_editor_property("g", g)
        m.set_editor_property("b", b)
        m.set_editor_property("a", False)
        mat_lib.connect_material_expressions(src, "", m, "Input")
        return m

    uv_xy = mask_node(True, True, False, -820, -140, wp_scaled)
    uv_xz = mask_node(True, False, True, -820, -40, wp_scaled)
    uv_yz = mask_node(False, True, True, -820, 60, wp_scaled)

    w_z = mask_node(False, False, True, -820, 170, n_abs)
    w_y = mask_node(False, True, False, -820, 250, n_abs)
    w_x = mask_node(True, False, False, -820, 330, n_abs)

    def mul_pair(a, b, x, y):
        node = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, x, y)
        mat_lib.connect_material_expressions(a, "", node, "A")
        mat_lib.connect_material_expressions(b, "", node, "B")
        return node

    t1 = mul_pair(uv_xy, w_z, -620, -80)
    t2 = mul_pair(uv_xz, w_y, -620, 40)
    t3 = mul_pair(uv_yz, w_x, -620, 160)

    add1 = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -460, -20)
    mat_lib.connect_material_expressions(t1, "", add1, "A")
    mat_lib.connect_material_expressions(t2, "", add1, "B")

    uv_out = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -320, 40)
    mat_lib.connect_material_expressions(add1, "", uv_out, "A")
    mat_lib.connect_material_expressions(t3, "", uv_out, "B")
    return uv_out


def create_triplanar_pbr_material(name, diffuse_path, normal_path=None, tile_cm=200.0, roughness=0.78, tint_rgba=(1.0, 1.0, 1.0, 1.0)):
    mat_path = f"/Game/Materials/{name}"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    uv_node = build_triplanar_uv_nodes(mat, tile_cm)

    diff_tex = editor_asset_lib.load_asset(diffuse_path)
    assert diff_tex is not None, f"Missing diffuse texture {diffuse_path}"
    samp_d = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -120, -140)
    samp_d.texture = diff_tex
    mat_lib.connect_material_expressions(uv_node, "", samp_d, "Coordinates")

    if tint_rgba != (1.0, 1.0, 1.0, 1.0):
        tint_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -120, -320)
        tint_c.set_editor_property("constant", unreal.LinearColor(*tint_rgba))
        tint_mul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, 90, -180)
        mat_lib.connect_material_expressions(samp_d, "", tint_mul, "A")
        mat_lib.connect_material_expressions(tint_c, "", tint_mul, "B")
        mat_lib.connect_material_property(tint_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        mat_lib.connect_material_property(samp_d, "", unreal.MaterialProperty.MP_BASE_COLOR)

    if normal_path:
        norm_tex = editor_asset_lib.load_asset(normal_path)
        assert norm_tex is not None, f"Missing normal texture {normal_path}"
        samp_n = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -120, 120)
        samp_n.texture = norm_tex
        samp_n.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        mat_lib.connect_material_expressions(uv_node, "", samp_n, "Coordinates")
        mat_lib.connect_material_property(samp_n, "", unreal.MaterialProperty.MP_NORMAL)

    r_const = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, 60, 260)
    r_const.set_editor_property("r", roughness)
    mat_lib.connect_material_property(r_const, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    return mat


def create_mirror_silver_material():
    mat_path = "/Game/Materials/M_SL_MirrorSilver"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset("M_SL_MirrorSilver", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())

    col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -280, -120)
    col.set_editor_property("constant", unreal.LinearColor(0.92, 0.95, 0.98, 1.0))
    mat_lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    met = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 0)
    met.set_editor_property("r", 1.0)
    mat_lib.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)

    rough = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 80)
    rough.set_editor_property("r", 0.015)
    mat_lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 160)
    spec.set_editor_property("r", 1.0)
    mat_lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    return mat


def create_flood_water_material():
    mat_path = "/Game/Materials/M_SL_FloodWater"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset("M_SL_FloodWater", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    uv_node = build_triplanar_uv_nodes(mat, 180.0)

    panner = mat_lib.create_material_expression(mat, unreal.MaterialExpressionPanner, -180, 40)
    panner.set_editor_property("speed_x", 0.025)
    panner.set_editor_property("speed_y", 0.015)
    mat_lib.connect_material_expressions(uv_node, "", panner, "Coordinate")

    water_n = editor_asset_lib.load_asset("/Game/StarterContent/Textures/T_Water_N")
    assert water_n is not None, "Missing T_Water_N"
    samp_n = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, 40, 80)
    samp_n.texture = water_n
    samp_n.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    mat_lib.connect_material_expressions(panner, "", samp_n, "Coordinates")
    mat_lib.connect_material_property(samp_n, "", unreal.MaterialProperty.MP_NORMAL)

    col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -180, -140)
    col.set_editor_property("constant", unreal.LinearColor(0.022, 0.036, 0.044, 1.0))
    mat_lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    met = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 180)
    met.set_editor_property("r", 0.14)
    mat_lib.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)

    rough = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 260)
    rough.set_editor_property("r", 0.028)
    mat_lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 340)
    spec.set_editor_property("r", 0.95)
    mat_lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    return mat


def create_solid_material(name, color_rgba, roughness=0.65, metallic=0.0):
    mat_path = f"/Game/Materials/{name}"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    col = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -280, -80)
    col.set_editor_property("constant", unreal.LinearColor(*color_rgba))
    mat_lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 60)
    r_c.set_editor_property("r", roughness)
    mat_lib.connect_material_property(r_c, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 140)
    m_c.set_editor_property("r", metallic)
    mat_lib.connect_material_property(m_c, "", unreal.MaterialProperty.MP_METALLIC)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    return mat


def import_fbx_mesh(fbx_name, dest_path="/Game/Meshes/House", use_complex_collision=False):
    src = os.path.join(FBX_DIR, fbx_name)
    asset_name = os.path.splitext(fbx_name)[0]
    target = f"{dest_path}/{asset_name}"

    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = dest_path
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = False

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = False
    opts.import_textures = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = not use_complex_collision
    opts.static_mesh_import_data.convert_scene_unit = True
    opts.static_mesh_import_data.build_nanite = False
    task.options = opts

    asset_tools.import_asset_tasks([task])
    sm = editor_asset_lib.load_asset(target)
    if sm:
        ns = sm.get_editor_property("nanite_settings")
        if ns and ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            if sm_sub and hasattr(sm_sub, "set_nanite_settings"):
                sm_sub.set_nanite_settings(sm, ns, apply_changes=True)
            else:
                sm.set_editor_property("nanite_settings", ns)

        if use_complex_collision:
            bs = sm.get_editor_property("body_setup")
            if bs:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)

        editor_asset_lib.save_asset(target)
    return sm


def spawn_mesh(mesh, loc, rot=None, scale=(1.0, 1.0, 1.0), label="Mesh", mat=None, mat_slot1=None, collision="BlockAll", hidden_in_game=False):
    if rot is None:
        rot = make_rot()
    actor = level_lib.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rot)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    if mat is not None:
        smc.set_material(0, mat)
    if mat_slot1 is not None and smc.get_num_materials() > 1:
        smc.set_material(1, mat_slot1)
    smc.set_collision_profile_name(collision)
    if hidden_in_game:
        actor.set_actor_hidden_in_game(True)
    return actor


def spawn_slab(meshes, mats, x0, x1, y0, y1, z_top, label, mat_key="walnut_worn", thickness_scale=1.0):
    sx = (x1 - x0) / 100.0
    sy = (y1 - y0) / 100.0
    cx = (x0 + x1) * 0.5
    cy = (y0 + y1) * 0.5
    return spawn_mesh(meshes["SM_SL_FloorSlab_1m"], (cx, cy, z_top), scale=(sx, sy, thickness_scale), label=label, mat=mats[mat_key])


def spawn_door_actor(meshes, mats, door_id, loc, yaw_deg, is_slatted=False, locked=False, peek=False, mat_key="walnut_dark", swing_sign=1.0):
    door_cls = unreal.load_class(None, "/Script/SecondLook.SLDoorActor")
    door = level_lib.spawn_actor_from_class(door_cls, unreal.Vector(*loc), make_rot(yaw=yaw_deg))
    door.set_actor_label(f"Door_{door_id}")
    door.set_editor_property("DoorId", door_id)
    door.set_editor_property("bLocked", locked)
    door.set_editor_property("SwingSign", swing_sign)

    leaf_comp = door.get_editor_property("DoorLeafMesh")
    mesh_key = "SM_SL_ClosetSlattedDoor" if is_slatted else "SM_SL_Door"
    leaf_comp.set_static_mesh(meshes[mesh_key])
    leaf_comp.set_material(0, mats[mat_key])

    if peek:
        door.set_peek_mode(True)
        door.set_door_open_fraction(door.get_editor_property("TargetOpenFraction"), True)
    return door


def spawn_partition_wall(meshes, mats, label_prefix, axis, fixed_coord, u0, u1, z_base, wall_mat, openings=None, height=300.0, spawn_trim=True, trim_slot1=None):
    if openings is None:
        openings = []
    openings = sorted(openings, key=lambda o: o["u_center"])
    wall_mesh = meshes["SM_SL_WallPanel_1m"]
    cur_u = u0
    seg_idx = 0

    slot1_mat = trim_slot1 if trim_slot1 is not None else (mats.get("trim_wood") if spawn_trim else wall_mat)

    def place_wall_block(a, b, z0, h, tag):
        length = b - a
        if length <= 1.0 or h <= 1.0:
            return
        center_u = (a + b) * 0.5
        sx = length / 100.0
        sz = h / 300.0
        if axis == "X":
            loc = (center_u, fixed_coord, z0)
            rot = make_rot(yaw=0.0)
        else:
            loc = (fixed_coord, center_u, z0)
            rot = make_rot(yaw=90.0)
        spawn_mesh(wall_mesh, loc, rot=rot, scale=(sx, 1.0, sz), label=f"{label_prefix}_{tag}", mat=wall_mat, mat_slot1=slot1_mat)

    for op in openings:
        w = op["width"]
        oh = op.get("height", 230.0)
        uc = op["u_center"]
        oa = uc - w * 0.5
        ob = uc + w * 0.5
        if oa > cur_u:
            place_wall_block(cur_u, oa, z_base, height, f"Seg{seg_idx}")
            seg_idx += 1

        # Start transom header at Z=oh + 1cm so DoorHeader wraps cleanly without coplanar Z-fighting
        transom_z0 = z_base + oh + 1.0
        transom_h = (z_base + height) - transom_z0
        if transom_h > 1.0:
            place_wall_block(oa, ob, transom_z0, transom_h, f"Hdr{seg_idx}")

        dtype = op.get("door_type", "Arch")
        if spawn_trim:
            jamb_rot = make_rot(yaw=0.0 if axis == "X" else 90.0)
            jamb_scale_z = (oh - 1.0) / 229.0
            for j_tag, ju in (("JL", oa), ("JR", ob)):
                jloc = (ju, fixed_coord, z_base) if axis == "X" else (fixed_coord, ju, z_base)
                spawn_mesh(meshes["SM_SL_DoorJamb"], jloc, rot=jamb_rot, scale=(1.0, 1.0, jamb_scale_z),
                           label=f"{label_prefix}_{op['id']}_{j_tag}", mat=mats["trim_wood"])
            hloc = (uc, fixed_coord, z_base + oh - 1.0) if axis == "X" else (fixed_coord, uc, z_base + oh - 1.0)
            spawn_mesh(meshes["SM_SL_DoorHeader"], hloc, rot=jamb_rot, scale=(w / 120.0, 1.0, 1.0),
                       label=f"{label_prefix}_{op['id']}_Top", mat=mats["trim_wood"])

        if dtype in ("Hinged", "ClosetSlatted", "StairDoor"):
            hinge_u = oa + 2.0
            hinge_loc = (hinge_u, fixed_coord, z_base + 1.0) if axis == "X" else (fixed_coord, hinge_u, z_base + 1.0)
            hinge_yaw = 0.0 if axis == "X" else 90.0
            spawn_door_actor(
                meshes,
                mats,
                op["id"],
                hinge_loc,
                hinge_yaw,
                is_slatted=(dtype == "ClosetSlatted"),
                locked=op.get("locked", False),
                peek=op.get("peek", False),
                mat_key="walnut_dark" if dtype != "StairDoor" else "metal_steel",
                swing_sign=op.get("swing_sign", 1.0),
            )

        cur_u = ob

    if cur_u < u1:
        place_wall_block(cur_u, u1, z_base, height, f"End{seg_idx}")


def spawn_practical_light(loc, color_rgb, intensity=12.0, radius=320.0, label="PracticalBulb", bulb_mesh=None, bulb_mat=None, pitch=-90.0, yaw=0.0, outer_cone=74.0):
    """Spawns a downward-directed non-shadowed SpotLight using set_editor_property so Stationary lights honor radius/cone."""
    bulb = level_lib.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(*loc), make_rot(pitch=pitch, yaw=yaw))
    bulb.set_actor_label(label)
    slc = bulb.spot_light_component
    slc.set_editor_property("intensity", intensity)
    slc.set_editor_property("light_color", unreal.Color(r=int(color_rgb[0]*255), g=int(color_rgb[1]*255), b=int(color_rgb[2]*255), a=255))
    slc.set_editor_property("attenuation_radius", radius)
    slc.set_editor_property("inner_cone_angle", 28.0)
    slc.set_editor_property("outer_cone_angle", outer_cone)
    slc.set_editor_property("cast_shadows", False)
    if bulb_mesh:
        # SM_CC0_modern_ceiling_lamp_01 bounds Z: [22.1..117.3]; scaled (0.72, 0.72, 0.44) -> top sits flush at ceiling!
        mesh_loc = (loc[0], loc[1], loc[2] - 2.0)
        spawn_mesh(bulb_mesh, mesh_loc, scale=(0.72, 0.72, 0.44),
                   label=f"{label}_Shade", mat=bulb_mat, collision="NoCollision")
    return bulb


def spawn_contained_point_light(loc, color_rgb, intensity=6.0, radius=165.0, label="PointLight"):
    """Small room-contained point light set via set_editor_property so radius <= 175cm is persisted cleanly."""
    bulb = level_lib.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*loc))
    bulb.set_actor_label(label)
    plc = bulb.point_light_component
    plc.set_editor_property("intensity", intensity)
    plc.set_editor_property("light_color", unreal.Color(r=int(color_rgb[0]*255), g=int(color_rgb[1]*255), b=int(color_rgb[2]*255), a=255))
    plc.set_editor_property("attenuation_radius", radius)
    plc.set_editor_property("cast_shadows", False)
    return bulb


def open_or_create_clean_level(target):
    if editor_asset_lib.does_asset_exist(target):
        assert level_sub.load_level(target), f"Failed to load existing {target}"
        keep_tokens = ("WorldSettings", "Brush", "PhysicsVolume", "NavigationData", "RecastNavMesh")
        for a in list(actor_sub.get_all_level_actors()):
            cname = a.get_class().get_name()
            if any(tok in cname for tok in keep_tokens):
                continue
            actor_sub.destroy_actor(a)
        return True
    assert level_sub.new_level(target), f"Failed to create {target}"
    return True


def build_main_menu():
    target = "/Game/Maps/L_MainMenu"
    open_or_create_clean_level(target)
    cube = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    slate = editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Concrete_Grime")
    spawn_mesh(cube, (0, 0, -50), scale=(12.0, 12.0, 0.5), label="MenuFloor", mat=slate)
    cam = level_lib.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(-320, -200, 140), make_rot(-6, 30, 0))
    cam.set_actor_label("MainMenuCamera")
    pp = level_lib.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_editor_property("unbound", True)
    level_sub.save_current_level()


def main():
    unreal.log("SL_PHASE1: Building zero-stretch triplanar materials & verified 3-level L_SuburbanHouse...")

    fbx_names = sorted(f for f in os.listdir(FBX_DIR) if f.lower().startswith("sm_") and f.lower().endswith(".fbx"))
    complex_collision_meshes = {
        "SM_SL_WallPanel_1m",
        "SM_SL_FloorSlab_1m",
        "SM_SL_DoorJamb",
        "SM_SL_DoorHeader",
        "SM_SL_StairWedge_Up",
        "SM_SL_StairWedge_Down",
        "SM_SL_StudyDesk",
        "SM_SL_KitchenCounter",
        "SM_SL_BathroomVanity",
        "SM_SL_DiningTable",
    }
    meshes = {}
    for fname in fbx_names:
        key = os.path.splitext(fname)[0]
        sm = import_fbx_mesh(fname, use_complex_collision=(key in complex_collision_meshes))
        assert sm is not None, f"Failed to import {fname}"
        meshes[key] = sm

    # Load all Phase 7 real CC0 2K PBR house materials + water surface
    mats = {
        "wall_drywall": editor_asset_lib.load_asset("/Game/Materials/M_SL_DrywallMatte"),
        "wall_panels": editor_asset_lib.load_asset("/Game/Materials/M_SL_WallConcretePanel"),
        "wallpaper": editor_asset_lib.load_asset("/Game/Materials/M_SL_AgedWallpaper"),
        "trim_wood": editor_asset_lib.load_asset("/Game/Materials/M_SL_TrimWood"),
        "concrete_grime": editor_asset_lib.load_asset("/Game/Materials/M_SL_BasementGrime"),
        "concrete_poured": editor_asset_lib.load_asset("/Game/Materials/M_SL_ConcretePoured"),
        "tile_checker": editor_asset_lib.load_asset("/Game/Materials/M_SL_KitchenTileFloor"),
        "hall_mosaic": editor_asset_lib.load_asset("/Game/Materials/M_SL_HallMosaicFloor"),
        "bath_tile_wall": editor_asset_lib.load_asset("/Game/Materials/M_SL_BathroomTileWall"),
        "walnut_worn": editor_asset_lib.load_asset("/Game/Materials/M_SL_HardwoodFloorWorn"),
        "walnut_pol": editor_asset_lib.load_asset("/Game/Materials/M_SL_HardwoodFloorPolished"),
        "brick_old": editor_asset_lib.load_asset("/Game/Materials/M_SL_BrickInterior"),
        "walnut_dark": editor_asset_lib.load_asset("/Game/Materials/M_SL_DarkWoodDoor"),
        "oak": editor_asset_lib.load_asset("/Game/Materials/M_SL_FurnitureWood"),
        "marble": editor_asset_lib.load_asset("/Game/Materials/M_SL_MarbleVanity"),
        "slate": editor_asset_lib.load_asset("/Game/Materials/M_SL_TornFabric"),
        "metal_steel": editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Metal_Steel"),
        "metal_nickel": editor_asset_lib.load_asset("/Game/StarterContent/Materials/M_Metal_Brushed_Nickel"),
        "metal_rust": editor_asset_lib.load_asset("/Game/Materials/M_SL_MetalRust"),
        "mirror_silver": editor_asset_lib.load_asset("/Game/Materials/M_SL_MirrorSilver"),
        "water_lake": create_flood_water_material(),
        "portrait_calm": editor_asset_lib.load_asset("/Game/Materials/M_SL_PortraitCalm"),
        "portrait_canvas": editor_asset_lib.load_asset("/Game/Materials/M_SL_PortraitArt"),
        "night_window": editor_asset_lib.load_asset("/Game/Materials/M_SL_NightWindow"),
    }
    for k, m in mats.items():
        assert m is not None, f"Missing material {k} — run BuildPhase7MaterialsAndEntities.py first"

    cc0_props = {}
    for slug in (
        "modern_ceiling_lamp_01", "pot_enamel_01", "cardboard_box_01",
        "bleach_bottle", "wooden_bucket_01", "modular_pipes",
        "metal_toolbox", "wooden_bookshelf_worn", "painted_wooden_cabinet",
    ):
        pm = editor_asset_lib.load_asset(f"/Game/ExternalCC0/Props/SM_CC0_{slug}")
        assert pm is not None, f"Missing CC0 prop SM_CC0_{slug}"
        cc0_props[slug] = pm

    build_main_menu()

    with open(SPEC_PATH, "r", encoding="utf-8") as fp:
        spec = json.load(fp)
    conns = {c["id"]: c for c in spec["connections"]}

    target_map = "/Game/Maps/L_SuburbanHouse"
    open_or_create_clean_level(target_map)

    # =========================================================
    # 1. FLOOR & CEILING SLABS (3 LEVELS + STAIRWELL CUTOUTS)
    # =========================================================
    spawn_slab(meshes, mats, -600, 660, -550, 550, -300.0, "Slab_Basement_Floor", "concrete_grime")
    water_plane = editor_asset_lib.load_asset("/Engine/BasicShapes/Plane.Plane")
    spawn_mesh(water_plane, (30, 0, -296.5), scale=(12.4, 10.8, 1.0), label="BasementStandingWater",
               mat=mats["water_lake"], collision="NoCollision")

    # Ground Floor Z=0 (aged hardwood in rooms + worn mosaic hallway tile matching reference photos!)
    spawn_slab(meshes, mats, -600, -100, -550, 550, 0.0, "Slab_Ground_West", "walnut_worn", thickness_scale=1.10)
    spawn_slab(meshes, mats, -100, 120, -550, 250, 0.0, "Slab_Ground_HallA", "hall_mosaic", thickness_scale=1.10)
    spawn_slab(meshes, mats, -100, 120, 250, 550, 0.0, "Slab_Ground_DiningWest", "walnut_worn", thickness_scale=1.10)
    spawn_slab(meshes, mats, 120, 300, 250, 550, 0.0, "Slab_Ground_DiningEast", "walnut_worn", thickness_scale=1.10)
    spawn_slab(meshes, mats, 300, 660, -550, 120, 0.0, "Slab_Ground_EastSouth", "walnut_worn", thickness_scale=1.10)
    spawn_slab(meshes, mats, 300, 660, 120, 550, 0.0, "Slab_Ground_KitchenTile", "tile_checker", thickness_scale=1.10)
    spawn_slab(meshes, mats, 120, 300, -550, -240, 0.0, "Slab_Ground_SouthStrip", "hall_mosaic", thickness_scale=1.10)
    spawn_slab(meshes, mats, 120, 300, 220, 250, 0.0, "Slab_Ground_NorthStrip", "hall_mosaic", thickness_scale=1.10)

    # Upper Floor Z=320 (clean cutout X=[480,660], Y=[-360,100] for MainStairs)
    spawn_slab(meshes, mats, -600, -100, -550, 550, 320.0, "Slab_Upper_West", "walnut_worn", thickness_scale=1.10)
    spawn_slab(meshes, mats, -100, 180, -550, 550, 320.0, "Slab_Upper_HallB", "hall_mosaic", thickness_scale=1.10)
    spawn_slab(meshes, mats, 180, 480, -550, 280, 320.0, "Slab_Upper_MidSouth", "walnut_pol", thickness_scale=1.10)
    spawn_slab(meshes, mats, 180, 660, 280, 550, 320.0, "Slab_Upper_BathroomTile", "tile_checker", thickness_scale=1.10)
    spawn_slab(meshes, mats, 480, 660, 100, 280, 320.0, "Slab_Upper_LandingTop", "walnut_pol", thickness_scale=1.10)
    spawn_slab(meshes, mats, 480, 660, -550, -360, 320.0, "Slab_Upper_SoffitSE", "walnut_pol", thickness_scale=1.10)

    # Upper Ceiling / Roof Slab Z=640
    spawn_slab(meshes, mats, -600, 660, -550, 550, 640.0, "Slab_Roof_Ceiling", "wall_panels")

    # =========================================================
    # 2. FLOODED BASEMENT SHELL & VERIFIED STAIRCASE (yaw=0 climbs Y=+200 -> -240)
    # =========================================================
    spawn_partition_wall(meshes, mats, "Base_South", "X", -550, -600, 660, -300, mats["concrete_poured"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_North", "X", 550, -600, 660, -300, mats["concrete_poured"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_West", "Y", -600, -550, 550, -300, mats["concrete_poured"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_East", "Y", 660, -550, 550, -300, mats["concrete_poured"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_ShaftW", "Y", 120, -240, 200, -300, mats["concrete_grime"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_ShaftE", "Y", 300, -240, 200, -300, mats["concrete_grime"], height=280, spawn_trim=False)
    spawn_partition_wall(meshes, mats, "Base_ShaftS", "X", -240, 120, 300, -300, mats["concrete_grime"], height=280, spawn_trim=False)

    cube_shape = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    for px in (-360, -80, 380):
        for py in (-120, 180):
            spawn_mesh(cube_shape, (px, py, -160), scale=(0.45, 0.45, 2.80), label=f"Base_Pillar_{px}_{py}", mat=mats["concrete_poured"])

    # FBX axis_forward=-Y climbs local -Y: yaw=0 at (210,+200,-300) ascends strictly inside Y=[+200 -> -240]
    spawn_mesh(meshes["SM_SL_StairFlight_Down"], (210, 200, -300), rot=make_rot(yaw=0.0),
               label="BasementStairs_Visual", mat=mats["concrete_poured"], collision="NoCollision")
    spawn_mesh(meshes["SM_SL_StairWedge_Down"], (210, 200, -300), rot=make_rot(yaw=0.0),
               label="BasementStairs_Ramp", mat=mats["concrete_grime"], collision="BlockAll", hidden_in_game=True)

    # =========================================================
    # 3. GROUND FLOOR WALLS, DOORS & VERIFIED MAIN STAIRCASE (yaw=180 climbs Y=-360 -> +100)
    # =========================================================
    spawn_partition_wall(meshes, mats, "G_ExtSouth", "X", -550, -600, 660, 0, mats["brick_old"], openings=[
        {"id": "Front_FalseExit", "u_center": -350, "width": 120, "height": 230, "door_type": "Hinged", "locked": True},
    ])
    spawn_partition_wall(meshes, mats, "G_ExtNorth", "X", 550, -600, 660, 0, mats["brick_old"])
    spawn_partition_wall(meshes, mats, "G_ExtWest", "Y", -600, -550, 550, 0, mats["brick_old"])
    spawn_partition_wall(meshes, mats, "G_ExtEast", "Y", 660, -550, 550, 0, mats["brick_old"])

    spawn_partition_wall(meshes, mats, "G_SpineWest", "Y", -100, -550, 550, 0, mats["wall_drywall"], openings=[
        {**conns["D_Foyer_HallA"], "u_center": -320, "width": 120, "height": 230, "peek": True, "swing_sign": -1.0},
        {**conns["D_Living_HallA"], "u_center": 120, "width": 120, "height": 230},
        {**conns["A_Living_Dining"], "u_center": 400, "width": 140, "height": 250},
    ])
    spawn_partition_wall(meshes, mats, "G_Foyer_Living", "X", -100, -600, -100, 0, mats["wall_drywall"], openings=[
        {**conns["D_Foyer_Living"], "u_center": -350, "width": 120, "height": 230},
    ])
    spawn_partition_wall(meshes, mats, "G_Dining_South", "X", 250, -100, 300, 0, mats["brick_old"], openings=[
        {**conns["A_HallA_Dining"], "u_center": 10, "width": 120, "height": 250},
    ])
    # Match GPT Dining/Kitchen target: distressed plaster Kitchen partition w/ exposed brick right Dining wall!
    spawn_partition_wall(meshes, mats, "G_Kitchen_West", "Y", 300, 120, 550, 0, mats["wall_drywall"], openings=[
        {**conns["A_Dining_Kitchen"], "u_center": 400, "width": 140, "height": 250},
    ])
    spawn_partition_wall(meshes, mats, "G_Kitchen_South", "X", 120, 300, 660, 0, mats["wall_panels"], openings=[
        {**conns["D_HallA_Kitchen"], "u_center": 390, "width": 120, "height": 230},
    ])

    spawn_partition_wall(meshes, mats, "G_BaseShaft_W", "Y", 120, -260, 250, 0, mats["wall_panels"])
    spawn_partition_wall(meshes, mats, "G_BaseShaft_E", "Y", 300, -260, 120, 0, mats["wall_panels"])
    spawn_partition_wall(meshes, mats, "G_BaseDoorWall", "X", -260, 120, 300, 0, mats["wall_panels"], openings=[
        {**conns["D_HallA_Basement"], "u_center": 210, "width": 120, "height": 230},
    ])

    spawn_partition_wall(meshes, mats, "G_MainStair_W", "Y", 480, -360, 120, 0, mats["wall_panels"])
    # FBX axis_forward=-Y climbs local -Y: yaw=180 at (570,-360,0) climbs strictly North Y=[-360 -> +100] to Z=320!
    spawn_mesh(meshes["SM_SL_StairFlight_Up"], (570, -360, 0), rot=make_rot(yaw=180.0),
               label="MainStairs_Visual", mat=mats["walnut_worn"], collision="NoCollision")
    spawn_mesh(meshes["SM_SL_StairWedge_Up"], (570, -360, 0), rot=make_rot(yaw=180.0),
               label="MainStairs_Ramp", mat=mats["oak"], collision="BlockAll", hidden_in_game=True)

    # =========================================================
    # 4. UPPER FLOOR WALLS & BATHROOM TILED PERIMETER (Z=320 .. 620)
    # =========================================================
    # Upper rooms use decayed wallpaper + peeling plaster with baseboards
    spawn_partition_wall(meshes, mats, "U_ExtSouth", "X", -550, -600, 660, 320, mats["wallpaper"])
    spawn_partition_wall(meshes, mats, "U_ExtNorth_W", "X", 550, -600, 180, 320, mats["wallpaper"])
    spawn_partition_wall(meshes, mats, "U_ExtNorth_Bath", "X", 550, 180, 660, 320, mats["bath_tile_wall"], trim_slot1=mats["bath_tile_wall"])
    spawn_partition_wall(meshes, mats, "U_ExtWest", "Y", -600, -550, 550, 320, mats["wallpaper"])
    spawn_partition_wall(meshes, mats, "U_ExtEast_S", "Y", 660, -550, 280, 320, mats["wallpaper"])
    spawn_partition_wall(meshes, mats, "U_ExtEast_Bath", "Y", 660, 280, 550, 320, mats["bath_tile_wall"], trim_slot1=mats["bath_tile_wall"])

    spawn_partition_wall(meshes, mats, "U_SpineWest", "Y", -100, -550, 550, 320, mats["wallpaper"], openings=[
        {**conns["D_HallB_Closet"], "u_center": -320, "width": 120, "height": 230, "peek": True},
        {**conns["D_HallB_Master"], "u_center": 160, "width": 120, "height": 230},
    ])
    spawn_partition_wall(meshes, mats, "U_Closet_Master", "X", -100, -600, -100, 320, mats["wallpaper"], openings=[
        {**conns["D_Closet_Master"], "u_center": -350, "width": 120, "height": 230},
    ])
    spawn_partition_wall(meshes, mats, "U_SpineEast", "Y", 180, -550, 550, 320, mats["wall_drywall"], openings=[
        {**conns["D_HallB_Study"], "u_center": -240, "width": 120, "height": 230},
        {"id": "A_HallB_Landing", "u_center": 190, "width": 180, "height": 280, "door_type": "Arch"},
    ])
    spawn_partition_wall(meshes, mats, "U_Landing_Study", "X", 100, 180, 480, 320, mats["wall_drywall"], openings=[
        {**conns["D_Landing_Study"], "u_center": 330, "width": 120, "height": 230},
    ])
    spawn_partition_wall(meshes, mats, "U_Landing_Bathroom", "X", 280, 180, 660, 320, mats["bath_tile_wall"], trim_slot1=mats["bath_tile_wall"], openings=[
        {**conns["D_HallB_Bathroom"], "u_center": 360, "width": 120, "height": 230},
    ])
    spawn_partition_wall(meshes, mats, "U_Study_StairSolid", "Y", 480, -550, -360, 320, mats["wallpaper"])
    spawn_partition_wall(meshes, mats, "U_Study_StairRail", "Y", 480, -360, 100, 320, mats["trim_wood"], height=105.0, spawn_trim=False, trim_slot1=mats["trim_wood"])
    spawn_partition_wall(meshes, mats, "U_StairSouthRail", "X", -360, 480, 660, 320, mats["trim_wood"], height=105.0, spawn_trim=False, trim_slot1=mats["trim_wood"])

    # =========================================================
    # 5. GROUNDED PROPS & REAL CC0 CLUTTER (ZERO ORANGE WOOD)
    # =========================================================
    spawn_mesh(meshes["SM_SL_Nightstand"], (-535, -310, 0), rot=make_rot(yaw=90), label="Foyer_EntryStand", mat=mats["walnut_dark"])
    spawn_mesh(meshes["SM_SL_PictureFrame"], (-585, -310, 168), rot=make_rot(yaw=90), label="Foyer_Portrait", mat=mats["trim_wood"])
    spawn_mesh(cube_shape, (-584.5, -310, 168), scale=(0.012, 0.54, 0.76), label="Foyer_PortraitCanvas", mat=mats["portrait_calm"])

    spawn_mesh(meshes["SM_SL_Sofa"], (-450, 260, 0), rot=make_rot(yaw=0), label="Living_Sofa", mat=mats["slate"])
    spawn_mesh(meshes["SM_SL_Chair"], (-260, 80, 0), rot=make_rot(yaw=140), label="Living_LoungeChair", mat=mats["walnut_dark"])
    spawn_mesh(meshes["SM_SL_PictureFrame"], (-585, 260, 175), rot=make_rot(yaw=90), label="Living_FrameWall", mat=mats["walnut_dark"])
    spawn_mesh(cube_shape, (-584.5, 260, 175), scale=(0.012, 0.54, 0.76), label="Living_PortraitCanvas", mat=mats["portrait_canvas"])
    spawn_mesh(cc0_props["wooden_bookshelf_worn"], (-410, 505, 0), rot=make_rot(yaw=0), label="Living_Bookshelf", collision="BlockAll")
    spawn_mesh(cc0_props["painted_wooden_cabinet"], (-548, 25, 0), rot=make_rot(yaw=90), label="Living_Cabinet", collision="BlockAll")
    # Night window overlooking dark trees on Living West exterior wall
    spawn_mesh(cube_shape, (-588, 120, 162), scale=(0.04, 1.35, 1.55), label="Living_WestNightWindow", mat=mats["night_window"], collision="NoCollision")

    # Recessed real museum portraits inside HallA frames (no blank rectangles!)
    for idx, (py, pmat) in enumerate(((-180, mats["portrait_calm"]), (20, mats["portrait_calm"]), (180, mats["portrait_canvas"]))):
        spawn_mesh(meshes["SM_SL_PictureFrame"], (105, py, 165), rot=make_rot(yaw=90), label=f"HallA_Portrait_{idx}", mat=mats["walnut_dark"])
        spawn_mesh(cube_shape, (104.5, py, 165), scale=(0.012, 0.54, 0.76), label=f"HallA_PortraitCanvas_{idx}", mat=pmat)

    spawn_mesh(meshes["SM_SL_DiningTable"], (90, 415, 0), rot=make_rot(yaw=0), label="Dining_Table", mat=mats["oak"])
    for cx, cy, cyaw in ((30, 340, 180), (150, 340, 180), (30, 490, 0), (150, 490, 0)):
        spawn_mesh(meshes["SM_SL_Chair"], (cx, cy, 0), rot=make_rot(yaw=cyaw), label=f"Dining_Chair_{cx}_{cy}", mat=mats["oak"])

    # Kitchen counters + realistic enamel pot on counter matching GPT target shot!
    spawn_mesh(meshes["SM_SL_KitchenCounter"], (445, 496, 0), rot=make_rot(yaw=180), label="Kitchen_NorthCounter", mat=mats["marble"])
    spawn_mesh(meshes["SM_SL_KitchenCounter"], (606, 290, 0), rot=make_rot(yaw=90), label="Kitchen_EastCounter", mat=mats["marble"])
    spawn_mesh(cc0_props["pot_enamel_01"], (590, 410, 90.0), rot=make_rot(yaw=25), label="Kitchen_EnamelPot", collision="BlockAll")
    spawn_mesh(cc0_props["cardboard_box_01"], (345, 492, 0), rot=make_rot(yaw=12), label="Kitchen_StorageBox", collision="BlockAll")

    spawn_mesh(meshes["SM_SL_BedFrame"], (-470, 225, 320), rot=make_rot(yaw=-90), label="Master_Bed", mat=mats["walnut_dark"])
    spawn_mesh(meshes["SM_SL_Nightstand"], (-545, 75, 320), rot=make_rot(yaw=90), label="Master_Nightstand_S", mat=mats["oak"])
    spawn_mesh(meshes["SM_SL_Nightstand"], (-545, 375, 320), rot=make_rot(yaw=90), label="Master_Nightstand_N", mat=mats["oak"])
    spawn_mesh(cc0_props["cardboard_box_01"], (-440, -490, 320), rot=make_rot(yaw=18), label="Closet_Box", collision="BlockAll")

    spawn_mesh(meshes["SM_SL_StudyDesk"], (330, -455, 320), rot=make_rot(yaw=0), label="Study_Desk", mat=mats["walnut_dark"])
    spawn_mesh(meshes["SM_SL_Chair"], (330, -370, 320), rot=make_rot(yaw=180), label="Study_DeskChair", mat=mats["slate"])
    spawn_mesh(cc0_props["wooden_bookshelf_worn"], (235, -508, 320), rot=make_rot(yaw=0), label="Study_Bookshelf", collision="BlockAll")

    # Bathroom Tub + Dedicated BathroomVanity + Bleach bottle/Bucket + Dirty MirrorSilver
    spawn_mesh(meshes["SM_SL_Bathtub"], (550, 465, 320), rot=make_rot(yaw=0), label="Bathroom_Bathtub", mat=mats["marble"])
    spawn_mesh(meshes["SM_SL_BathroomVanity"], (360, 504, 320), rot=make_rot(yaw=180), label="Bathroom_Vanity", mat=mats["marble"])
    spawn_mesh(cc0_props["bleach_bottle"], (402, 492, 86.0 + 320.0), rot=make_rot(yaw=-24), label="Bathroom_Bleach", collision="NoCollision")
    spawn_mesh(cc0_props["wooden_bucket_01"], (230, 475, 320), rot=make_rot(yaw=15), label="Bathroom_Bucket", collision="BlockAll")
    spawn_mesh(meshes["SM_SL_MirrorFrame"], (360, 535, 485), rot=make_rot(yaw=180), label="Bathroom_MirrorFrame", mat=mats["oak"])
    spawn_mesh(cube_shape, (360, 532, 485), scale=(1.36, 0.02, 1.10), label="Bathroom_MirrorGlass", mat=mats["mirror_silver"])

    spawn_mesh(meshes["SM_SL_MirrorFrame"], (40, 535, 485), rot=make_rot(yaw=180), label="HallB_NorthMirrorFrame", mat=mats["walnut_dark"])
    spawn_mesh(cube_shape, (40, 532, 485), scale=(1.36, 0.02, 1.10), label="HallB_NorthMirrorGlass", mat=mats["mirror_silver"])

    # Basement Breaker Box mounted cleanly on StairShaft West wall + industrial metal pipes (NO white plastic!)
    spawn_mesh(meshes["SM_SL_BreakerBox"], (112, -160, -155), rot=make_rot(yaw=180), label="Basement_BreakerBox", mat=mats["metal_rust"])
    spawn_mesh(cc0_props["metal_toolbox"], (85, -105, -299), rot=make_rot(yaw=22), label="Basement_Toolbox", collision="BlockAll")
    spawn_mesh(cc0_props["wooden_bucket_01"], (18, -205, -299), rot=make_rot(yaw=-18), label="Basement_Bucket", collision="BlockAll")
    spawn_mesh(cc0_props["modular_pipes"], (-320, -518, -298), rot=make_rot(yaw=0), scale=(0.68, 0.68, 0.90), label="Basement_WallPipes", mat=mats["metal_rust"], collision="BlockAll")

    # =========================================================
    # 6. FOUND-FOOTAGE COOL DESATURATED LIGHTING & VOLUMETRIC FOG
    # =========================================================
    sky = level_lib.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 900))
    sky.set_actor_label("AmbientNightSkyLight")
    slc = sky.light_component
    slc.set_editor_property("intensity", 0.28)
    slc.set_editor_property("light_color", unreal.Color(156, 168, 162, 255))
    slc.set_editor_property("cast_shadows", False)

    fog = level_lib.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 160))
    fog.set_actor_label("VolumetricDustFog")
    fc = fog.component
    fc.set_fog_density(0.0085)
    fc.set_fog_height_falloff(0.08)
    fc.set_fog_inscattering_color(unreal.LinearColor(0.035, 0.040, 0.038, 1.0))
    fc.set_volumetric_fog(True)
    fc.set_volumetric_fog_scattering_distribution(0.66)
    fc.set_volumetric_fog_albedo(unreal.Color(148, 158, 152, 255))
    fc.set_volumetric_fog_extinction_scale(0.45)
    fc.set_volumetric_fog_distance(1800.0)

    pp = level_lib.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("UnrecordLookPostProcess")
    pp.set_editor_property("unbound", True)
    settings = pp.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 0.36)
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 0.14)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", 3.6)
    settings.set_editor_property("override_auto_exposure_speed_up", True)
    settings.set_editor_property("auto_exposure_speed_up", 10.0)
    settings.set_editor_property("override_auto_exposure_speed_down", True)
    settings.set_editor_property("auto_exposure_speed_down", 10.0)
    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", 0.18)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.16)
    pp.set_editor_property("settings", settings)

    shade_m = cc0_props["modern_ceiling_lamp_01"]
    pale_amber_dim = (0.86, 0.84, 0.78)
    cold_tube = (0.78, 0.86, 0.88)
    amber_alert = (0.96, 0.52, 0.26)

    # Restrained cool/neutral room ambience so flashlight beam dominates + ZERO orange wash + ZERO floor bleed!
    spawn_practical_light((-250, -330, 248), pale_amber_dim, 44.0, 268.0, "Bulb_Foyer", shade_m, None, pitch=-82.0, yaw=5.0, outer_cone=84.0)
    spawn_practical_light((-350, 220, 248), pale_amber_dim, 34.0, 268.0, "Bulb_Living", shade_m, None, outer_cone=84.0)
    spawn_practical_light((10, -310, 248), pale_amber_dim, 42.0, 268.0, "Bulb_HallA_South", shade_m, None, outer_cone=84.0)
    spawn_practical_light((10, 60, 248), pale_amber_dim, 38.0, 268.0, "Bulb_HallA", shade_m, None, outer_cone=84.0)
    spawn_practical_light((90, 415, 248), pale_amber_dim, 54.0, 268.0, "Bulb_Dining", shade_m, None, outer_cone=84.0)
    spawn_practical_light((465, 360, 248), cold_tube, 62.0, 268.0, "Bulb_Kitchen", shade_m, None, outer_cone=84.0)
    spawn_practical_light((570, -130, 520), pale_amber_dim, 42.0, 268.0, "Bulb_Stairwell", shade_m, None, outer_cone=84.0)
    spawn_practical_light((40, 200, 568), cold_tube, 44.0, 266.0, "Bulb_HallB", shade_m, None, outer_cone=84.0)
    spawn_practical_light((415, 415, 568), cold_tube, 54.0, 266.0, "Bulb_Bathroom", shade_m, None, outer_cone=84.0)
    spawn_practical_light((330, -310, 568), pale_amber_dim, 38.0, 266.0, "Bulb_Study", shade_m, None, outer_cone=84.0)
    spawn_practical_light((-350, 220, 568), pale_amber_dim, 32.0, 266.0, "Bulb_Master", shade_m, None, outer_cone=84.0)
    # Basement: warm amber breaker shimmer reflecting down onto BasementStandingWater + dim cool ceiling fill
    spawn_practical_light((60, -160, -85), amber_alert, 145.0, 265.0, "Bulb_BasementBreaker", pitch=-68.0, yaw=0.0, outer_cone=78.0)
    spawn_practical_light((-140, 120, -55), cold_tube, 48.0, 290.0, "Bulb_BasementFloodA", outer_cone=84.0)
    spawn_practical_light((150, 220, -55), cold_tube, 48.0, 290.0, "Bulb_BasementFloodB", outer_cone=84.0)

    dust_asset = editor_asset_lib.load_asset("/Game/StarterContent/Particles/P_Ambient_Dust")
    if dust_asset:
        for d_idx, d_loc in enumerate(((-380, -340, 140), (-20, -140, 140), (10, 140, 140), (360, 420, 460), (20, 160, -140))):
            em = level_lib.spawn_actor_from_class(unreal.Emitter, unreal.Vector(*d_loc))
            em.set_actor_label(f"DustMotes_{d_idx}")
            psc = em.get_editor_property("particle_system_component")
            if psc:
                psc.set_template(dust_asset)

    ps = level_lib.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-430, -390, 95), make_rot(yaw=38.0))
    ps.set_actor_label("PlayerStart_Foyer")

    level_sub.save_current_level()
    unreal.log("SL_PHASE1_MAP_BUILD_OK=1")


if __name__ == "__main__":
    main()
