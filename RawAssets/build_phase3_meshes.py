"""
Second Look — Phase 3 Custom Mirror Quad FBX Generator (Blender 5.3.1)
=====================================================================
Generates RawAssets/FBX/SM_SL_MirrorQuad.fbx (136cm wide x 110cm tall, thin backing,
outward face on +X in UE MirrorRoot space with exact planar UVs so SceneCapture2D
maps 1:1 horizontally without upside-down or rotated distortion).

Run headless:
I:\Tools\Blender\blender-5.3.1-windows-x64\blender.exe -b --factory-startup --python RawAssets/build_phase3_meshes.py
"""
import os
import bpy
import bmesh

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(SCRIPT_DIR, "FBX")
os.makedirs(OUT_DIR, exist_ok=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh = bpy.data.meshes.new("SM_SL_MirrorQuad")
    obj = bpy.data.objects.new("SM_SL_MirrorQuad", mesh)
    bpy.context.collection.objects.link(obj)

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # 1 Blender meter = 100 UE cm; 1.36m horizontal Y (-0.68..+0.68), 1.10m vertical Z (-0.55..+0.55)
    # Build single clean double-sided-thickness thin panel at X = 0.0 .. +0.01 (front face at X = +0.005)
    hy = 0.68
    hz = 0.55
    x_front = 0.005

    v_tl = bm.verts.new((x_front, hy, hz))     # Top-Left (+Y, +Z) -> viewer looking at -X sees +Y on LEFT
    v_tr = bm.verts.new((x_front, -hy, hz))    # Top-Right (-Y, +Z)
    v_br = bm.verts.new((x_front, -hy, -hz))   # Bottom-Right (-Y, -Z)
    v_bl = bm.verts.new((x_front, hy, -hz))    # Bottom-Left (+Y, -Z)

    f_front = bm.faces.new((v_bl, v_tl, v_tr, v_br))
    # Physical plane mirror horizontal flip: viewer-left (+Y, v_tl/v_bl) samples capture-left (U=0),
    # viewer-right (-Y, v_tr/v_br) samples capture-right (U=1) so Left/Right match true mirror optics.
    uv_coords = {
        v_tl: (0.0, 1.0),
        v_tr: (1.0, 1.0),
        v_br: (1.0, 0.0),
        v_bl: (0.0, 0.0),
    }
    for loop in f_front.loops:
        loop[uv_layer].uv = uv_coords[loop.vert]

    bm.normal_update()
    assert f_front.normal.x > 0.9, f"Expected +X normal on MirrorQuad, got {f_front.normal}"
    bm.to_mesh(obj.data)
    bm.free()

    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    out_path = os.path.join(OUT_DIR, "SM_SL_MirrorQuad.fbx")
    bpy.ops.export_scene.fbx(
        filepath=out_path,
        use_selection=True,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y",
        axis_up="Z",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
    )
    print(f"SL_PHASE3_MESH: Exported {out_path}")


if __name__ == "__main__":
    main()
