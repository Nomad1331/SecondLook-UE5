"""
Second Look — Headless Blender 5.3.1 Suburban House Architecture & Prop Kit
===========================================================================
Generates 23 modular, collision-clean FBX assets for UE 5.9 (1 unit = 1 cm,
Forward = -Y, Up = +Z) with baked trims, hinges at origin (0,0,0), stair
collision wedges, sculpted recessed sinks/vanity, and clean cube-projected UVs.

Run headless:
I:\Tools\Blender\blender-5.3.1-windows-x64\blender.exe -b --factory-startup --python RawAssets/build_suburban_house_kit.py
"""
import math
import os
import sys

import bpy
import bmesh
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(SCRIPT_DIR, "FBX")
os.makedirs(OUT_DIR, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def new_mesh_obj(name):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def add_box(bm, cx, cy, cz, sx, sy, sz):
    """Adds axis-aligned box in Blender meters (we build directly in meters where 1m = 100 UE cm at export)."""
    res = bmesh.ops.create_cube(bm, size=1.0)
    verts = res["verts"]
    for v in verts:
        v.co.x = v.co.x * sx + cx
        v.co.y = v.co.y * sy + cy
        v.co.z = v.co.z * sz + cz
    return verts


def finalize_and_export(obj, fbx_name, bevel_width=0.0):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    if bevel_width > 0.0:
        mod = obj.modifiers.new("Bevel", "BEVEL")
        mod.width = bevel_width
        mod.segments = 2
        bpy.ops.object.modifier_apply(modifier=mod.name)

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.uv.cube_project(cube_size=2.0)
    bpy.ops.object.mode_set(mode="OBJECT")

    out_path = os.path.join(OUT_DIR, f"{fbx_name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=out_path,
        use_selection=True,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y",
        axis_up="Z",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
        add_leaf_bones=False,
    )
    print(f"SL_BLENDER_EXPORTED: {out_path}")


def build_unit_wall_with_trim():
    """1.0m wide x 0.20m thick x 3.0m tall wall panel with Slot 0 = Wall Surface, Slot 1 = Baseboard/Crown Trim."""
    clear_scene()
    obj = new_mesh_obj("SM_SL_WallPanel_1m")
    mat_wall = bpy.data.materials.new("Mat_WallSurface")
    mat_trim = bpy.data.materials.new("Mat_TrimWood")
    obj.data.materials.append(mat_wall)
    obj.data.materials.append(mat_trim)

    bm = bmesh.new()
    # Core wall slab Z=0..3.0 (material_index = 0)
    core_vs = add_box(bm, 0.0, 0.0, 1.5, 1.0, 0.20, 3.0)
    trim_verts = set()
    # Stepped interior baseboard Z=0..0.14 + lip (material_index = 1)
    trim_verts.update(add_box(bm, 0.0, -0.109, 0.065, 1.0, 0.020, 0.13))
    trim_verts.update(add_box(bm, 0.0, 0.109, 0.065, 1.0, 0.020, 0.13))
    trim_verts.update(add_box(bm, 0.0, -0.114, 0.125, 1.0, 0.012, 0.018))
    trim_verts.update(add_box(bm, 0.0, 0.114, 0.125, 1.0, 0.012, 0.018))
    # Subtle stepped ceiling cove Z=2.93..3.0 (material_index = 1)
    trim_verts.update(add_box(bm, 0.0, -0.108, 2.965, 1.0, 0.018, 0.07))
    trim_verts.update(add_box(bm, 0.0, 0.108, 2.965, 1.0, 0.018, 0.07))
    bm.faces.ensure_lookup_table()
    for f in bm.faces:
        f.material_index = 1 if all(v in trim_verts for v in f.verts) else 0
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_WallPanel_1m")


def build_floor_slab_1m():
    """1.0m x 1.0m x 0.20m structural floor/ceiling tile (Z=-0.20..0.0 so top surface sits at local Z=0)."""
    clear_scene()
    obj = new_mesh_obj("SM_SL_FloorSlab_1m")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, -0.10, 1.0, 1.0, 0.20)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_FloorSlab_1m")


