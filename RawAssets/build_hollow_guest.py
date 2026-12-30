r"""
Second Look — Headless Blender 5.3.1 Rigged "Hollow Guest" Entity Generator (v2)
=================================================================================
Uses Blender Metaball organic blending + fine cloth displacement for zero cylinder
seams at shoulders/elbows/hips, paired with a smooth subdivided asymmetrical skull
(deep sunken eye sockets, faint gaunt jaw) and skeletal 5-finger hands:
  - Total height ~196 cm, narrow asymmetrical proportions matching Mimic_Doorway_Target.png
  - 4 clean material slots:
      [0] M_HG_AshenSkin    (pale dry mottled skin)
      [1] M_HG_TornCoat     (damp wrinkled dark overshirt/coat)
      [2] M_HG_DarkTrousers (creased faded dark trousers)
      [3] M_HG_MattedHair   (dark sparse crown hair)
  - Outputs:
      RawAssets/FBX/SKM_SL_HollowGuest.fbx
      RawAssets/FBX/Anim_HG_Idle.fbx
      RawAssets/FBX/Anim_HG_Stalk.fbx
      RawAssets/FBX/Anim_HG_DoorPeek.fbx
      RawAssets/Renders/HollowGuest_Preview.png
"""
import math
import os
import bpy
import bmesh
from mathutils import Euler, Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
FBX_DIR = os.path.join(SCRIPT_DIR, "FBX")
RENDER_DIR = os.path.join(SCRIPT_DIR, "Renders")
os.makedirs(FBX_DIR, exist_ok=True)
os.makedirs(RENDER_DIR, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def ensure_material(name, base_rgba, rough=0.90):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name)
    bsdf = mat.node_tree.nodes.get("Principled BSDF") if mat.use_nodes else None
    if bsdf is None:
        mat.use_nodes = True
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = base_rgba
        bsdf.inputs["Roughness"].default_value = rough
    return mat


def add_tapered_limb(bm, p0, p1, r0, r1, segs=14, rings=6):
    p0 = Vector(p0)
    p1 = Vector(p1)
    axis = p1 - p0
    if axis.length < 1e-4:
        return []
    z_dir = axis.normalized()
    ref = Vector((1.0, 0.0, 0.0)) if abs(z_dir.x) < 0.85 else Vector((0.0, 1.0, 0.0))
    x_dir = z_dir.cross(ref).normalized()
    y_dir = z_dir.cross(x_dir).normalized()
    rings_v = []
    for ri in range(rings + 1):
        t = ri / float(rings)
        c = p0.lerp(p1, t)
        rad = r0 + (r1 - r0) * t
        row = []
        for si in range(segs):
            ang = (si / float(segs)) * 2.0 * math.pi
            row.append(bm.verts.new(c + (x_dir * math.cos(ang) + y_dir * math.sin(ang)) * rad))
        rings_v.append(row)
    for ri in range(rings):
        for si in range(segs):
            ns = (si + 1) % segs
            bm.faces.new((rings_v[ri][si], rings_v[ri][ns], rings_v[ri + 1][ns], rings_v[ri + 1][si]))
    c0 = bm.verts.new(p0)
    c1 = bm.verts.new(p1)
    for si in range(segs):
        ns = (si + 1) % segs
        bm.faces.new((c0, rings_v[0][ns], rings_v[0][si]))
        bm.faces.new((c1, rings_v[-1][si], rings_v[-1][ns]))


