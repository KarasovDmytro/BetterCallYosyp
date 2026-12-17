"""
Blender Cycles-рендер ключових кадрів із експортованих FBX анімацій Галини Петрівни
(перевірка у світовому просторі через Copy Transforms):
- `SK_Halyna_anim_test.png`: 2×4 сітка (Idle, Talk, Angry, Attack, Hit, Boil [чепчик злітає], RedEyes [очі на лоба], CounterSleep)
- `SK_Halyna_hopak.png`: 1×4 смуга (Гопак)

Запуск:
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python render_anim_test.py
"""
import math
import os
import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
FBX = os.path.join(HERE, "SK_Halyna.fbx")
PNG = os.path.join(HERE, "T_Halyna_BaseColor.png")
PROP_GLB = os.path.join(HERE, "SM_Halyna_Abacus.glb")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=FBX)

rig = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
mesh = next((o for o in bpy.data.objects if o.type == "MESH"), None)
assert rig and mesh, "Не знайдено Armature/Mesh у SK_Halyna.fbx"

bpy.context.view_layer.update()
scale_fix = 1.0 / 100.0 if mesh.dimensions.z > 20.0 else 1.0
if scale_fix != 1.0:
    rig.scale = (scale_fix, scale_fix, scale_fix)
    bpy.context.view_layer.update()

tex = bpy.data.images.load(PNG, check_existing=True)
for slot in mesh.material_slots:
    m = slot.material
    if not m:
        continue
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Roughness"].default_value = 0.78
    img_node = nt.nodes.new("ShaderNodeTexImage")
    img_node.image = tex
    nt.links.new(img_node.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

prop = None
if os.path.exists(PROP_GLB):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=PROP_GLB)
    props = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    if props:
        prop = props[0]

sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = 20
sc.world = bpy.data.worlds.new("StudioWorld")
sc.world.use_nodes = True
bg = sc.world.node_tree.nodes["Background"]
bg.inputs["Color"].default_value = (0.28, 0.30, 0.32, 1.0)
bg.inputs["Strength"].default_value = 0.55


def add_light(name, ltype, loc, rot_deg, energy, size=2.0):
    ld = bpy.data.lights.new(name, type=ltype)
    ld.energy = energy
    if ltype == "AREA":
        ld.size = size
    lo = bpy.data.objects.new(name, ld)
    lo.location = loc
    lo.rotation_euler = [math.radians(a) for a in rot_deg]
    bpy.context.collection.objects.link(lo)


add_light("Key", "AREA", (-1.8, -2.6, 2.2), (62, 0, -35), 95.0, 2.5)
add_light("Fill", "AREA", (2.2, -2.0, 1.6), (70, 0, 48), 42.0, 3.0)
add_light("Rim", "AREA", (0.2, 2.5, 2.1), (112, 0, 180), 80.0, 2.5)

cam_data = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
sc.camera = cam


def aim_cam(loc, target, lens=46.0):
    cam_data.lens = lens
    cam.location = Vector(loc)
    direction = Vector(target) - Vector(loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def update_abacus():
    if not prop:
        return
    pb_hand = rig.pose.bones.get("hand_r")
    pb_low = rig.pose.bones.get("lowerarm_r")
    if pb_hand and pb_low:
        wmat = rig.matrix_world
        p_hand = wmat @ pb_hand.head
        p_low = wmat @ pb_low.head
        arm_dir = (p_hand - p_low).normalized()
        prop.rotation_mode = "QUATERNION"
        prop.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(arm_dir)
        prop.location = p_hand + arm_dir * 0.035


def render_anim_frames(shots, w, h, cols, out_path):
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    tiles = []
    for idx, (anim_name, frame, cam_loc, cam_tgt) in enumerate(shots):
        fbx_path = os.path.join(HERE, f"A_Halyna_{anim_name}.fbx")
        before_objs = set(bpy.data.objects)
        before_acts = set(bpy.data.actions)
        bpy.ops.import_scene.fbx(filepath=fbx_path)
        anim_rig = next((o for o in bpy.data.objects if o not in before_objs and o.type == "ARMATURE"), None)
        assert anim_rig, f"Не знайдено Armature в {fbx_path}"
        if scale_fix != 1.0:
            anim_rig.scale = (scale_fix, scale_fix, scale_fix)

        constraints = []
        for pb in rig.pose.bones:
            if pb.name in anim_rig.pose.bones:
                c = pb.constraints.new("COPY_TRANSFORMS")
                c.target = anim_rig
                c.subtarget = pb.name
                c.target_space = "WORLD"
                c.owner_space = "WORLD"
                constraints.append((pb, c))

        sc.frame_set(frame)
        bpy.context.view_layer.update()
        update_abacus()
        aim_cam(cam_loc, cam_tgt)

        tmp = os.path.join(HERE, f"_tmp_anim_{idx}.png")
        sc.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(tmp)
        arr = np.array(im.pixels[:]).reshape(h, w, 4)
        tiles.append(arr)
        bpy.data.images.remove(im)
        os.remove(tmp)

        for pb, c in constraints:
            pb.constraints.remove(c)
        ad = anim_rig.data
        for o in list(bpy.data.objects):
            if o not in before_objs:
                bpy.data.objects.remove(o, do_unlink=True)
        if ad and ad.users == 0:
            bpy.data.armatures.remove(ad)
        for act in list(bpy.data.actions):
            if act not in before_acts:
                bpy.data.actions.remove(act)

    rows_count = (len(tiles) + cols - 1) // cols
    row_imgs = []
    for r in range(rows_count):
        row_imgs.append(np.concatenate(tiles[r * cols:(r + 1) * cols], axis=1))
    merged = np.concatenate(list(reversed(row_imgs)), axis=0)
    out = bpy.data.images.new("_out_anim", w * cols, h * rows_count, alpha=True)
    out.pixels[:] = merged.ravel()
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    print("RENDERED", out_path)


render_anim_frames(
    [
        ("Idle", 70, (-0.8, -2.8, 1.0), (0.0, 0.0, 0.85)),
        ("Talk", 22, (-0.9, -2.6, 1.1), (0.0, 0.0, 0.92)),
        ("Angry", 16, (-1.0, -2.7, 1.15), (0.0, 0.0, 0.95)),
        ("Attack", 15, (-1.8, -2.5, 1.25), (0.0, -0.1, 0.95)),
        ("Hit", 8, (-1.5, -2.6, 1.15), (0.0, 0.0, 0.92)),
        ("Boil", 30, (-0.6, -2.6, 1.25), (0.0, 0.0, 1.05)),
        ("RedEyes", 35, (-0.5, -2.2, 1.35), (0.0, 0.0, 1.22)),
        ("CounterSleep", 35, (-1.4, -2.6, 1.45), (0.0, 0.1, 1.05)),
    ],
    420,
    540,
    4,
    os.path.join(HERE, "SK_Halyna_anim_test.png"),
)

render_anim_frames(
    [
        ("Hopak", 12, (-0.9, -2.8, 0.95), (0.0, 0.0, 0.72)),
        ("Hopak", 45, (-1.1, -2.8, 0.95), (0.0, 0.0, 0.72)),
        ("Hopak", 96, (-1.0, -2.8, 1.05), (0.0, 0.0, 0.82)),
        ("Hopak", 126, (-0.9, -2.9, 1.15), (0.0, 0.0, 0.92)),
    ],
    420,
    540,
    4,
    os.path.join(HERE, "SK_Halyna_hopak.png"),
)