def build_door_jamb_and_header():
    """Slim two-tier beveled doorway architrave matching real suburban trim (zero chunky box overlap)."""
    clear_scene()
    obj = new_mesh_obj("SM_SL_DoorJamb")
    bm = bmesh.new()
    # Inner frame lining 22.8cm deep (flush with 20cm wall + plaster)
    add_box(bm, 0.0, 0.0, 1.145, 0.036, 0.228, 2.29)
    # Slim outer stepped casing beads (5.8cm outer profile + 3.4cm inner step)
    add_box(bm, 0.0, -0.112, 1.15, 0.062, 0.016, 2.31)
    add_box(bm, 0.0, 0.112, 1.15, 0.062, 0.016, 2.31)
    add_box(bm, 0.0, -0.118, 1.15, 0.034, 0.010, 2.30)
    add_box(bm, 0.0, 0.118, 1.15, 0.034, 0.010, 2.30)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_DoorJamb", bevel_width=0.003)

    clear_scene()
    obj = new_mesh_obj("SM_SL_DoorHeader")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.022, 1.29, 0.232, 0.044)
    add_box(bm, 0.0, -0.113, 0.026, 1.32, 0.016, 0.054)
    add_box(bm, 0.0, 0.113, 0.026, 1.32, 0.016, 0.054)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_DoorHeader", bevel_width=0.003)


def build_hinged_door(slatted=False):
    """Pivoted strictly at hinge origin (0,0,0)! Spans X=0..1.16m, Z=0..2.26m."""
    name = "SM_SL_ClosetSlattedDoor" if slatted else "SM_SL_Door"
    clear_scene()
    obj = new_mesh_obj(name)
    bm = bmesh.new()
    if not slatted:
        # Outer frame stiles & rails leaving recessed panel silhouette
        add_box(bm, 0.58, 0.0, 1.13, 1.16, 0.045, 2.26)
        # Raised beveled colonial panels (top & bottom, front & back)
        for sx in (0.31, 0.85):
            for sz in (0.56, 1.62):
                add_box(bm, sx, -0.026, sz, 0.38, 0.012, 0.78)
                add_box(bm, sx, 0.026, sz, 0.38, 0.012, 0.78)
    else:
        # Left & right stiles + top/middle/bottom rails with open louver gaps!
        add_box(bm, 0.07, 0.0, 1.13, 0.14, 0.045, 2.26)
        add_box(bm, 1.09, 0.0, 1.13, 0.14, 0.045, 2.26)
        add_box(bm, 0.58, 0.0, 0.08, 0.90, 0.045, 0.16)
        add_box(bm, 0.58, 0.0, 1.05, 0.90, 0.045, 0.14)
        add_box(bm, 0.58, 0.0, 2.18, 0.90, 0.045, 0.16)
        # 26 Horizontal louvers allowing narrow light slivers from flashlight
        for i in range(13):
            z_lo = 0.21 + i * 0.058
            z_hi = 1.17 + i * 0.072
            add_box(bm, 0.58, 0.0, z_lo, 0.88, 0.032, 0.018)
            add_box(bm, 0.58, 0.0, z_hi, 0.88, 0.032, 0.018)

    # Lever door handle at latch edge (X=1.06m, Z=1.02m)
    for side in (-1.0, 1.0):
        add_box(bm, 1.06, side * 0.034, 1.02, 0.06, 0.016, 0.14)
        add_box(bm, 0.99, side * 0.062, 1.02, 0.14, 0.020, 0.024)

    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, name, bevel_width=0.003)