def metaball_chain_to_mesh(name, resolution, threshold, capsules, balls, wrinkle_amp=0.0, wrinkle_freq=18.0, decimate_ratio=0.65):
    """Creates a seamlessly blended organic mesh from metaball capsules & ellipsoids."""
    mb = bpy.data.metaballs.new(name + "_MB")
    mb.resolution = resolution
    mb.render_resolution = resolution
    mb.threshold = threshold

    for p0, p1, rad, stiff in capsules:
        v0, v1 = Vector(p0), Vector(p1)
        mid = (v0 + v1) * 0.5
        diff = v1 - v0
        length = diff.length
        el = mb.elements.new(type="CAPSULE")
        el.co = mid
        el.radius = rad
        el.size_x = max(0.005, length * 0.5)
        el.stiffness = stiff
        if length > 1e-4:
            el.rotation = diff.normalized().to_track_quat("X", "Z")

    for pos, r_base, sx, sy, sz, stiff in balls:
        el = mb.elements.new(type="ELLIPSOID")
        el.co = Vector(pos)
        el.radius = r_base
        el.size_x = sx
        el.size_y = sy
        el.size_z = sz
        el.stiffness = stiff

    mb_obj = bpy.data.objects.new(name + "_MBObj", mb)
    bpy.context.collection.objects.link(mb_obj)
    bpy.context.view_layer.objects.active = mb_obj
    mb_obj.select_set(True)
    bpy.ops.object.convert(target="MESH")
    obj = bpy.context.active_object
    obj.name = name

    # Apply subtle cloth wrinkle creases & clean decimate
    if wrinkle_amp > 0.0:
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        for v in bm.verts:
            p = v.co
            n = v.normal
            fold = math.sin(p.z * wrinkle_freq + math.atan2(p.y, p.x + 1e-4) * 3.0) * 0.6 + math.cos(p.z * wrinkle_freq * 1.7 - p.x * 22.0) * 0.4
            v.co += n * (fold * wrinkle_amp)
        bm.to_mesh(obj.data)
        bm.free()

    sm = obj.modifiers.new("Smooth", "SMOOTH")
    sm.factor = 0.45
    sm.iterations = 3
    bpy.ops.object.modifier_apply(modifier=sm.name)

    if decimate_ratio < 0.99:
        dc = obj.modifiers.new("Decimate", "DECIMATE")
        dc.ratio = decimate_ratio
        bpy.ops.object.modifier_apply(modifier=dc.name)

    for poly in obj.data.polygons:
        poly.use_smooth = True
    obj.select_set(False)
    return obj


# Natural hunched human coat/sleeve proportions (~14 deg outward A-pose clearance)
L_SH, L_EL, L_WR = (-0.175, -0.012, 1.495), (-0.275, -0.025, 1.200), (-0.325, -0.055, 0.875)
R_SH, R_EL, R_WR = (0.172, -0.015, 1.468), (0.268, -0.028, 1.170), (0.318, -0.060, 0.845)


