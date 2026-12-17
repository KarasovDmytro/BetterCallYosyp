"""
Blender 5.x, фонова збірка Валери, працівника заводу: UV, дрібні деталі в текстуру,
запікання Base Color в атлас, ригінг під UE5 Mannequin, ваги, кістки каски (cap) і очей (eye_l, eye_r),
експорт FBX, та (коли буде готовий) запуск анімацій anim_valera.py поруч.
Шаблон — Art/Characters/Stepan/bake_rig_export_fbx.py.

Запуск (PowerShell, з папки Art/Characters/Valera):
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Valera.glb T_Valera_BaseColor.png SK_Valera.fbx

Аргументи після `--`: вхідний GLB, вихідний PNG (атлас 1024), вихідний FBX.
Система координат як у Sculta: Z угору, обличчям до -Y, 1 одиниця = 1 м. Ліва сторона персонажа (_l) = +X, права (_r) = -X.
"""
import sys
import os
import math
import bpy
from mathutils import Vector
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import apply_clay_sculpt  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(argv) < 3:
    raise SystemExit("Потрібно 3 аргументи: GLB PNG FBX")
GLB, PNG, FBX = [os.path.abspath(a) for a in argv[:3]]
NAME = "Valera"
HEIGHT = 1.78
SIZE = 1024
K = 1.0
os.makedirs(os.path.dirname(PNG), exist_ok=True)
os.makedirs(os.path.dirname(FBX), exist_ok=True)

# ------------------------------------------------------------------ 1. імпорт
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=GLB)
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
if not meshes:
    raise SystemExit("У GLB немає меша")
for o in bpy.data.objects:
    o.select_set(False)
for o in meshes:
    o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
for o in meshes:
    o.parent = None
if len(meshes) > 1:
    bpy.ops.object.join()
obj = bpy.context.view_layer.objects.active
obj.name = "SK_" + NAME
obj.data.name = "SK_%s_mesh" % NAME
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in list(bpy.data.objects):
    if o is not obj:
        bpy.data.objects.remove(o)
dims = obj.dimensions
print("DIMS", tuple(round(v, 3) for v in dims))
assert abs(dims.z - HEIGHT) < 0.02, "Висота не %.2f м: %.3f" % (HEIGHT, dims.z)
tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
print("TRIS", tris)
apply_clay_sculpt(obj, 1.5986 * K, amp=0.0012, seed=5)

# UV: Smart UV Project без перекриттів островів
bpy.ops.object.select_all(action="DESELECT")
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(
    angle_limit=math.radians(50),
    island_margin=0.004,
    area_weight=0.0,
    correct_aspect=True,
    scale_to_bounds=True,
)
bpy.ops.object.mode_set(mode="OBJECT")
print("UV smart_project, islands packed")

# ------------------------------------------------------------------ 1b. дрібні деталі в текстуру
HEAD_C = 1.5986 * K
HS = 1.08
EYE_X, EYE_DZ = 0.039, 0.013
SH_X, SH_Z, ARM_A, ARM_LEN = 0.238, 1.43, 38.0, 0.60


def _srgb(c):
    """Переводить sRGB (0..1) у лінійний RGB для вузлів шейдера Blender."""
    return tuple((v / 12.92) if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c[:3])


def _math(nt, op, a, b=None):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    for i, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]


def _mix(nt, base, col, fac):
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = "RGBA"
    n.blend_type = "MIX"
    nt.links.new(fac, n.inputs["Factor"])
    for name, v in (("A", base), ("B", col)):
        sock = [i for i in n.inputs if i.name == name and i.type == "RGBA"][0]
        if isinstance(v, tuple):
            sock.default_value = (*_srgb(v), 1.0)
        else:
            nt.links.new(v, sock)
    return [o for o in n.outputs if o.name == "Result" and o.type == "RGBA"][0]


def _band(nt, val, lo, hi):
    return _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", val, lo), _math(nt, "LESS_THAN", val, hi))


def _stripes(nt, val, freq, width):
    return _math(nt, "GREATER_THAN", _math(nt, "SINE", _math(nt, "MULTIPLY", val, freq)), 1.0 - width)