def build_staircase_flight(name, ramp_name, steps, width_m, run_m, height_m):
    """Exports visual stepped staircase + matching single-convex invisible walking wedge."""
    clear_scene()
    obj = new_mesh_obj(name)
    bm = bmesh.new()
    dz = height_m / steps
    dy = run_m / steps
    for i in range(steps):
        y_center = (i + 0.5) * dy
        z_top = (i + 1) * dz
        # Solid riser + tread step block from base stringer
        add_box(bm, 0.0, y_center, (i * dz + z_top) * 0.5, width_m, dy * 1.04, dz * 1.05)
        add_box(bm, 0.0, y_center + 0.015, z_top - 0.02, width_m + 0.02, dy + 0.04, 0.04)

    # Side stringers & handrails
    for sx in (-width_m * 0.48, width_m * 0.48):
        for p in (0, steps // 2, steps - 1):
            add_box(bm, sx, (p + 0.5) * dy, (p + 1) * dz + 0.46, 0.05, 0.05, 0.92)
    # Angled top handrail bar
    angle = math.atan2(height_m, run_m)
    rail_len = math.hypot(run_m, height_m)
    for sx in (-width_m * 0.48, width_m * 0.48):
        res = bmesh.ops.create_cube(bm, size=1.0)
        for v in res["verts"]:
            ly = v.co.y * rail_len
            lz = v.co.z * 0.05
            ry = ly * math.cos(angle) - lz * math.sin(angle)
            rz = ly * math.sin(angle) + lz * math.cos(angle)
            v.co.x = v.co.x * 0.055 + sx
            v.co.y = ry + run_m * 0.5
            v.co.z = rz + height_m * 0.5 + 0.92
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, name)

    # Exact smooth convex collision wedge (Y=0..run_m, Z=0..height_m)
    clear_scene()
    ramp = new_mesh_obj(ramp_name)
    bm = bmesh.new()
    hw = width_m * 0.5
    pts = [
        Vector((-hw, 0.0, -0.05)),
        Vector((hw, 0.0, -0.05)),
        Vector((hw, run_m, -0.05)),
        Vector((-hw, run_m, -0.05)),
        Vector((-hw, 0.0, 0.02)),
        Vector((hw, 0.0, 0.02)),
        Vector((hw, run_m, height_m + 0.02)),
        Vector((-hw, run_m, height_m + 0.02)),
    ]
    vs = [bm.verts.new(p) for p in pts]
    faces = [
        (0, 3, 2, 1),
        (4, 5, 6, 7),
        (0, 1, 5, 4),
        (1, 2, 6, 5),
        (2, 3, 7, 6),
        (3, 0, 4, 7),
    ]
    for f in faces:
        bm.faces.new([vs[idx] for idx in f])
    bm.to_mesh(ramp.data)
    bm.free()
    finalize_and_export(ramp, ramp_name)


