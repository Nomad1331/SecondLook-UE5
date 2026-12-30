"""
Second Look — Phase 7 (Bricks 7.2, 7.4, 7.5) Master Importer & Photoreal Material Suite
=======================================================================================
1. Imports 21 Poly Haven 2K CC0 PBR maps, 3 AmbientCG 2K tile sets, and custom museum-grade
   portrait/window/mirror grime art into /Game/ExternalCC0/.
2. Imports 12 CC0 photo-scanned 3D props into /Game/ExternalCC0/Props/.
3. Imports custom Blender 5.3.1 rigged entity SKM_SL_HollowGuest + Anim_HG_{Idle,Stalk,DoorPeek}
   into /Game/Characters/HollowGuest/ and binds 4 matte CC0 materials (zero SKM_Manny_Simple).
4. Builds world-space triplanar + height-damp PBR house shaders (/Game/Materials/M_SL_*)
   and the always-on CMOS Found-Footage Post-Process shader M_SL_BodycamLens.

Run via:
UnrealEditor-Cmd.exe SecondLook.uproject -ExecutePythonScript=Scripts/BuildPhase7MaterialsAndEntities.py -NullRHI -nop4 -nosplash -unattended
"""
import json
import os
import unreal

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC0_ROOT = os.path.join(PROJECT_ROOT, "RawAssets", "Downloads", "CC0")
TEX_ROOT = os.path.join(CC0_ROOT, "Textures")
MOD_ROOT = os.path.join(CC0_ROOT, "Models")
ART_ROOT = os.path.join(CC0_ROOT, "CustomArt")
FBX_ROOT = os.path.join(PROJECT_ROOT, "RawAssets", "FBX")

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
mat_lib = unreal.MaterialEditingLibrary
sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def import_texture_file(src_path, dest_folder, asset_name, kind="color"):
    target = f"{dest_folder}/{asset_name}"
    if editor_asset_lib.does_asset_exist(target):
        tex = editor_asset_lib.load_asset(target)
    else:
        task = unreal.AssetImportTask()
        task.filename = src_path
        task.destination_path = dest_folder
        task.destination_name = asset_name
        task.automated = True
        task.replace_existing = True
        task.save = False
        asset_tools.import_asset_tasks([task])
        tex = editor_asset_lib.load_asset(target)

    assert tex is not None, f"Failed importing texture {src_path} -> {target}"
    want_srgb = kind == "color"
    want_comp = (
        unreal.TextureCompressionSettings.TC_NORMALMAP if kind == "normal"
        else unreal.TextureCompressionSettings.TC_MASKS if kind == "mask"
        else unreal.TextureCompressionSettings.TC_GRAYSCALE if kind == "gray"
        else unreal.TextureCompressionSettings.TC_DEFAULT
    )
    if bool(tex.get_editor_property("srgb")) != want_srgb or tex.get_editor_property("compression_settings") != want_comp:
        tex.set_editor_property("compression_settings", want_comp)
        tex.set_editor_property("srgb", want_srgb)
        editor_asset_lib.save_asset(target)
    return tex


def apply_matching_sampler_type(samp, tex, kind="color"):
    if kind == "normal":
        samp.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        return
    if kind == "mask":
        samp.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
        return
    is_srgb = bool(tex.get_editor_property("srgb"))
    comp = tex.get_editor_property("compression_settings")
    if comp == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        samp.sampler_type = (
            unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE
            if is_srgb
            else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
        )
    else:
        samp.sampler_type = (
            unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
            if is_srgb
            else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        )


def find_existing_file(directory, prefixes, exts=(".png", ".jpg", ".jpeg")):
    if not os.path.isdir(directory):
        return None
    for fname in sorted(os.listdir(directory)):
        low = fname.lower()
        if low.endswith(exts) and any(p.lower() in low for p in prefixes):
            return os.path.join(directory, fname)
    return None