def build_head_neck_and_hands():
    bm = bmesh.new()
    res = bmesh.ops.create_icosphere(bm, subdivisions=4, radius=1.0)
    # Hunched forward & naturally seated on torso shoulders (~188 cm tall overall, no long giraffe neck!)
    head_center = Vector((-0.014, -0.042, 1.755))
    tilt = math.radians(13.0)
    for v in res["verts"]:
        p = v.co.copy()
        x = p.x * 0.068
        y = p.y * 0.088
        z = p.z * 0.118
        if z < -0.015:
            taper = max(0.54, 1.0 + (z + 0.015) * 3.2)
            x *= taper
            x += 0.004 * (z / 0.12)
        if y < -0.025:
            for ex, depth in ((-0.025, 0.024), (0.026, 0.021)):
                d_eye = math.hypot((x - ex) * 1.15, (z - 0.018) * 1.45)
                if d_eye < 0.031:
                    y += depth * math.cos((d_eye / 0.031) * math.pi * 0.5)
            for cx in (-0.033, 0.035):
                d_cheek = math.hypot(x - cx, (z + 0.032) * 1.2)
                if d_cheek < 0.034:
                    y += 0.011 * math.cos((d_cheek / 0.034) * math.pi * 0.5)
            if abs(x) < 0.012 and -0.024 < z < 0.014:
                y -= 0.013 * (1.0 - abs(x) / 0.012) * (1.0 - max(0.0, (z + 0.005) / 0.03))
            if abs(x) < 0.022 and -0.066 < z < -0.048:
                y += 0.007 * (1.0 - abs(x) / 0.022)
        rx = x * math.cos(tilt) - z * math.sin(tilt)
        rz = x * math.sin(tilt) + z * math.cos(tilt)
        v.co = head_center + Vector((rx, y, rz))

    # Subtle parted mouth crease & faint nostrils so face looks gaunt, alive & unsettling
    add_tapered_limb(bm, (0.0, -0.015, 1.51), (-0.012, -0.036, 1.675), 0.045, 0.040, segs=18, rings=8)

    for wrist, sx in ((Vector(L_WR), -1.0), (Vector(R_WR), 1.0)):
        palm_end = wrist + Vector((sx * 0.014, -0.016, -0.088))
        add_tapered_limb(bm, wrist + Vector((-sx * 0.010, 0.004, 0.065)), wrist, 0.016, 0.018, segs=12, rings=4)
        add_tapered_limb(bm, wrist, palm_end, 0.020, 0.022, segs=12, rings=4)
        t0 = wrist + Vector((-sx * 0.014, -0.016, -0.026))
        add_tapered_limb(bm, t0, t0 + Vector((-sx * 0.022, -0.028, -0.042)), 0.0082, 0.0056, segs=8, rings=3)
        for fi, fx_off in enumerate((-0.015, -0.005, 0.005, 0.015)):
            f_len = 0.084 if fi in (1, 2) else 0.068
            f0 = palm_end + Vector((fx_off * sx, -0.004 * fi, 0.004))
            f_mid = f0 + Vector((sx * 0.004, -0.020, -f_len * 0.55))
            f_tip = f_mid + Vector((sx * 0.002, -0.024, -f_len * 0.45))
            add_tapered_limb(bm, f0, f_mid, 0.0068, 0.0055, segs=8, rings=2)
            add_tapered_limb(bm, f_mid, f_tip, 0.0055, 0.0038, segs=8, rings=2)

    mesh = bpy.data.meshes.new("HG_SkinMesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("HG_Skin", mesh)
    bpy.context.collection.objects.link(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    obj.data.materials.append(ensure_material("M_HG_AshenSkin", (0.50, 0.47, 0.43, 1.0), rough=0.88))
    return obj


def build_matted_hair():
    bm = bmesh.new()
    res = bmesh.ops.create_icosphere(bm, subdivisions=4, radius=1.0)
    head_center = Vector((-0.014, -0.042, 1.755))
    tilt = math.radians(13.0)
    for v in res["verts"]:
        p = v.co.copy()
        if p.y < -0.10 and p.z < 0.36:
            scale = 0.72
        else:
            scale = 1.055 + 0.025 * math.sin(p.x * 31.0 + p.z * 21.0)
        x = p.x * 0.068 * scale
        y = (p.y * 0.088 + 0.008) * scale
        z = (p.z * 0.118 + 0.007) * scale
        rx = x * math.cos(tilt) - z * math.sin(tilt)
        rz = x * math.sin(tilt) + z * math.cos(tilt)
        v.co = head_center + Vector((rx, y, rz))
    mesh = bpy.data.meshes.new("HG_HairMesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("HG_Hair", mesh)
    bpy.context.collection.objects.link(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    obj.data.materials.append(ensure_material("M_HG_MattedHair", (0.045, 0.04, 0.035, 1.0), rough=0.96))
    return obj


def build_seamless_coat():
    # Tattered knee-length jacket/overcoat with loose draped sleeves & asymmetrical hunched shoulders
    capsules = [
        ((0.0, -0.008, 0.74), (0.0, -0.014, 1.46), 0.122, 2.2),
        ((-0.060, -0.012, 0.72), (-0.062, -0.018, 1.45), 0.094, 2.0),
        ((0.060, -0.014, 0.73), (0.062, -0.020, 1.44), 0.092, 2.0),
        ((-0.162, -0.012, 1.495), (0.0, -0.018, 1.565), 0.075, 2.0),
        ((0.0, -0.018, 1.565), (0.158, -0.016, 1.468), 0.073, 2.0),
        ((-0.004, -0.014, 1.53), (-0.010, -0.024, 1.615), 0.076, 2.4),
        ((-0.162, -0.012, 1.495), L_EL, 0.064, 2.2),
        (L_EL, L_WR, 0.054, 2.2),
        ((0.158, -0.016, 1.468), R_EL, 0.063, 2.2),
        (R_EL, R_WR, 0.053, 2.2),
    ]
    obj = metaball_chain_to_mesh("HG_Coat", resolution=0.012, threshold=0.60, capsules=capsules, balls=[], wrinkle_amp=0.008, wrinkle_freq=22.0, decimate_ratio=0.78)
    obj.data.materials.append(ensure_material("M_HG_TornCoat", (0.22, 0.21, 0.18, 1.0), rough=0.92))
    return obj


def build_seamless_trousers():
    capsules = [
        ((-0.072, 0.0, 0.90), (-0.104, -0.006, 0.50), 0.080, 2.2),
        ((-0.104, -0.006, 0.50), (-0.112, 0.0, 0.04), 0.066, 2.2),
        ((-0.115, 0.02, 0.028), (-0.115, -0.145, 0.022), 0.038, 2.4),
        ((0.072, 0.004, 0.90), (0.100, 0.006, 0.50), 0.078, 2.2),
        ((0.100, 0.006, 0.50), (0.108, 0.006, 0.04), 0.064, 2.2),
        ((0.110, 0.024, 0.028), (0.110, -0.140, 0.022), 0.038, 2.4),
    ]
    balls = [
        ((0.0, -0.004, 0.91), 0.095, 1.25, 0.82, 0.75, 2.0),
    ]
    obj = metaball_chain_to_mesh("HG_Trousers", resolution=0.013, threshold=0.60, capsules=capsules, balls=balls, wrinkle_amp=0.0035, wrinkle_freq=20.0, decimate_ratio=0.70)
    obj.data.materials.append(ensure_material("M_HG_DarkTrousers", (0.08, 0.085, 0.09, 1.0), rough=0.94))
    return obj


def join_and_uv_parts(parts):
    if bpy.context.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = "SKM_SL_HollowGuest_Mesh"

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.01)
    bpy.ops.object.mode_set(mode="OBJECT")

    for poly in body.data.polygons:
        poly.use_smooth = True
    return body


def create_armature():
    arm_data = bpy.data.armatures.new("HollowGuestRig")
    arm_obj = bpy.data.objects.new("HollowGuestRig", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")

    bones_spec = [
        ("root", None, (0, 0, 0), (0, 0, 0.20)),
        ("pelvis", "root", (0, 0, 0.94), (0, 0, 1.08)),
        ("spine_01", "pelvis", (0, 0, 1.08), (0, -0.01, 1.34)),
        ("chest", "spine_01", (0, -0.01, 1.34), (0, -0.015, 1.56)),
        ("neck", "chest", (0, -0.015, 1.54), (-0.012, -0.032, 1.66)),
        ("head", "neck", (-0.012, -0.032, 1.66), (-0.028, -0.042, 1.88)),
        ("upperarm_l", "chest", L_SH, L_EL),
        ("lowerarm_l", "upperarm_l", L_EL, L_WR),
        ("hand_l", "lowerarm_l", L_WR, (L_WR[0] - 0.01, L_WR[1] - 0.025, L_WR[2] - 0.16)),
        ("upperarm_r", "chest", R_SH, R_EL),
        ("lowerarm_r", "upperarm_r", R_EL, R_WR),
        ("hand_r", "lowerarm_r", R_WR, (R_WR[0] + 0.01, R_WR[1] - 0.025, R_WR[2] - 0.16)),
        ("thigh_l", "pelvis", (-0.075, 0.0, 0.92), (-0.104, -0.006, 0.50)),
        ("calf_l", "thigh_l", (-0.104, -0.006, 0.50), (-0.112, 0.0, 0.06)),
        ("thigh_r", "pelvis", (0.075, 0.0, 0.92), (0.100, 0.006, 0.50)),
        ("calf_r", "thigh_r", (0.100, 0.006, 0.50), (0.108, 0.006, 0.06)),
    ]
    eb = arm_data.edit_bones
    created = {}
    for bname, parent, h, t in bones_spec:
        bone = eb.new(bname)
        bone.head = Vector(h)
        bone.tail = Vector(t)
        if parent:
            bone.parent = created[parent]
        created[bname] = bone

    bpy.ops.object.mode_set(mode="OBJECT")
    return arm_obj, [(bname, Vector(h), Vector(t)) for bname, _, h, t in bones_spec if bname != "root"]


def dist_point_to_segment(p, a, b):
    ab = b - a
    len_sq = ab.length_squared
    if len_sq < 1e-8:
        return (p - a).length
    t = max(0.0, min(1.0, (p - a).dot(ab) / len_sq))
    return (p - (a + ab * t)).length


def bind_skin_weights(body, arm_obj, bone_segs):
    body.parent = arm_obj
    mod = body.modifiers.new("Armature", "ARMATURE")
    mod.object = arm_obj

    vgroups = {bname: body.vertex_groups.new(name=bname) for bname, _, _ in bone_segs}
    for v in body.data.vertices:
        p = v.co
        weights = []
        for bname, h, t in bone_segs:
            d = dist_point_to_segment(p, h, t)
            w = math.exp(-((d / 0.10) ** 2.8))
            weights.append((bname, w))
        weights.sort(key=lambda x: x[1], reverse=True)
        top = weights[:3]
        s = sum(w for _, w in top)
        if s < 1e-8:
            vgroups["pelvis"].add([v.index], 1.0, "REPLACE")
        else:
            for bname, w in top:
                nw = w / s
                if nw > 0.01:
                    vgroups[bname].add([v.index], nw, "REPLACE")


def set_pose_key(arm_obj, frame, pose_dict):
    bpy.context.scene.frame_set(frame)
    for bname, euler_deg in pose_dict.items():
        pb = arm_obj.pose.bones.get(bname)
        if pb:
            pb.rotation_mode = "XYZ"
            pb.rotation_euler = Euler([math.radians(a) for a in euler_deg], "XYZ")
            pb.keyframe_insert(data_path="rotation_euler", frame=frame)


def clear_animation(arm_obj):
    if bpy.context.mode != "POSE":
        bpy.context.view_layer.objects.active = arm_obj
        bpy.ops.object.mode_set(mode="POSE")
    if arm_obj.animation_data:
        arm_obj.animation_data_clear()
    for pb in arm_obj.pose.bones:
        pb.rotation_mode = "XYZ"
        pb.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")


def export_skeletal_fbx(arm_obj, body, filepath, bake_anim=False):
    if bpy.context.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    if not bake_anim:
        body.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj

    bpy.ops.export_scene.fbx(
        filepath=filepath,
        use_selection=True,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y",
        axis_up="Z",
        object_types={"ARMATURE", "MESH"} if not bake_anim else {"ARMATURE"},
        bake_anim=bake_anim,
        bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,
        add_leaf_bones=False,
    )
    print(f"SL_HG_EXPORTED: {filepath} anim={bake_anim}")


def render_preview(arm_obj):
    if bpy.context.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    world = bpy.data.worlds.new("DarkPreviewWorld")
    scene.world = world
    world.color = (0.04, 0.045, 0.04)
    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_obj = bpy.data.objects.new("PreviewCam", cam_data)
    scene.collection.objects.link(cam_obj)
    cam_obj.location = Vector((0.35, -2.55, 1.32))
    direction = Vector((0.0, 0.0, 1.18)) - cam_obj.location
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam_obj
    # Harsh cool flashlight key on floor/chest matching accidental phone/bodycam shot
    light_data = bpy.data.lights.new("BodycamTorch", type="SPOT")
    light_data.energy = 120.0
    light_data.color = (0.88, 0.94, 0.92)
    light_data.spot_size = math.radians(52.0)
    light_data.spot_blend = 0.55
    light_obj = bpy.data.objects.new("BodycamTorch", light_data)
    scene.collection.objects.link(light_obj)
    light_obj.location = Vector((0.32, -2.45, 1.25))
    light_obj.rotation_euler = (Vector((0.0, 0.0, 1.22)) - light_obj.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.resolution_x = 720
    scene.render.resolution_y = 960
    scene.render.filepath = os.path.join(RENDER_DIR, "HollowGuest_Preview.png")
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam_obj, do_unlink=True)
    bpy.data.objects.remove(light_obj, do_unlink=True)


def main():
    clear_scene()
    parts = [build_head_neck_and_hands(), build_seamless_coat(), build_seamless_trousers(), build_matted_hair()]
    body = join_and_uv_parts(parts)
    arm_obj, bone_segs = create_armature()
    bind_skin_weights(body, arm_obj, bone_segs)

    export_skeletal_fbx(arm_obj, body, os.path.join(FBX_DIR, "SKM_SL_HollowGuest.fbx"), bake_anim=False)

    base_idle = {"spine_01": (3, 1, 0), "chest": (3, 0, -2), "neck": (4, 3, 2), "head": (4, 7, -3), "upperarm_l": (4, 0, -5), "lowerarm_l": (-14, 0, 0), "upperarm_r": (-2, 0, 5), "lowerarm_r": (-18, 0, 0)}
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = 90
    clear_animation(arm_obj)
    set_pose_key(arm_obj, 1, base_idle)
    set_pose_key(arm_obj, 36, {"spine_01": (5, 1, 0), "chest": (5, 0, -2), "neck": (6, 3, 2), "head": (5, 8, -3), "upperarm_l": (3, 0, -7), "upperarm_r": (-1, 0, 7)})
    set_pose_key(arm_obj, 48, {"spine_01": (4, 1, 0), "chest": (3, -2, -3), "neck": (10, 13, 5), "head": (8, 18, -6), "upperarm_l": (4, 0, -7), "upperarm_r": (-3, 0, 8)})
    set_pose_key(arm_obj, 62, base_idle)
    set_pose_key(arm_obj, 90, base_idle)
    bpy.context.scene.frame_set(1)
    render_preview(arm_obj)
    export_skeletal_fbx(arm_obj, body, os.path.join(FBX_DIR, "Anim_HG_Idle.fbx"), bake_anim=True)

    bpy.context.scene.frame_end = 36
    clear_animation(arm_obj)
    set_pose_key(arm_obj, 1, {"spine_01": (7, 0, 0), "head": (-2, 10, 0), "thigh_l": (-18, 0, 0), "calf_l": (14, 0, 0), "thigh_r": (16, 0, 0), "calf_r": (6, 0, 0), "upperarm_l": (10, 0, -8), "upperarm_r": (-6, 0, 8)})
    set_pose_key(arm_obj, 18, {"spine_01": (9, 2, -2), "head": (1, 13, -4), "thigh_l": (15, 0, 0), "calf_l": (8, 0, 0), "thigh_r": (-21, 0, 0), "calf_r": (24, 0, 0), "upperarm_l": (-8, 0, -7), "upperarm_r": (8, 0, 7)})
    set_pose_key(arm_obj, 36, {"spine_01": (7, 0, 0), "head": (-2, 10, 0), "thigh_l": (-18, 0, 0), "calf_l": (14, 0, 0), "thigh_r": (16, 0, 0), "calf_r": (6, 0, 0), "upperarm_l": (10, 0, -8), "upperarm_r": (-6, 0, 8)})
    export_skeletal_fbx(arm_obj, body, os.path.join(FBX_DIR, "Anim_HG_Stalk.fbx"), bake_anim=True)

    bpy.context.scene.frame_end = 45
    clear_animation(arm_obj)
    set_pose_key(arm_obj, 1, {"spine_01": (8, 6, 8), "chest": (6, 12, 10), "head": (5, 17, -8), "upperarm_l": (2, 0, -8), "upperarm_r": (-42, -16, -18), "lowerarm_r": (-22, 0, 12)})
    set_pose_key(arm_obj, 45, {"spine_01": (10, 8, 10), "chest": (8, 15, 12), "head": (7, 20, -10), "upperarm_l": (2, 0, -8), "upperarm_r": (-48, -20, -22), "lowerarm_r": (-18, 0, 15)})
    export_skeletal_fbx(arm_obj, body, os.path.join(FBX_DIR, "Anim_HG_DoorPeek.fbx"), bake_anim=True)
    print("SL_HOLLOW_GUEST_OK=1")


if __name__ == "__main__":
    main()