def build_props():
    # 1. SM_SL_BreakerBox
    clear_scene()
    obj = new_mesh_obj("SM_SL_BreakerBox")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.0, 0.54, 0.14, 0.78)
    add_box(bm, 0.0, -0.08, 0.0, 0.50, 0.025, 0.72)
    add_box(bm, 0.18, -0.10, 0.0, 0.04, 0.02, 0.12)  # latch handle
    for row in range(5):
        for col in (-0.08, 0.08):
            add_box(bm, col, -0.092, -0.18 + row * 0.09, 0.06, 0.02, 0.03)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_BreakerBox", bevel_width=0.004)

    # 2. SM_SL_MirrorFrame (outer perimeter trim around mirror backing, local Y faces forward)
    clear_scene()
    obj = new_mesh_obj("SM_SL_MirrorFrame")
    bm = bmesh.new()
    # Backing plate + 4 frame borders (1.5m wide x 1.25m high)
    add_box(bm, 0.0, 0.03, 0.0, 1.50, 0.03, 1.25)
    add_box(bm, 0.0, -0.015, 0.60, 1.54, 0.06, 0.07)
    add_box(bm, 0.0, -0.015, -0.60, 1.54, 0.06, 0.07)
    add_box(bm, -0.74, -0.015, 0.0, 0.07, 0.06, 1.25)
    add_box(bm, 0.74, -0.015, 0.0, 0.07, 0.06, 1.25)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_MirrorFrame", bevel_width=0.005)

    # 3. SM_SL_PictureFrame (portrait frame 0.72m x 0.94m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_PictureFrame")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.015, 0.0, 0.66, 0.02, 0.88)
    add_box(bm, 0.0, -0.01, 0.44, 0.74, 0.05, 0.06)
    add_box(bm, 0.0, -0.01, -0.44, 0.74, 0.05, 0.06)
    add_box(bm, -0.34, -0.01, 0.0, 0.06, 0.05, 0.92)
    add_box(bm, 0.34, -0.01, 0.0, 0.06, 0.05, 0.92)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_PictureFrame", bevel_width=0.004)

    # 4. SM_SL_DiningTable (2.1m x 1.05m x 0.76m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_DiningTable")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.74, 2.10, 1.05, 0.05)
    add_box(bm, 0.0, 0.0, 0.69, 1.94, 0.90, 0.06)
    for lx in (-0.92, 0.92):
        for ly in (-0.42, 0.42):
            add_box(bm, lx, ly, 0.35, 0.08, 0.08, 0.70)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_DiningTable", bevel_width=0.005)

    # 5. SM_SL_Chair (0.48m x 0.48m x 0.95m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_Chair")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.46, 0.48, 0.48, 0.04)
    for lx in (-0.20, 0.20):
        for ly in (-0.20, 0.20):
            add_box(bm, lx, ly, 0.22, 0.045, 0.045, 0.44)
    for lx in (-0.20, 0.20):
        add_box(bm, lx, 0.21, 0.71, 0.045, 0.045, 0.50)
    add_box(bm, 0.0, 0.21, 0.92, 0.46, 0.04, 0.09)
    add_box(bm, 0.0, 0.21, 0.68, 0.40, 0.03, 0.06)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_Chair", bevel_width=0.003)

    # 6. SM_SL_Sofa (2.3m x 0.95m x 0.85m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_Sofa")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.22, 2.30, 0.92, 0.26)
    add_box(bm, 0.0, 0.36, 0.56, 2.30, 0.22, 0.56)
    for ax in (-1.04, 1.04):
        add_box(bm, ax, -0.02, 0.44, 0.22, 0.92, 0.42)
    for cx in (-0.64, 0.0, 0.64):
        add_box(bm, cx, -0.04, 0.39, 0.61, 0.74, 0.14)
        add_box(bm, cx, 0.24, 0.64, 0.60, 0.18, 0.38)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_Sofa", bevel_width=0.015)

    # 7. SM_SL_BedFrame (Queen bed 1.75m x 2.15m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_BedFrame")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.22, 1.75, 2.15, 0.20)
    add_box(bm, 0.0, 0.99, 0.64, 1.78, 0.12, 1.18)  # Headboard
    add_box(bm, 0.0, -0.04, 0.43, 1.64, 2.00, 0.24)  # Mattress
    add_box(bm, -0.40, 0.74, 0.60, 0.66, 0.38, 0.14)  # Pillow L
    add_box(bm, 0.40, 0.74, 0.60, 0.66, 0.38, 0.14)   # Pillow R
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_BedFrame", bevel_width=0.01)

    # 8. SM_SL_Nightstand (0.58m x 0.48m x 0.64m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_Nightstand")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.34, 0.56, 0.46, 0.54)
    add_box(bm, 0.0, 0.0, 0.625, 0.60, 0.50, 0.04)
    add_box(bm, 0.0, -0.24, 0.46, 0.48, 0.02, 0.18)
    add_box(bm, 0.0, -0.24, 0.23, 0.48, 0.02, 0.18)
    for lx in (-0.24, 0.24):
        for ly in (-0.19, 0.19):
            add_box(bm, lx, ly, 0.04, 0.05, 0.05, 0.08)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_Nightstand", bevel_width=0.004)

    # 9. SM_SL_KitchenCounter (2.6m x 0.72m x 0.92m with real recessed stainless sink cutout)
    clear_scene()
    obj = new_mesh_obj("SM_SL_KitchenCounter")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.44, 2.56, 0.66, 0.88)
    # Granite countertop divided around central 0.70m x 0.46m recessed sink cutout
    add_box(bm, -0.83, -0.02, 0.90, 0.96, 0.72, 0.05)  # Left counter surface
    add_box(bm, 0.83, -0.02, 0.90, 0.96, 0.72, 0.05)   # Right counter surface
    add_box(bm, 0.0, 0.23, 0.90, 0.72, 0.22, 0.05)     # Back rim behind sink
    add_box(bm, 0.0, -0.27, 0.90, 0.72, 0.22, 0.05)    # Front apron in front of sink
    for i in range(4):
        dx = -0.94 + i * 0.625
        add_box(bm, dx, -0.34, 0.42, 0.56, 0.02, 0.68)
    add_box(bm, 0.0, 0.24, 1.10, 0.04, 0.04, 0.36)  # Faucet neck
    add_box(bm, 0.0, 0.14, 1.26, 0.04, 0.20, 0.04)  # Faucet spout
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_KitchenCounter", bevel_width=0.004)

    # 9b. SM_SL_BathroomVanity (1.1m x 0.58m x 0.86m vanity with recessed basin & chrome faucet)
    clear_scene()
    obj = new_mesh_obj("SM_SL_BathroomVanity")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.40, 1.06, 0.52, 0.80)
    # Top slab framing recessed basin center
    add_box(bm, -0.36, 0.0, 0.825, 0.38, 0.58, 0.05)
    add_box(bm, 0.36, 0.0, 0.825, 0.38, 0.58, 0.05)
    add_box(bm, 0.0, 0.20, 0.825, 0.40, 0.18, 0.05)
    add_box(bm, 0.0, -0.22, 0.825, 0.40, 0.14, 0.05)
    add_box(bm, -0.25, -0.27, 0.42, 0.46, 0.02, 0.66)
    add_box(bm, 0.25, -0.27, 0.42, 0.46, 0.02, 0.66)
    add_box(bm, 0.0, 0.21, 0.96, 0.035, 0.035, 0.24)  # Chrome neck
    add_box(bm, 0.0, 0.14, 1.06, 0.035, 0.15, 0.03)   # Chrome spout
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_BathroomVanity", bevel_width=0.004)

    # 10. SM_SL_Bathtub (1.75m x 0.84m x 0.58m hollowed porcelain alcove tub)
    clear_scene()
    obj = new_mesh_obj("SM_SL_Bathtub")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.06, 1.75, 0.84, 0.12)
    add_box(bm, 0.0, -0.36, 0.34, 1.75, 0.12, 0.50)
    add_box(bm, 0.0, 0.36, 0.34, 1.75, 0.12, 0.50)
    add_box(bm, -0.81, 0.0, 0.34, 0.13, 0.84, 0.50)
    add_box(bm, 0.81, 0.0, 0.34, 0.13, 0.84, 0.50)
    add_box(bm, 0.72, 0.0, 0.72, 0.05, 0.05, 0.26)  # Faucet pillar
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_Bathtub", bevel_width=0.01)

    # 11. SM_SL_StudyDesk (1.8m x 0.82m x 0.76m)
    clear_scene()
    obj = new_mesh_obj("SM_SL_StudyDesk")
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.74, 1.80, 0.82, 0.045)
    add_box(bm, -0.66, 0.0, 0.36, 0.44, 0.76, 0.72)  # Left drawer pedestal
    add_box(bm, 0.66, 0.0, 0.36, 0.44, 0.76, 0.72)   # Right drawer pedestal
    add_box(bm, 0.0, 0.18, 0.96, 0.64, 0.04, 0.38)   # Monitor slab
    add_box(bm, 0.0, 0.18, 0.78, 0.16, 0.12, 0.08)   # Monitor stand
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_StudyDesk", bevel_width=0.004)

    # 12. SM_SL_LampShade (tabletop/ceiling industrial pendant shade)
    clear_scene()
    obj = new_mesh_obj("SM_SL_LampShade")
    bm = bmesh.new()
    res = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=16, radius1=0.18, radius2=0.09, depth=0.24)
    for v in res["verts"]:
        v.co.z += 0.12
    add_box(bm, 0.0, 0.0, 0.34, 0.03, 0.03, 0.22)
    bm.to_mesh(obj.data)
    bm.free()
    finalize_and_export(obj, "SM_SL_LampShade")


def main():
    build_unit_wall_with_trim()
    build_floor_slab_1m()
    build_door_jamb_and_header()
    build_hinged_door(slatted=False)
    build_hinged_door(slatted=True)
    build_staircase_flight("SM_SL_StairFlight_Up", "SM_SL_StairWedge_Up", steps=16, width_m=1.78, run_m=4.60, height_m=3.20)
    build_staircase_flight("SM_SL_StairFlight_Down", "SM_SL_StairWedge_Down", steps=15, width_m=1.78, run_m=4.40, height_m=3.00)
    build_props()
    print(f"SL_BLENDER_KIT_COMPLETE total_fbx={len(os.listdir(OUT_DIR))}")


if __name__ == "__main__":
    main()