def _blob(nt, x, y, z, cx, cz, rx, rz, front=True):
    dx = _math(nt, "DIVIDE", _math(nt, "SUBTRACT", x, cx), rx)
    dz = _math(nt, "DIVIDE", _math(nt, "SUBTRACT", z, cz), rz)
    r2 = _math(nt, "ADD", _math(nt, "MULTIPLY", dx, dx), _math(nt, "MULTIPLY", dz, dz))
    m = _math(nt, "LESS_THAN", r2, 1.0)
    return _math(nt, "MULTIPLY", m, _math(nt, "LESS_THAN" if front else "GREATER_THAN", y, 0.0))


def add_details(m):
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    base = tuple(bsdf.inputs["Base Color"].default_value)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    x, y, z = sep.outputs["X"], sep.outputs["Y"], sep.outputs["Z"]
    theta = _math(nt, "ARCTAN2", x, _math(nt, "MULTIPLY", y, -1.0))
    col = base
    nm = m.name.split(".")[0]
    front = _math(nt, "LESS_THAN", y, 0.0)
    ax = _math(nt, "ABSOLUTE", x)

    if nm == "jacket":
        # Помаранчева сигнальна кокетка (плавно накриває й верх рукавів), світловідбивні смуги,
        # розстебнутий клин майки спереду, блискавка, нагрудні кишені, темні манжети та мастило
        ux, uz = math.sin(math.radians(ARM_A)), math.cos(math.radians(ARM_A))
        along_arm = _math(nt, "ADD", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", ax, SH_X), ux),
                          _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", SH_Z, z), uz))
        in_torso = _math(nt, "LESS_THAN", ax, 0.258)
        in_arm = _math(nt, "GREATER_THAN", ax, 0.258)
        yoke_torso = _math(nt, "MULTIPLY", in_torso, _band(nt, z, 1.31, 1.54))
        yoke_arm = _math(nt, "MULTIPLY", in_arm, _math(nt, "LESS_THAN", along_arm, 0.085))
        yoke = _math(nt, "MAXIMUM", yoke_torso, yoke_arm)
        col = _mix(nt, col, (0.86, 0.34, 0.05), yoke)

        # світловідбивна смуга на торсі й на обох рукавах
        refl_torso = _math(nt, "MULTIPLY", in_torso, _band(nt, z, 0.99, 1.045))
        refl_arm = _math(nt, "MULTIPLY", in_arm, _band(nt, along_arm, 0.275, 0.308))
        cuff_fold = _math(nt, "MULTIPLY", in_arm, _band(nt, along_arm, 0.312, 0.355))
        col = _mix(nt, col, (0.76, 0.78, 0.74), _math(nt, "MAXIMUM", refl_torso, refl_arm))
        col = _mix(nt, col, (0.10, 0.14, 0.15), cuff_fold)

        # виріз майки спереду й центральна блискавка
        opn = _math(nt, "ADD", 0.015, _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", z, 1.30), 0.30))
        chest_v = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _band(nt, z, 1.30, 1.53), front), _math(nt, "LESS_THAN", ax, opn))
        col = _mix(nt, col, (0.76, 0.77, 0.74), chest_v)
        zip_v = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _band(nt, z, 0.82, 1.305), front), _math(nt, "LESS_THAN", ax, 0.005))
        col = _mix(nt, col, (0.58, 0.57, 0.54), zip_v)

        # дві нагрудні кишені з клапанами
        pock_x = _band(nt, ax, 0.085, 0.175)
        pock_body = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", pock_x, _band(nt, z, 1.15, 1.27)), front)
        pock_flap = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", pock_x, _band(nt, z, 1.245, 1.275)), front)
        col = _mix(nt, col, (0.12, 0.17, 0.18), pock_body)
        col = _mix(nt, col, (0.86, 0.34, 0.05), _math(nt, "MULTIPLY", pock_flap, 0.90))

        # нижня планка роби й асиметричні плями мазуту
        col = _mix(nt, col, (0.10, 0.14, 0.15), _math(nt, "MULTIPLY", in_torso, _band(nt, z, 0.80, 0.85)))
        stain1 = _blob(nt, x, y, z, -0.10, 1.09, 0.044, 0.036)
        stain2 = _blob(nt, x, y, z, 0.06, 0.91, 0.034, 0.026)
        col = _mix(nt, col, (0.06, 0.06, 0.05), _math(nt, "MULTIPLY", _math(nt, "MAXIMUM", stain1, stain2), 0.72))

    elif nm == "shirt":
        # вертикальний рубчик на майці
        col = _mix(nt, col, (0.62, 0.63, 0.60), _stripes(nt, theta, 44.0, 0.45))

    elif nm == "pants":
        # темні наколінники з помаранчевою строчкою й пляма мастила
        knee = _math(nt, "MULTIPLY", _band(nt, z, 0.34, 0.52), front)
        knee_trim = _math(nt, "MULTIPLY", _math(nt, "MAXIMUM", _band(nt, z, 0.34, 0.352), _band(nt, z, 0.508, 0.52)), front)
        col = _mix(nt, col, (0.10, 0.11, 0.12), knee)
        col = _mix(nt, col, (0.82, 0.36, 0.08), knee_trim)
        oil = _blob(nt, x, y, z, -0.12, 0.66, 0.045, 0.055)
        col = _mix(nt, col, (0.06, 0.06, 0.06), _math(nt, "MULTIPLY", oil, 0.65))

    elif nm == "boots":
        # товста гумова підошва й металевий носок
        col = _mix(nt, col, (0.05, 0.04, 0.04), _band(nt, z, -1.0, 0.022))
        toe_cap = _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", y, -0.135), _band(nt, z, 0.022, 0.085))
        col = _mix(nt, col, (0.34, 0.35, 0.37), _math(nt, "MULTIPLY", toe_cap, 0.65))

    elif nm == "cap":
        # заводська емблема спереду на касці
        badge = _blob(nt, x, y, z, 0.0, HEAD_C + 0.082 * HS, 0.026 * HS, 0.017 * HS)
        badge_in = _blob(nt, x, y, z, 0.0, HEAD_C + 0.082 * HS, 0.015 * HS, 0.009 * HS)
        col = _mix(nt, col, (0.80, 0.14, 0.06), badge)
        col = _mix(nt, col, (0.94, 0.93, 0.88), badge_in)
        scuff = _blob(nt, x, y, z, -0.045, HEAD_C + 0.105 * HS, 0.026, 0.014)
        col = _mix(nt, col, (0.35, 0.25, 0.08), _math(nt, "MULTIPLY", scuff, 0.35))

    elif nm == "capvisor":
        col = _mix(nt, col, (0.88, 0.70, 0.06), _band(nt, y, -0.25, -0.18))

    elif nm == "face":
        # рудувато-каштанове волосся на потилиці й скронях (вуха відкриті!), щетина, ніс і мазут на правій щоці (-X)
        hair_c = (0.32, 0.16, 0.09)
        noear = _math(nt, "SUBTRACT", 1.0, _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", ax, 0.098 * HS),
                                                 _band(nt, z, HEAD_C - 0.052 * HS, HEAD_C + 0.028 * HS)))
        hair = _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", y, 0.010), _band(nt, z, HEAD_C - 0.068 * HS, HEAD_C + 0.110 * HS))
        col = _mix(nt, col, hair_c, _math(nt, "MULTIPLY", hair, noear))
        burns = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _band(nt, ax, 0.092 * HS, 0.104 * HS),
                                            _band(nt, y, -0.036 * HS, -0.012 * HS)),
                      _band(nt, z, HEAD_C - 0.022 * HS, HEAD_C + 0.068 * HS))
        col = _mix(nt, col, hair_c, burns)

        nose = _blob(nt, x, y, z, 0.0, HEAD_C - 0.024 * HS, 0.033 * HS, 0.030 * HS)
        col = _mix(nt, col, (0.82, 0.44, 0.36), _math(nt, "MULTIPLY", nose, 0.55))

        jaw = _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", z, HEAD_C - 0.048 * HS), _math(nt, "LESS_THAN", y, 0.036))
        stub = _math(nt, "MULTIPLY", jaw, _math(nt, "MULTIPLY", _stripes(nt, x, 500.0, 0.42), _stripes(nt, z, 460.0, 0.42)))
        col = _mix(nt, col, (0.76, 0.55, 0.45), _math(nt, "MULTIPLY", jaw, 0.24))
        col = _mix(nt, col, (0.28, 0.18, 0.13), _math(nt, "MULTIPLY", stub, 0.72))

        # пляма мастила на правій щоці (-X)
        smudge = _blob(nt, x, y, z, -0.052 * HS, HEAD_C - 0.036 * HS, 0.022 * HS, 0.012 * HS)
        col = _mix(nt, col, (0.14, 0.11, 0.10), _math(nt, "MULTIPLY", smudge, 0.58))

    elif nm == "skin":
        # сліди мазуту біля зап'ясть на обох передпліччях + просте татуювання «шестерня» на лівому (+X)
        ux, uz = math.sin(math.radians(ARM_A)), math.cos(math.radians(ARM_A))
        along = _math(nt, "ADD", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", ax, SH_X), ux),
                      _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", SH_Z, z), uz))
        grime = _math(nt, "MULTIPLY", _band(nt, along, 0.52, 0.62), _math(nt, "GREATER_THAN", ax, 0.45))
        col = _mix(nt, col, (0.36, 0.28, 0.24), _math(nt, "MULTIPLY", grime, 0.35))
        tx, tz = SH_X + 0.46 * ux, SH_Z - 0.46 * uz
        tat = _blob(nt, x, y, z, tx, tz, 0.018, 0.018, front=True)
        tat_hole = _blob(nt, x, y, z, tx, tz, 0.007, 0.007, front=True)
        tat = _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", tat, tat_hole), _math(nt, "GREATER_THAN", x, 0.0))
        col = _mix(nt, col, (0.18, 0.30, 0.42), _math(nt, "MULTIPLY", tat, 0.65))

    elif nm == "face_eye":
        # сіро-блакитна райдужка й чорна зіниця спереду білків (залишаємо білки для параметра EyeRed в UE)
        iris = pupil = None
        for sx in (1, -1):
            cx, cz = sx * EYE_X * HS, HEAD_C + EYE_DZ * HS
            ib = _blob(nt, x, y, z, cx, cz, 0.0080 * HS, 0.0080 * HS)
            pb = _blob(nt, x, y, z, cx, cz, 0.0042 * HS, 0.0042 * HS)
            iris = ib if iris is None else _math(nt, "MAXIMUM", iris, ib)
            pupil = pb if pupil is None else _math(nt, "MAXIMUM", pupil, pb)
        col = _mix(nt, col, (0.24, 0.36, 0.42), iris)
        col = _mix(nt, col, (0.02, 0.02, 0.02), pupil)

    else:
        return
    nt.links.new(col, bsdf.inputs["Base Color"])
    print("DETAILS", m.name)


for slot in obj.material_slots:
    if slot.material:
        add_details(slot.material)

# ------------------------------------------------------------------ 2. запікання Base Color в атлас
img = bpy.data.images.new("T_%s_BaseColor" % NAME, SIZE, SIZE, alpha=False)
img.filepath_raw = PNG
img.file_format = "PNG"
for slot in obj.material_slots:
    m = slot.material
    m.use_nodes = True
    n = m.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = img
    m.node_tree.nodes.active = n
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = 1
sc.render.bake.margin = 8
bpy.ops.object.select_all(action="DESELECT")
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
bpy.ops.object.bake(type="DIFFUSE", pass_filter={"COLOR"})
img.save()
print("PNG", PNG, os.path.getsize(PNG), "bytes")

# ------------------------------------------------------------------ 3. три слоти: тіло, обличчя, вуса й брови
def mk(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree.nodes.new("ShaderNodeTexImage")
    t.image = img
    b = m.node_tree.nodes["Principled BSDF"]
    m.node_tree.links.new(t.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.62
    return m


names = [s.material.name for s in obj.material_slots]
old_idx = [p.material_index for p in obj.data.polygons]
_eye_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("face_eye") for vi in p.vertices})
hair_idx = {i for i, n in enumerate(names) if n.startswith("stache") or n.startswith("face_brow")}
face_idx = {i for i, n in enumerate(names) if n.startswith("face")} - hair_idx
_cap_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("cap") for vi in p.vertices})
obj.data.materials.clear()
obj.data.materials.append(mk("M_%s_Body" % NAME))
obj.data.materials.append(mk("M_%s_Face" % NAME))
obj.data.materials.append(mk("M_%s_Hair" % NAME))
for poly, old in zip(obj.data.polygons, old_idx):
    poly.material_index = 2 if old in hair_idx else 1 if old in face_idx else 0