def import_all_textures():
    imported = {"ph": {}, "acg": {}, "art": {}}
    manifest_path = os.path.join(CC0_ROOT, "manifest.json")
    with open(manifest_path, "r", encoding="utf-8") as fp:
        manifest = json.load(fp)

    for slug, maps in manifest.get("textures", {}).items():
        dest = f"/Game/ExternalCC0/Textures/{slug}"
        imported["ph"][slug] = {}
        for map_key, kind in (("diff", "color"), ("nor_dx", "normal"), ("arm", "mask")):
            src = maps[map_key]["path"]
            t_name = f"T_{slug}_{map_key}"
            imported["ph"][slug][map_key] = import_texture_file(src, dest, t_name, kind=kind)

    for aid in ("Tiles139", "Tiles140", "Tiles141"):
        tdir = os.path.join(TEX_ROOT, aid)
        dest = f"/Game/ExternalCC0/Textures/{aid}"
        c_p = find_existing_file(tdir, ["_color."])
        n_p = find_existing_file(tdir, ["_normaldx."])
        r_p = find_existing_file(tdir, ["_roughness."])
        assert c_p and n_p and r_p, f"Missing AmbientCG maps in {tdir}"
        imported["acg"][aid] = {
            "diff": import_texture_file(c_p, dest, f"T_{aid}_diff", kind="color"),
            "nor_dx": import_texture_file(n_p, dest, f"T_{aid}_nor_dx", kind="normal"),
            "rough": import_texture_file(r_p, dest, f"T_{aid}_rough", kind="gray"),
        }

    art_specs = [
        ("portrait_calm_diff.png", "T_SL_PortraitCalm", "color"),
        ("portrait_defaced_diff.png", "T_SL_PortraitDefaced", "color"),
        ("portrait_landscape_diff.png", "T_SL_PortraitLandscape", "color"),
        ("window_night_diff.png", "T_SL_WindowNight", "color"),
        ("mirror_grime_rough.png", "T_SL_MirrorGrimeRough", "gray"),
    ]
    dest_art = "/Game/ExternalCC0/CustomArt"
    for fname, tname, kind in art_specs:
        src = os.path.join(ART_ROOT, fname)
        assert os.path.exists(src), f"Missing custom art {src}"
        imported["art"][tname] = import_texture_file(src, dest_art, tname, kind=kind)

    unreal.log(f"SL_P7_TEX_IMPORTED: ph={len(imported['ph'])} acg={len(imported['acg'])} art={len(imported['art'])}")
    return imported


def build_triplanar_uv_nodes(mat, tile_cm):
    wp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, -100)
    scale_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -1400, 40)
    scale_c.set_editor_property("r", 1.0 / max(10.0, tile_cm))
    wp_scaled = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1220, -60)
    mat_lib.connect_material_expressions(wp, "", wp_scaled, "A")
    mat_lib.connect_material_expressions(scale_c, "", wp_scaled, "B")

    n_ws = mat_lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 220)
    n_abs = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAbs, -1220, 220)
    mat_lib.connect_material_expressions(n_ws, "", n_abs, "Input")

    def mask_node(r, g, b, x, y, src):
        m = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        m.set_editor_property("r", r)
        m.set_editor_property("g", g)
        m.set_editor_property("b", b)
        m.set_editor_property("a", False)
        mat_lib.connect_material_expressions(src, "", m, "Input")
        return m

    uv_xy = mask_node(True, True, False, -1020, -140, wp_scaled)
    uv_xz = mask_node(True, False, True, -1020, -40, wp_scaled)
    uv_yz = mask_node(False, True, True, -1020, 60, wp_scaled)
    w_z = mask_node(False, False, True, -1020, 170, n_abs)
    w_y = mask_node(False, True, False, -1020, 250, n_abs)
    w_x = mask_node(True, False, False, -1020, 330, n_abs)

    def mul_pair(a, b, x, y):
        node = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, x, y)
        mat_lib.connect_material_expressions(a, "", node, "A")
        mat_lib.connect_material_expressions(b, "", node, "B")
        return node

    t1 = mul_pair(uv_xy, w_z, -820, -80)
    t2 = mul_pair(uv_xz, w_y, -820, 40)
    t3 = mul_pair(uv_yz, w_x, -820, 160)
    add1 = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -660, -20)
    mat_lib.connect_material_expressions(t1, "", add1, "A")
    mat_lib.connect_material_expressions(t2, "", add1, "B")
    uv_out = mat_lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -520, 40)
    mat_lib.connect_material_expressions(add1, "", uv_out, "A")
    mat_lib.connect_material_expressions(t3, "", uv_out, "B")
    return uv_out


