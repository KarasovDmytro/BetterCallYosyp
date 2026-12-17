"""
Blender Cycles-рендер прев'ю Валери з текстурою та молотком у правій руці (`hand_r`):
- `SK_Valera_preview.png`: 4 ракурси поруч (Front, 3/4 Front, Side, Back)
- `SK_Valera_face_closeup.png`: 2 крупних плани обличчя (Front, 3/4)

Запуск:
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python render_preview.py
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

# Конвертуємо все в метри для зручності камери/світла (FBX у см)
rig.scale = (1.0, 1.0, 1.0)
bpy.context.view_layer.update()
dims = mesh.dimensions
# Залежно від налаштувань імпортера FBX висота або ~1.78 (м), або ~178 (см)
scale_fix = 1.0 / 100.0 if dims.z > 20.0 else 1.0
if scale_fix != 1.0:
    rig.scale = (scale_fix, scale_fix, scale_fix)
    bpy.context.view_layer.update()

# Призначаємо T_Valera_BaseColor.png на всі слоти матеріалу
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

# Імпортуємо молоток і кріпимо до правої руки (hand_r: сторона -X, уздовж передпліччя)
if os.path.exists(PROP_GLB):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=PROP_GLB)
    prop_objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    if prop_objs:
        prop = prop_objs[0]
        # Позиція й напрям hand_r у світовому просторі (метри)
        pb_hand = rig.pose.bones.get("hand_r")
        pb_low = rig.pose.bones.get("lowerarm_r")
        if pb_hand and pb_low:
            wmat = rig.matrix_world
            p_hand = wmat @ pb_hand.head
            p_low = wmat @ pb_low.head
            arm_dir = (p_hand - p_low).normalized()
            # Світова вісь +Z молотка: уздовж передпліччя/руки вниз
            # У C++ проп повертається так, що +Z дивиться уздовж напряму руки, а молоток стирчить уперед (-Y)
            rot_q = Vector((0, 0, 1)).rotation_difference(arm_dir)
            prop.rotation_mode = "QUATERNION"
            prop.rotation_quaternion = rot_q
            prop.location = p_hand + arm_dir * 0.03
        bpy.context.view_layer.update()

# Освітлення й світло-сірий фон (щоб темна роба читалася чітко)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = 24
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


def aim_cam(loc, target, lens=50.0):
    cam_data.lens = lens
    cam.location = Vector(loc)
    direction = Vector(target) - Vector(loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def render_views(views, w, h, out_path):
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    tiles = []
    for i, (loc, tgt, lens) in enumerate(views):
        aim_cam(loc, tgt, lens)
        tmp_p = os.path.join(HERE, f"_tmp_view_{i}.png")
        sc.render.filepath = tmp_p
        bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(tmp_p)
        arr = np.array(im.pixels[:], dtype=np.float32).reshape((h, w, 4))
        tiles.append(arr)
        bpy.data.images.remove(im)
        os.remove(tmp_p)
    strip_arr = np.concatenate(tiles, axis=1)
    out_img = bpy.data.images.new("OutStrip", width=w * len(tiles), height=h, alpha=False)
    out_img.pixels.foreach_set(strip_arr.ravel())
    out_img.filepath_raw = out_path
    out_img.file_format = "PNG"
    out_img.save()
    bpy.data.images.remove(out_img)
    print("RENDER", out_path, w * len(tiles), h)


# Повні ракурси (Front, 3/4, Side, Back)
center = (0.0, 0.0, 0.90)
render_views(
    [
        ((0.0, -3.15, 0.96), center, 48.0),
        ((-2.05, -2.40, 1.05), center, 48.0),
        ((-3.00, 0.0, 0.96), center, 48.0),
        ((0.0, 3.15, 0.96), center, 48.0),
    ],
    440,
    560,
    os.path.join(HERE, "SK_Valera_preview.png"),
)

# Крупний план обличчя (Front, 3/4)
face_center = (0.0, -0.04, 1.60)
render_views(
    [
        ((0.0, -0.82, 1.62), face_center, 72.0),
        ((-0.55, -0.62, 1.64), face_center, 72.0),
    ],
    520,
    520,
    os.path.join(HERE, "SK_Valera_face_closeup.png"),
)