# ------------------------------------------------------------------ 4. скелет під UE5 Mannequin (Валера: 1.78 м)
HIP_X, HIP_Z, LEG_TILT = 0.110, 0.84, 2.5


def leg_pt(t, s=1):
    a = math.radians(LEG_TILT)
    return (s * (HIP_X + t * math.sin(a)), 0.0, HIP_Z - t * math.cos(a))


def arm_pt(t, s=1):
    a = math.radians(ARM_A)
    return (s * (SH_X + t * math.sin(a)), 0.0, SH_Z - t * math.cos(a))


def side(sfx, s):
    knee, ankle = leg_pt(0.37, s), (s * 0.144, 0.0, 0.095)
    ball, toe = (s * 0.144, -0.125, 0.038), (s * 0.144, -0.195, 0.032)
    sh, el, wr, hd = arm_pt(0, s), arm_pt(0.29, s), arm_pt(ARM_LEN + 0.014, s), arm_pt(0.74, s)
    return [
        ("clavicle" + sfx, "spine_03", (s * 0.042, 0.0, 1.40), sh),
        ("upperarm" + sfx, "clavicle" + sfx, sh, el),
        ("lowerarm" + sfx, "upperarm" + sfx, el, wr),
        ("hand" + sfx, "lowerarm" + sfx, wr, hd),
        ("thigh" + sfx, "pelvis", leg_pt(0, s), knee),
        ("calf" + sfx, "thigh" + sfx, knee, ankle),
        ("foot" + sfx, "calf" + sfx, ankle, ball),
        ("ball" + sfx, "foot" + sfx, ball, toe),
    ]