def create_pbr_material(name, dest_folder, diff_tex, nor_tex=None, arm_tex=None, rough_tex=None,
                        triplanar=True, tile_cm=180.0, tint_rgba=(1.0, 1.0, 1.0, 1.0),
                        rough_mult=1.0, metallic_val=0.0, spec_val=0.45, used_with_skel=False,
                        floor_damp_stain=False, desaturate=0.0):
    mat_path = f"{dest_folder}/{name}"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset(name, dest_folder, unreal.Material, unreal.MaterialFactoryNew())
    if used_with_skel:
        mat.set_editor_property("used_with_skeletal_mesh", True)

    uv_node = build_triplanar_uv_nodes(mat, tile_cm) if triplanar else None

    samp_d = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -260, -220)
    samp_d.texture = diff_tex
    apply_matching_sampler_type(samp_d, diff_tex, kind="color")
    if uv_node:
        mat_lib.connect_material_expressions(uv_node, "", samp_d, "Coordinates")

    col_out = samp_d
    if desaturate > 0.01:
        des = mat_lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -140, -320)
        des.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        inp_dc = unreal.CustomInput()
        inp_dc.set_editor_property("input_name", "C")
        des.set_editor_property("inputs", [inp_dc])
        des.set_editor_property(
            "code",
            f"float g = dot(C, float3(0.299, 0.587, 0.114)); return lerp(C, float3(g, g, g), {desaturate:.3f});"
        )
        mat_lib.connect_material_expressions(col_out, "", des, "C")
        col_out = des

    if tint_rgba != (1.0, 1.0, 1.0, 1.0):
        tc = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -260, -390)
        tc.set_editor_property("constant", unreal.LinearColor(*tint_rgba))
        tmul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -20, -260)
        mat_lib.connect_material_expressions(col_out, "", tmul, "A")
        mat_lib.connect_material_expressions(tc, "", tmul, "B")
        col_out = tmul

    if floor_damp_stain:
        # Procedural floor/ceiling vertical grime gradient matching damp house plaster staining (LWC-safe WorldZ!)
        wp_damp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -360, -520)
        wp_z = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -190, -520)
        wp_z.set_editor_property("r", False)
        wp_z.set_editor_property("g", False)
        wp_z.set_editor_property("b", True)
        wp_z.set_editor_property("a", False)
        mat_lib.connect_material_expressions(wp_damp, "", wp_z, "Input")

        damp = mat_lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -20, -440)
        damp.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        inp_col = unreal.CustomInput()
        inp_col.set_editor_property("input_name", "InCol")
        inp_wz = unreal.CustomInput()
        inp_wz.set_editor_property("input_name", "WorldZ")
        damp.set_editor_property("inputs", [inp_col, inp_wz])
        damp.set_editor_property(
            "code",
            "float z = abs(fmod(WorldZ + 960.0, 320.0));\n"
            "float botDamp = smoothstep(68.0, 8.0, z);\n"
            "float topDamp = smoothstep(255.0, 305.0, z);\n"
            "float stain = max(botDamp * 0.44, topDamp * 0.28);\n"
            "return InCol * lerp(float3(1.0, 1.0, 1.0), float3(0.56, 0.60, 0.54), stain);"
        )
        mat_lib.connect_material_expressions(col_out, "", damp, "InCol")
        mat_lib.connect_material_expressions(wp_z, "", damp, "WorldZ")
        col_out = damp

    mat_lib.connect_material_property(col_out, "", unreal.MaterialProperty.MP_BASE_COLOR)

    if nor_tex:
        samp_n = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -260, 40)
        samp_n.texture = nor_tex
        apply_matching_sampler_type(samp_n, nor_tex, kind="normal")
        if uv_node:
            mat_lib.connect_material_expressions(uv_node, "", samp_n, "Coordinates")
        mat_lib.connect_material_property(samp_n, "", unreal.MaterialProperty.MP_NORMAL)

    if arm_tex:
        samp_arm = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -260, 280)
        samp_arm.texture = arm_tex
        apply_matching_sampler_type(samp_arm, arm_tex, kind="mask")
        if uv_node:
            mat_lib.connect_material_expressions(uv_node, "", samp_arm, "Coordinates")

        # R=AO, G=Roughness, B=Metallic
        mat_lib.connect_material_property(samp_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

        if abs(rough_mult - 1.0) > 0.01:
            rc = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -40, 290)
            rc.set_editor_property("r", rough_mult)
            rmul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, 90, 240)
            mat_lib.connect_material_expressions(samp_arm, "G", rmul, "A")
            mat_lib.connect_material_expressions(rc, "", rmul, "B")
            clamp_r = mat_lib.create_material_expression(mat, unreal.MaterialExpressionClamp, 220, 240)
            clamp_r.set_editor_property("min_default", 0.25)
            clamp_r.set_editor_property("max_default", 0.98)
            mat_lib.connect_material_expressions(rmul, "", clamp_r, "Input")
            mat_lib.connect_material_property(clamp_r, "", unreal.MaterialProperty.MP_ROUGHNESS)
        else:
            mat_lib.connect_material_property(samp_arm, "G", unreal.MaterialProperty.MP_ROUGHNESS)

        if metallic_val > 0.01:
            mc = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -40, 380)
            mc.set_editor_property("r", metallic_val)
            m_add = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMax, 110, 360)
            mat_lib.connect_material_expressions(samp_arm, "B", m_add, "A")
            mat_lib.connect_material_expressions(mc, "", m_add, "B")
            mat_lib.connect_material_property(m_add, "", unreal.MaterialProperty.MP_METALLIC)
        else:
            mat_lib.connect_material_property(samp_arm, "B", unreal.MaterialProperty.MP_METALLIC)
    elif rough_tex:
        samp_r = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -260, 280)
        samp_r.texture = rough_tex
        apply_matching_sampler_type(samp_r, rough_tex, kind="gray")
        if uv_node:
            mat_lib.connect_material_expressions(uv_node, "", samp_r, "Coordinates")
        rc = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -40, 290)
        rc.set_editor_property("r", rough_mult)
        rmul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, 90, 240)
        mat_lib.connect_material_expressions(samp_r, "R", rmul, "A")
        mat_lib.connect_material_expressions(rc, "", rmul, "B")
        clamp_r = mat_lib.create_material_expression(mat, unreal.MaterialExpressionClamp, 220, 240)
        clamp_r.set_editor_property("min_default", 0.25)
        clamp_r.set_editor_property("max_default", 0.98)
        mat_lib.connect_material_expressions(rmul, "", clamp_r, "Input")
        mat_lib.connect_material_property(clamp_r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        r_const = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -40, 260)
        r_const.set_editor_property("r", min(0.98, max(0.25, 0.85 * rough_mult)))
        mat_lib.connect_material_property(r_const, "", unreal.MaterialProperty.MP_ROUGHNESS)

    sp_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -40, 440)
    sp_c.set_editor_property("r", spec_val)
    mat_lib.connect_material_property(sp_c, "", unreal.MaterialProperty.MP_SPECULAR)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    return mat


