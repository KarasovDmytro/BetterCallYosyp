"""
Blender Cycles-рендер ключових кадрів із експортованих FBX анімацій Валери (перевірка у світовому просторі
через Copy Transforms, бо анімаційні FBX без меша):
- `SK_Valera_anim_test.png`: 2×4 сітка (Idle, Talk, Angry, Attack, Hit, Boil, RedEyes, Sleep)
- `SK_Valera_hopak.png`: 1×4 смуга (Гопак: присядка-викид, тупцювання, розгін, стрибок-розніжка)

Запуск:
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python render_anim_test.py
"""
import os
import math
import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
FBX = os.path.join(HERE, "SK_Valera.fbx")
PNG = os.path.join(HERE, "T_Valera_BaseColor.png")
PROP_GLB = os.path.join(HERE, "SM_Valera_Hammer.glb")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=FBX)

rig = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
mesh = next((o for o in bpy.data.objects if o.type == "MESH"), None)
assert rig and mesh, "Не знайдено Armature/Mesh у SK_Valera.fbx"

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


def update_hammer():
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
        prop.location = p_hand + arm_dir * 0.03


def render_anim_frames(shots, w, h, cols, out_path):
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    tiles = []
    for idx, (anim_name, frame, cam_loc, cam_tgt) in enumerate(shots):
        fbx_path = os.path.join(HERE, f"A_Valera_{anim_name}.fbx")
        before_objs = set(bpy.data.objects)
        before_acts = set(bpy.data.actions)
        bpy.ops.import_scene.fbx(filepath=fbx_path)
        anim_rig = next((o for o in bpy.data.objects if o not in before_objs and o.type == "ARMATURE"), None)
        assert anim_rig, f"Не знайдено Armature в {fbx_path}"
        if scale_fix != 1.0:
            anim_rig.scale = (scale_fix, scale_fix, scale_fix)

        # Копіюємо світові трансформації кісток на робочий скелет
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
        update_hammer()
        aim_cam(cam_loc, cam_tgt)

        tmp_p = os.path.join(HERE, f"_tmp_anim_{idx}.png")
        sc.render.filepath = tmp_p
        bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(tmp_p)
        arr = np.array(im.pixels[:], dtype=np.float32).reshape((h, w, 4))
        tiles.append(arr)
        bpy.data.images.remove(im)
        os.remove(tmp_p)

        for pb, c in constraints:
            pb.constraints.remove(c)
        for o in list(bpy.data.objects):
            if o not in before_objs:
                bpy.data.objects.remove(o, do_unlink=True)
        for a in list(bpy.data.actions):
            if a not in before_acts:
                bpy.data.actions.remove(a)

    rows = (len(tiles) + cols - 1) // cols
    row_imgs = []
    # Note: numpy/image pixels origin is bottom-left in Blender, so top row comes LAST in axis=0!
    for r in range(rows - 1, -1, -1):
        slice_tiles = tiles[r * cols:(r + 1) * cols]
        row_imgs.append(np.concatenate(slice_tiles, axis=1))
    grid_arr = np.concatenate(row_imgs, axis=0)
    out_img = bpy.data.images.new("AnimSheet", width=w * cols, height=h * rows, alpha=False)
    out_img.pixels.foreach_set(grid_arr.ravel())
    out_img.filepath_raw = out_path
    out_img.file_format = "PNG"
    out_img.save()
    bpy.data.images.remove(out_img)
    print("RENDER", out_path, w * cols, h * rows)


# 1) Тест 8 ключових анімацій (2x4)
c_body = (0.0, 0.0, 0.92)
render_anim_frames(
    [
        ("Idle", 72, (-1.65, -2.55, 1.15), c_body),
        ("Talk", 36, (-1.45, -2.65, 1.12), c_body),
        ("Angry", 12, (-1.50, -2.60, 1.10), c_body),
        ("Attack", 15, (-1.75, -2.45, 1.10), c_body),
        ("Hit", 6, (-1.55, -2.65, 1.10), c_body),
        ("Boil", 30, (-1.30, -2.65, 1.15), (0.0, 0.0, 1.00)),
        ("RedEyes", 16, (-0.55, -1.25, 1.55), (0.0, -0.04, 1.52)),
        ("Sleep", 45, (0.0, -2.60, 1.25), (0.20, 0.0, 0.55)),
    ],
    440,
    520,
    4,
    os.path.join(HERE, "SK_Valera_anim_test.png"),
)

# 2) Тест гопака (1x4)
render_anim_frames(
    [
        ("Hopak", 15, (-1.50, -2.85, 1.05), (0.0, 0.0, 0.78)),
        ("Hopak", 75, (-1.50, -2.85, 1.10), (0.0, 0.0, 0.95)),
        ("Hopak", 105, (-1.65, -2.80, 1.05), (0.0, 0.0, 0.72)),
        ("Hopak", 118, (-1.50, -3.15, 1.25), (0.0, 0.0, 1.15)),
    ],
    420,
    540,
    4,
    os.path.join(HERE, "SK_Valera_hopak.png"),
)