BONES = [
    ("root", None, (0, 0, 0), (0, 0, 0.10)),
    ("pelvis", "root", (0, 0, 0.86), (0, 0, 0.95)),
    ("spine_01", "pelvis", (0, 0, 0.95), (0, 0, 1.08)),
    ("spine_02", "spine_01", (0, 0, 1.08), (0, 0, 1.22)),
    ("spine_03", "spine_02", (0, 0, 1.22), (0, 0, 1.40)),
    ("neck_01", "spine_03", (0, 0, 1.40), (0, 0, 1.51)),
    ("head", "neck_01", (0, 0, 1.51), (0, 0, 1.75)),
] + side("_l", 1) + side("_r", -1)

arm_data = bpy.data.armatures.new("SK_%s_Armature" % NAME)
rig = bpy.data.objects.new("Armature", arm_data)
bpy.context.collection.objects.link(rig)
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="EDIT")
eb = arm_data.edit_bones
for name, parent, h, t in BONES:
    b = eb.new(name)
    b.head = Vector(h) * K
    b.tail = Vector(t) * K
    b.roll = 0.0
    b.use_deform = True
for name, parent, h, t in BONES:
    if parent:
        eb[name].parent = eb[parent]
        eb[name].use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")
print("BONES", len(arm_data.bones))