def create_house_material_suite(tex):
    ph = tex["ph"]
    acg = tex["acg"]
    art = tex["art"]
    dest = "/Game/Materials"

    mats = {}
    # Walls: authentic pale damp cracked plaster (no red brick holes or pink terracotta!) + grime stain
    mats["wall_drywall"] = create_pbr_material(
        "M_SL_DrywallMatte", dest, ph["cracked_concrete_wall"]["diff"], ph["cracked_concrete_wall"]["nor_dx"], ph["cracked_concrete_wall"]["arm"],
        triplanar=True, tile_cm=220.0, tint_rgba=(0.70, 0.72, 0.66, 1.0), rough_mult=1.08, spec_val=0.25, floor_damp_stain=True, desaturate=0.35)
    mats["wall_panels"] = create_pbr_material(
        "M_SL_WallConcretePanel", dest, ph["peeling_painted_wall"]["diff"], ph["peeling_painted_wall"]["nor_dx"], ph["peeling_painted_wall"]["arm"],
        triplanar=True, tile_cm=220.0, tint_rgba=(0.64, 0.67, 0.62, 1.0), rough_mult=1.06, spec_val=0.25, floor_damp_stain=True, desaturate=0.90)
    mats["wallpaper"] = create_pbr_material(
        "M_SL_AgedWallpaper", dest, ph["decrepit_wallpaper"]["diff"], ph["decrepit_wallpaper"]["nor_dx"], ph["decrepit_wallpaper"]["arm"],
        triplanar=True, tile_cm=190.0, tint_rgba=(0.66, 0.67, 0.61, 1.0), rough_mult=1.08, spec_val=0.24, floor_damp_stain=True, desaturate=0.45)
    # Trim & Doors: chipped muted gray-sage wood + scuffed weathered dusty espresso wood (ZERO reddish oak/mahogany!)
    mats["trim_wood"] = create_pbr_material(
        "M_SL_TrimWood", dest, ph["weathered_peeling_timber"]["diff"], ph["weathered_peeling_timber"]["nor_dx"], ph["weathered_peeling_timber"]["arm"],
        triplanar=True, tile_cm=150.0, tint_rgba=(0.60, 0.63, 0.57, 1.0), rough_mult=1.14, spec_val=0.24, desaturate=0.45)
    mats["walnut_dark"] = create_pbr_material(
        "M_SL_DarkWoodDoor", dest, ph["dark_wood"]["diff"], ph["dark_wood"]["nor_dx"], ph["dark_wood"]["arm"],
        triplanar=True, tile_cm=150.0, tint_rgba=(0.44, 0.43, 0.39, 1.0), rough_mult=1.28, spec_val=0.22, desaturate=0.72)
    mats["oak"] = create_pbr_material(
        "M_SL_FurnitureWood", dest, ph["wood_cabinet_worn_long"]["diff"], ph["wood_cabinet_worn_long"]["nor_dx"], ph["wood_cabinet_worn_long"]["arm"],
        triplanar=True, tile_cm=140.0, tint_rgba=(0.45, 0.43, 0.39, 1.0), rough_mult=1.34, spec_val=0.20, desaturate=0.74)
    # Floors: dirty aged oak planks, vintage mosaic hallway tile, stained ceramic grid
    mats["walnut_worn"] = create_pbr_material(
        "M_SL_HardwoodFloorWorn", dest, ph["old_wood_floor"]["diff"], ph["old_wood_floor"]["nor_dx"], ph["old_wood_floor"]["arm"],
        triplanar=True, tile_cm=175.0, tint_rgba=(0.54, 0.50, 0.44, 1.0), rough_mult=1.15, spec_val=0.34)
    mats["walnut_pol"] = create_pbr_material(
        "M_SL_HardwoodFloorPolished", dest, ph["old_wood_floor"]["diff"], ph["old_wood_floor"]["nor_dx"], ph["old_wood_floor"]["arm"],
        triplanar=True, tile_cm=175.0, tint_rgba=(0.58, 0.54, 0.48, 1.0), rough_mult=1.05, spec_val=0.38)
    mats["hall_mosaic"] = create_pbr_material(
        "M_SL_HallMosaicFloor", dest, acg["Tiles139"]["diff"], acg["Tiles139"]["nor_dx"], rough_tex=acg["Tiles139"]["rough"],
        triplanar=True, tile_cm=130.0, tint_rgba=(0.62, 0.63, 0.58, 1.0), rough_mult=1.05, spec_val=0.40)
    mats["tile_checker"] = create_pbr_material(
        "M_SL_KitchenTileFloor", dest, ph["dirty_tiles"]["diff"], ph["dirty_tiles"]["nor_dx"], ph["dirty_tiles"]["arm"],
        triplanar=True, tile_cm=155.0, tint_rgba=(0.60, 0.62, 0.58, 1.0), rough_mult=1.05, spec_val=0.38)
    mats["bath_tile_wall"] = create_pbr_material(
        "M_SL_BathroomTileWall", dest, acg["Tiles141"]["diff"], acg["Tiles141"]["nor_dx"], rough_tex=acg["Tiles141"]["rough"],
        triplanar=True, tile_cm=130.0, tint_rgba=(0.48, 0.56, 0.62, 1.0), rough_mult=0.92, spec_val=0.52)
    # Brick & Concrete Basement
    mats["brick_old"] = create_pbr_material(
        "M_SL_BrickInterior", dest, ph["brick_wall_04"]["diff"], ph["brick_wall_04"]["nor_dx"], ph["brick_wall_04"]["arm"],
        triplanar=True, tile_cm=165.0, tint_rgba=(0.54, 0.52, 0.49, 1.0), rough_mult=1.05, spec_val=0.28)
    mats["concrete_grime"] = create_pbr_material(
        "M_SL_BasementGrime", dest, ph["concrete_floor_damaged_01"]["diff"], ph["concrete_floor_damaged_01"]["nor_dx"], ph["concrete_floor_damaged_01"]["arm"],
        triplanar=True, tile_cm=220.0, tint_rgba=(0.48, 0.50, 0.47, 1.0), rough_mult=0.95, spec_val=0.38)
    mats["concrete_poured"] = create_pbr_material(
        "M_SL_ConcretePoured", dest, ph["cracked_concrete_wall"]["diff"], ph["cracked_concrete_wall"]["nor_dx"], ph["cracked_concrete_wall"]["arm"],
        triplanar=True, tile_cm=220.0, tint_rgba=(0.52, 0.54, 0.50, 1.0), rough_mult=1.02, spec_val=0.30)
    # Hardware, Sink Marble & Portraits
    mats["marble"] = create_pbr_material(
        "M_SL_MarbleVanity", dest, ph["marble_01"]["diff"], ph["marble_01"]["nor_dx"], ph["marble_01"]["arm"],
        triplanar=True, tile_cm=130.0, tint_rgba=(0.66, 0.65, 0.61, 1.0), rough_mult=1.08, spec_val=0.45)
    mats["metal_rust"] = create_pbr_material(
        "M_SL_MetalRust", dest, ph["green_metal_rust"]["diff"], ph["green_metal_rust"]["nor_dx"], ph["green_metal_rust"]["arm"],
        triplanar=True, tile_cm=120.0, tint_rgba=(0.54, 0.54, 0.50, 1.0), rough_mult=1.05, metallic_val=0.45, spec_val=0.45)
    mats["slate"] = create_pbr_material(
        "M_SL_TornFabric", dest, ph["rough_linen"]["diff"], ph["rough_linen"]["nor_dx"], ph["rough_linen"]["arm"],
        triplanar=True, tile_cm=95.0, tint_rgba=(0.42, 0.44, 0.40, 1.0), rough_mult=1.05, spec_val=0.22)
    mats["portrait_calm"] = create_pbr_material(
        "M_SL_PortraitCalm", dest, art["T_SL_PortraitCalm"], triplanar=False, rough_mult=0.58, spec_val=0.50)
    mats["portrait_defaced"] = create_pbr_material(
        "M_SL_PortraitDefaced", dest, art["T_SL_PortraitDefaced"], triplanar=False, rough_mult=0.62, spec_val=0.48)
    mats["portrait_landscape"] = create_pbr_material(
        "M_SL_PortraitArt", dest, art["T_SL_PortraitLandscape"], triplanar=False, rough_mult=0.60, spec_val=0.48)

    # Night Window Pane (dim cool pale moonlight glow so dark corridor reads natural depth!)
    win_path = f"{dest}/M_SL_NightWindow"
    if editor_asset_lib.does_asset_exist(win_path):
        editor_asset_lib.delete_asset(win_path)
    wm = asset_tools.create_asset("M_SL_NightWindow", dest, unreal.Material, unreal.MaterialFactoryNew())
    ws = mat_lib.create_material_expression(wm, unreal.MaterialExpressionTextureSample, -340, -100)
    ws.texture = art["T_SL_WindowNight"]
    apply_matching_sampler_type(ws, art["T_SL_WindowNight"], kind="color")
    ec = mat_lib.create_material_expression(wm, unreal.MaterialExpressionConstant, -340, 120)
    ec.set_editor_property("r", 0.55)
    emul = mat_lib.create_material_expression(wm, unreal.MaterialExpressionMultiply, -120, 40)
    mat_lib.connect_material_expressions(ws, "", emul, "A")
    mat_lib.connect_material_expressions(ec, "", emul, "B")
    mat_lib.connect_material_property(ws, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(emul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(wm)
    editor_asset_lib.save_asset(win_path)
    mats["night_window"] = wm

    # Grimy tarnished bathroom MirrorSilver backing & dirty glass overlay
    mir_path = f"{dest}/M_SL_MirrorSilver"
    if editor_asset_lib.does_asset_exist(mir_path):
        editor_asset_lib.delete_asset(mir_path)
    mm = asset_tools.create_asset("M_SL_MirrorSilver", dest, unreal.Material, unreal.MaterialFactoryNew())
    mcol = mat_lib.create_material_expression(mm, unreal.MaterialExpressionConstant3Vector, -320, -140)
    mcol.set_editor_property("constant", unreal.LinearColor(0.56, 0.59, 0.58, 1.0))
    mmet = mat_lib.create_material_expression(mm, unreal.MaterialExpressionConstant, -320, -20)
    mmet.set_editor_property("r", 0.96)
    mr = mat_lib.create_material_expression(mm, unreal.MaterialExpressionTextureSample, -320, 100)
    mr.texture = art["T_SL_MirrorGrimeRough"]
    apply_matching_sampler_type(mr, art["T_SL_MirrorGrimeRough"], kind="gray")
    mat_lib.connect_material_property(mcol, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(mmet, "", unreal.MaterialProperty.MP_METALLIC)
    mat_lib.connect_material_property(mr, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.recompile_material(mm)
    editor_asset_lib.save_asset(mir_path)
    mats["mirror_silver"] = mm

    unreal.log(f"SL_P7_HOUSE_MATS_OK count={len(mats)}")
    return mats


def create_always_on_cmos_lens_material():
    mat_path = "/Game/Materials/M_SL_BodycamLens"
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    mat = asset_tools.create_asset("M_SL_BodycamLens", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    # Dummy SceneTexture ensures Unreal enables SceneTextureLookup for PPI_PostProcessInput0 cleanly on SM6/SM5
    st = mat_lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -960, -220)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    dummy_rgb = mat_lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, -220)
    dummy_rgb.set_editor_property("r", True)
    dummy_rgb.set_editor_property("g", True)
    dummy_rgb.set_editor_property("b", True)
    dummy_rgb.set_editor_property("a", False)
    mat_lib.connect_material_expressions(st, "Color", dummy_rgb, "Input")

    cam_w = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 20)
    cam_w.set_editor_property("parameter_name", "CamWeight")
    cam_w.set_editor_property("default_value", 0.28)

    tm = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTime, -700, 160)

    cmos = mat_lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -340, -60)
    cmos.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    in_base = unreal.CustomInput()
    in_base.set_editor_property("input_name", "BaseColor")
    in_w = unreal.CustomInput()
    in_w.set_editor_property("input_name", "CamWeight")
    in_t = unreal.CustomInput()
    in_t.set_editor_property("input_name", "RealTime")
    cmos.set_editor_property("inputs", [in_base, in_w, in_t])
    cmos.set_editor_property(
        "code",
        "float w = saturate(CamWeight);\n"
        "float2 uv = GetViewportUV(Parameters);\n"
        "float2 d = uv - float2(0.5, 0.5);\n"
        "float distSq = dot(d, d);\n"
        "float warp = lerp(0.025, 0.095, w);\n"
        "float2 uvG = clamp(uv - d * (distSq * warp), float2(0.002, 0.002), float2(0.998, 0.998));\n"
        "float fringe = lerp(0.0010, 0.0032, w) * (0.25 + distSq * 2.2);\n"
        "float2 uvR = clamp(uvG + d * fringe, float2(0.002, 0.002), float2(0.998, 0.998));\n"
        "float2 uvB = clamp(uvG - d * fringe, float2(0.002, 0.002), float2(0.998, 0.998));\n"
        "float r = SceneTextureLookup(ViewportUVToSceneTextureUV(uvR, 14), 14, false).r;\n"
        "float g = SceneTextureLookup(ViewportUVToSceneTextureUV(uvG, 14), 14, false).g;\n"
        "float b = SceneTextureLookup(ViewportUVToSceneTextureUV(uvB, 14), 14, false).b;\n"
        "float3 col = lerp(BaseColor, float3(r, g, b), 0.92);\n"
        "float luma = dot(col, float3(0.299, 0.587, 0.114));\n"
        "float n1 = frac(sin(dot(floor(uv * float2(960.0, 540.0)), float2(12.9898, 78.233)) + RealTime * 37.0) * 43758.5453) - 0.5;\n"
        "float n2 = frac(sin(dot(floor(uv * float2(1920.0, 1080.0)), float2(39.346, 11.135)) + RealTime * 19.0) * 24634.6345) - 0.5;\n"
        "float grain = (n1 * 0.65 + n2 * 0.35);\n"
        "float3 shadowFloor = float3(0.055, 0.060, 0.053);\n"
        "float darkMask = pow(saturate(1.0 - luma * 3.0), 1.8);\n"
        "col = max(col, shadowFloor) + darkMask * float3(0.026, 0.028, 0.024) * (0.45 + 0.85 * grain);\n"
        "col += grain * lerp(0.014, 0.026, w);\n"
        "luma = dot(col, float3(0.299, 0.587, 0.114));\n"
        "col = lerp(col, float3(luma, luma, luma), lerp(0.22, 0.34, w));\n"
        "float3 tint = lerp(float3(0.97, 0.99, 0.95), float3(0.86, 1.03, 0.93), w);\n"
        "float vig = saturate(1.0 - distSq * lerp(0.26, 0.52, w));\n"
        "return max(col * tint * vig, shadowFloor * 0.78);"
    )
    mat_lib.connect_material_expressions(dummy_rgb, "", cmos, "BaseColor")
    mat_lib.connect_material_expressions(cam_w, "", cmos, "CamWeight")
    mat_lib.connect_material_expressions(tm, "", cmos, "RealTime")

    mat_lib.connect_material_property(cmos, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_asset(mat_path)
    unreal.log("SL_P7_CMOS_LENS_OK=1")
    return mat


def import_cc0_props(manifest):
    imported_props = {}
    for slug, info in manifest.get("models", {}).items():
        fbx_src = info["fbx"]["path"]
        dest_dir = "/Game/ExternalCC0/Props"
        asset_name = f"SM_CC0_{slug}"
        target = f"{dest_dir}/{asset_name}"

        task = unreal.AssetImportTask()
        task.filename = fbx_src
        task.destination_path = dest_dir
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
        opts.static_mesh_import_data.auto_generate_collision = True
        opts.static_mesh_import_data.convert_scene_unit = True
        opts.static_mesh_import_data.build_nanite = False
        task.options = opts
        asset_tools.import_asset_tasks([task])

        sm = editor_asset_lib.load_asset(target)
        assert sm is not None, f"Failed importing CC0 prop {fbx_src}"
        ns = sm.get_editor_property("nanite_settings")
        if ns and ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            if sm_sub and hasattr(sm_sub, "set_nanite_settings"):
                sm_sub.set_nanite_settings(sm, ns, apply_changes=True)

        # Locate & import diffuse/normal/arm or fallback textures for this prop
        mdir = os.path.join(MOD_ROOT, slug)
        t_dest = f"/Game/ExternalCC0/Props/Textures/{slug}"
        diff_f = find_existing_file(mdir, ["_diff."]) or find_existing_file(os.path.join(mdir, "textures"), ["_diff"])
        nor_f = find_existing_file(mdir, ["_nor_dx."]) or find_existing_file(os.path.join(mdir, "textures"), ["_nor_gl", "_nor_dx"])
        arm_f = find_existing_file(mdir, ["_arm."])
        rough_f = None if arm_f else find_existing_file(os.path.join(mdir, "textures"), ["_rough"])

        if diff_f:
            d_tex = import_texture_file(diff_f, t_dest, f"T_{slug}_diff", kind="color")
            n_tex = import_texture_file(nor_f, t_dest, f"T_{slug}_nor", kind="normal") if nor_f else None
            a_tex = import_texture_file(arm_f, t_dest, f"T_{slug}_arm", kind="mask") if arm_f else None
            r_tex = import_texture_file(rough_f, t_dest, f"T_{slug}_rough", kind="gray") if rough_f else None
            p_mat = create_pbr_material(
                f"M_CC0_{slug}", "/Game/ExternalCC0/Props/Materials",
                d_tex, n_tex, a_tex, r_tex,
                triplanar=False, tint_rgba=(0.74, 0.75, 0.71, 1.0), rough_mult=1.08, spec_val=0.38)
            for idx in range(sm.get_num_sections(0)):
                sm.set_material(idx, p_mat)

        editor_asset_lib.save_asset(target)
        b = sm.get_bounds()
        unreal.log(f"SL_P7_PROP_BOUNDS {asset_name}: origin=({b.origin.x:.1f},{b.origin.y:.1f},{b.origin.z:.1f}) ext=({b.box_extent.x:.1f},{b.box_extent.y:.1f},{b.box_extent.z:.1f})")
        imported_props[slug] = sm

    unreal.log(f"SL_P7_CC0_PROPS_OK count={len(imported_props)}")
    return imported_props


def import_hollow_guest(tex):
    dest = "/Game/Characters/HollowGuest"
    skm_path = f"{dest}/SKM_SL_HollowGuest"
    fbx_mesh = os.path.join(FBX_ROOT, "SKM_SL_HollowGuest.fbx")
    assert os.path.exists(fbx_mesh), f"Missing {fbx_mesh}"

    task = unreal.AssetImportTask()
    task.filename = fbx_mesh
    task.destination_path = dest
    task.destination_name = "SKM_SL_HollowGuest"
    task.automated = True
    task.replace_existing = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.automated_import_should_detect_type = False
    opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    opts.import_as_skeletal = True
    opts.import_mesh = True
    opts.import_animations = False
    opts.import_materials = False
    opts.import_textures = False
    task.options = opts
    asset_tools.import_asset_tasks([task])

    skm = editor_asset_lib.load_asset(skm_path)
    assert skm is not None, "Failed importing SKM_SL_HollowGuest"
    skel = skm.get_editor_property("skeleton")
    assert skel is not None, "Missing HollowGuest Skeleton"

    # Build 4 real matte CC0 materials (NO shiny rubber, NO glowing eyes, NO UE Manny!)
    ph = tex["ph"]
    m_dest = f"{dest}/Materials"
    m_skin = create_pbr_material(
        "M_HG_AshenSkin", m_dest, ph["cracked_concrete_wall"]["diff"], ph["cracked_concrete_wall"]["nor_dx"],
        triplanar=False, tint_rgba=(0.52, 0.49, 0.44, 1.0), rough_mult=1.08, spec_val=0.22, used_with_skel=True, desaturate=0.75)
    m_coat = create_pbr_material(
        "M_HG_TornCoat", m_dest, ph["rough_linen"]["diff"], ph["rough_linen"]["nor_dx"], ph["rough_linen"]["arm"],
        triplanar=False, tint_rgba=(0.28, 0.27, 0.22, 1.0), rough_mult=1.24, spec_val=0.14, used_with_skel=True, desaturate=0.95)
    m_trousers = create_pbr_material(
        "M_HG_DarkTrousers", m_dest, ph["rough_linen"]["diff"], ph["rough_linen"]["nor_dx"], ph["rough_linen"]["arm"],
        triplanar=False, tint_rgba=(0.085, 0.088, 0.085, 1.0), rough_mult=1.26, spec_val=0.14, used_with_skel=True, desaturate=0.95)
    m_hair = create_pbr_material(
        "M_HG_MattedHair", m_dest, ph["wool_boucle"]["diff"], ph["wool_boucle"]["nor_dx"],
        triplanar=False, tint_rgba=(0.06, 0.055, 0.05, 1.0), rough_mult=1.18, spec_val=0.12, used_with_skel=True)

    slot_map = {
        "M_HG_AshenSkin": m_skin,
        "M_HG_TornCoat": m_coat,
        "M_HG_DarkTrousers": m_trousers,
        "M_HG_MattedHair": m_hair,
    }
    sk_mats = list(skm.get_editor_property("materials"))
    for i, entry in enumerate(sk_mats):
        sname = str(entry.get_editor_property("material_slot_name"))
        if sname in slot_map:
            entry.set_editor_property("material_interface", slot_map[sname])
        elif i == 0:
            entry.set_editor_property("material_interface", m_skin)
        elif i == 1:
            entry.set_editor_property("material_interface", m_coat)
        elif i == 2:
            entry.set_editor_property("material_interface", m_trousers)
        else:
            entry.set_editor_property("material_interface", m_hair)
    skm.set_editor_property("materials", sk_mats)
    editor_asset_lib.save_asset(skm_path)
    if hasattr(skel, "get_outer") and skel.get_outer():
        editor_asset_lib.save_asset(skel.get_outer().get_name())
    editor_asset_lib.save_directory(dest, only_if_is_dirty=False, recursive=True)

    for anim_name in ("Anim_HG_Idle", "Anim_HG_Stalk", "Anim_HG_DoorPeek"):
        a_src = os.path.join(FBX_ROOT, f"{anim_name}.fbx")
        a_task = unreal.AssetImportTask()
        a_task.filename = a_src
        a_task.destination_path = dest
        a_task.destination_name = anim_name
        a_task.automated = True
        a_task.replace_existing = True
        a_task.save = True
        a_opts = unreal.FbxImportUI()
        a_opts.automated_import_should_detect_type = False
        a_opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
        a_opts.import_as_skeletal = True
        a_opts.import_mesh = False
        a_opts.import_animations = True
        a_opts.skeleton = skel
        a_task.options = a_opts
        asset_tools.import_asset_tasks([a_task])
        anim_obj = editor_asset_lib.load_asset(f"{dest}/{anim_name}")
        assert anim_obj is not None, f"Failed importing animation {anim_name}"
        editor_asset_lib.save_asset(f"{dest}/{anim_name}")

    editor_asset_lib.save_directory(dest, only_if_is_dirty=False, recursive=True)
    assert editor_asset_lib.does_asset_exist(f"{dest}/SKM_SL_HollowGuest_Skeleton"), "Missing saved SKM_SL_HollowGuest_Skeleton"
    unreal.log("SL_P7_HOLLOW_GUEST_IMPORTED=1")
    return skm


def main():
    with open(os.path.join(CC0_ROOT, "manifest.json"), "r", encoding="utf-8") as fp:
        manifest = json.load(fp)
    tex = import_all_textures()
    create_house_material_suite(tex)
    create_always_on_cmos_lens_material()
    import_cc0_props(manifest)
    import_hollow_guest(tex)
    unreal.log("SL_PHASE7_MATS_ENTITIES_OK=1")


if __name__ == "__main__":
    main()