def _inside(p):
    votes = 0
    for d in (Vector((1, 0, 0)), Vector((-1, 0, 0)), Vector((0, 1, 0)), Vector((0, -1, 0)), Vector((0, 0, 1)), Vector((0, 0, -1))):
        hit, loc, nrm, _ = obj.ray_cast(p, d)
        votes += 1 if hit and nrm.dot(d) > 0 else 0
    return votes >= 4


outside = [b.name for b in arm_data.bones if b.name != "root" and not _inside(b.head_local)]
print("JOINTS inside mesh:", len(arm_data.bones) - 1 - len(outside), "of", len(arm_data.bones) - 1, "outside:", outside)

# ------------------------------------------------------------------ 5. скінінг: Automatic Weights (×10 масштаб)
HEAT_SCALE = 10.0
tmp = obj.copy()
tmp.data = obj.data.copy()
tmp.name = "_weld_tmp"
bpy.context.collection.objects.link(tmp)
bpy.ops.object.select_all(action="DESELECT")
tmp.select_set(True)
bpy.context.view_layer.objects.active = tmp
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.remove_doubles(threshold=1e-5)
bpy.ops.object.mode_set(mode="OBJECT")
print("WELD verts", len(obj.data.vertices), "->", len(tmp.data.vertices))

rig_tmp = rig.copy()
rig_tmp.data = rig.data.copy()
rig_tmp.name = "_heat_rig_tmp"
bpy.context.collection.objects.link(rig_tmp)
bpy.ops.object.select_all(action="DESELECT")
for o in (tmp, rig_tmp):
    o.scale = (HEAT_SCALE,) * 3
    o.select_set(True)
bpy.context.view_layer.objects.active = rig_tmp
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
bpy.ops.object.parent_set(type="ARMATURE_AUTO")

bone_names = [b[0] for b in BONES]
kd = KDTree(len(tmp.data.vertices))
for v in tmp.data.vertices:
    kd.insert(v.co / HEAT_SCALE, v.index)
kd.balance()
for n in bone_names:
    if n not in obj.vertex_groups:
        obj.vertex_groups.new(name=n)
tmp_names = {g.index: g.name for g in tmp.vertex_groups}
unweighted = 0
for v in obj.data.vertices:
    _, idx, dist = kd.find(v.co)
    ws = [(tmp_names[g.group], g.weight) for g in tmp.data.vertices[idx].groups if g.weight > 1e-4]
    if not ws:
        unweighted += 1
        continue
    for name, wgt in ws:
        obj.vertex_groups[name].add([v.index], wgt, "REPLACE")
print("HEAT: вершин без ваг після Bone Heat:", unweighted, "з", len(obj.data.vertices))
if unweighted:
    wv_idx = [v.index for v in obj.data.vertices if any(g.weight > 1e-4 for g in v.groups)]
    kdb = KDTree(len(wv_idx))
    for j, vi in enumerate(wv_idx):
        kdb.insert(obj.data.vertices[vi].co, vi)
    kdb.balance()
    gname = {g.index: g.name for g in obj.vertex_groups}
    copied = 0
    for v in obj.data.vertices:
        if any(g.weight > 1e-4 for g in v.groups):
            continue
        co, src, dist = kdb.find(v.co)
        if dist > 0.06:
            continue
        for g in obj.data.vertices[src].groups:
            if g.weight > 1e-4:
                obj.vertex_groups[gname[g.group]].add([v.index], g.weight, "REPLACE")
        copied += 1
    print("ACCESSORY weights copied from body:", copied)
bpy.data.objects.remove(tmp)
_ad = rig_tmp.data
bpy.data.objects.remove(rig_tmp)
bpy.data.armatures.remove(_ad)

obj.parent = rig
obj.parent_type = "OBJECT"
obj.matrix_parent_inverse = rig.matrix_world.inverted()
mod = obj.modifiers.new("Armature", "ARMATURE")
mod.object = rig
left = [v.index for v in obj.data.vertices if not any(g.weight > 1e-4 for g in v.groups)]
print("VERTEX_GROUPS", len(obj.vertex_groups), "вершин без ваг:", len(left))
assert not left, "Є вершини без ваг"

# ------------------------------------------------------------------ 5a. кістка каски (перцівка)
if _cap_v:
    _cc = [obj.data.vertices[i].co for i in _cap_v]
    _cx = sum(c.x for c in _cc) / len(_cc)
    _cy = sum(c.y for c in _cc) / len(_cc)
    _z0, _z1 = min(c.z for c in _cc), max(c.z for c in _cc)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    _cb = arm_data.edit_bones.new("cap")
    _cb.head = Vector((_cx, _cy, _z0 + 0.01))
    _cb.tail = Vector((_cx, _cy, max(_z1, _z0 + 0.06)))
    _cb.roll = 0.0
    _cb.use_deform = True
    _cb.parent = arm_data.edit_bones["head"]
    _cb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    _cg = obj.vertex_groups.new(name="cap")
    for _g in obj.vertex_groups:
        if _g.name != "cap":
            _g.remove(_cap_v)
    _cg.add(_cap_v, 1.0, "REPLACE")
    print("CAP bone: %d verts, z %.3f..%.3f m" % (len(_cap_v), _z0, _z1))
else:
    print("УВАГА: каски (матеріали cap*) не знайдено - кістку cap пропущено")

# ------------------------------------------------------------------ 5c. кістки очей (хрінівка)
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
_eye_sides = {
    "eye_l": [i for i in _eye_v if obj.data.vertices[i].co.x > 0],
    "eye_r": [i for i in _eye_v if obj.data.vertices[i].co.x <= 0],
}
bpy.ops.object.mode_set(mode="EDIT")
for _en, _ev in _eye_sides.items():
    if not _ev:
        continue
    _ec = [obj.data.vertices[i].co for i in _ev]
    _c = Vector((sum(c.x for c in _ec) / len(_ec), max(c.y for c in _ec) - 0.004, sum(c.z for c in _ec) / len(_ec)))
    _eb = arm_data.edit_bones.new(_en)
    _eb.head = _c
    _eb.tail = _c + Vector((0, -0.03, 0))
    _eb.roll = 0.0
    _eb.use_deform = True
    _eb.parent = arm_data.edit_bones["head"]
    _eb.use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")
for _en, _ev in _eye_sides.items():
    if not _ev:
        print("УВАГА: немає білків для", _en)
        continue
    _g = obj.vertex_groups.new(name=_en)
    for _o in obj.vertex_groups:
        if _o.name != _en:
            _o.remove(_ev)
    _g.add(_ev, 1.0, "REPLACE")
    print("EYE bone %s: %d verts" % (_en, len(_ev)))

# ------------------------------------------------------------------ 5b. сантиметри для UE5
U = 100.0
obj.parent = None
bpy.ops.object.select_all(action="DESELECT")
for o in (obj, rig):
    o.scale = (U, U, U)
    o.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
obj.parent = rig
obj.matrix_parent_inverse = rig.matrix_world.inverted()
bpy.context.scene.unit_settings.scale_length = 1.0 / U
print("CM dims", tuple(round(v, 1) for v in obj.dimensions), "head bone", tuple(round(v, 1) for v in arm_data.bones["head"].head_local))
assert abs(obj.dimensions.z - HEIGHT * U) < 2.0, "Після переходу на сантиметри висота не %.0f: %.1f" % (HEIGHT * U, obj.dimensions.z)

# ------------------------------------------------------------------ 6. експорт FBX для UE5
for o in bpy.data.objects:
    o.select_set(o in (obj, rig))
bpy.context.view_layer.objects.active = rig
wanted = dict(
    filepath=FBX,
    use_selection=True,
    object_types={"ARMATURE", "MESH"},
    add_leaf_bones=False,
    use_armature_deform_only=True,
    bake_anim=False,
    path_mode="COPY",
    embed_textures=True,
    mesh_smooth_type="FACE",
    apply_unit_scale=True,
    apply_scale_options="FBX_SCALE_ALL",
    global_scale=1.0,
    axis_forward="-Z",
    axis_up="Y",
    primary_bone_axis="Y",
    secondary_bone_axis="X",
    use_mesh_modifiers=True,
    use_tspace=True,
)
props = set(bpy.ops.export_scene.fbx.get_rna_type().properties.keys())
kwargs = {k: v for k, v in wanted.items() if k in props}
print("FBX опції, яких немає в цій версії Blender:", sorted(set(wanted) - set(kwargs)))
bpy.ops.export_scene.fbx(**kwargs)
print("FBX", FBX, os.path.getsize(FBX), "bytes")

# ------------------------------------------------------------------ 7. анімації (коли буде додано anim_valera.py поруч)
_here = os.path.dirname(os.path.abspath(__file__ if "__file__" in globals() else sys.argv[sys.argv.index("--python") + 1]))
if os.environ.get("SKIP_ANIMS") == "1":
    print("SKIP_ANIMS=1 - експорт анімацій пропущено")
elif os.path.exists(os.path.join(_here, "anim_valera.py")):
    sys.path.insert(0, _here)
    import anim_valera
    actions = anim_valera.build(rig)
    anim_valera.export(rig, actions, os.path.dirname(FBX), kwargs)
else:
    print("Анімації ще не підключено (anim_valera.py відсутній — перший етап: зовнішній вигляд)")
print("RESULT OK")
