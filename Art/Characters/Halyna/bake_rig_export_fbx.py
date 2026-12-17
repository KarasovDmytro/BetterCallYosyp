"""
Blender 5.x, фонова збірка Галини Петрівни: UV, дрібні деталі в текстуру (sRGB -> Linear), запікання Base Color в атлас,
ригінг під UE5 Mannequin, ваги (м'який поділ халата, пучок на head, сережки на head), кістки чепчика (cap) і очей
(eye_l, eye_r), експорт FBX, анімації (anim_halyna.py поруч). Шаблон — Nina/bake_rig_export_fbx.py + Valera/_srgb.

Запуск (PowerShell, з папки Art/Characters/Halyna):
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Halyna.glb T_Halyna_BaseColor.png SK_Halyna.fbx

Аргументи після `--`: вхідний GLB, вихідний PNG (атлас 1024), вихідний FBX (анімації A_Halyna_*.fbx лягають поруч).
Система координат як у Sculta: Z угору, обличчям до -Y, 1 одиниця = 1 м. Ліва сторона персонажа (_l) = +X.
"""
import math
import os
import sys
import bpy
from mathutils import Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import apply_clay_sculpt  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(argv) < 3:
    raise SystemExit("Потрібно 3 аргументи: GLB PNG FBX")
GLB, PNG, FBX = [os.path.abspath(a) for a in argv[:3]]
NAME = "Halyna"
HEIGHT = 1.66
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
print("TRIS", sum(len(p.vertices) - 2 for p in obj.data.polygons))
apply_clay_sculpt(obj, 1.462 * K, amp=0.0011, seed=7)

# UV: Blender Smart UV Project — без перекриттів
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

# ------------------------------------------------------------------ 1b. дрібні деталі в текстуру (sRGB -> Linear)
HEAD_C = 1.462 * K
HS = 1.10
EYE_X, EYE_DZ = 0.036, 0.012
SH_X, SH_Z, ARM_A, ARM_LEN = 0.212, 1.275, 38.0, 0.52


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
    """base може бути лінійним кортежем (з BSDF) або сокетом; col завжди трактується як sRGB-літерал."""
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = "RGBA"
    n.blend_type = "MIX"
    nt.links.new(fac, n.inputs["Factor"])
    for name, v in (("A", base), ("B", col)):
        sock = [i for i in n.inputs if i.name == name and i.type == "RGBA"][0]
        if isinstance(v, tuple):
            sock.default_value = (*(_srgb(v) if name == "B" else v[:3]), 1.0)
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
    col = base
    nm = m.name.split(".")[0]
    front = _math(nt, "LESS_THAN", y, 0.0)
    ax = _math(nt, "ABSOLUTE", x)

    if nm == "smock":
        # фактура тканини халата + планка з гудзиками + кишені з білим кантом + бейджик з ручкою + біла облямівка подолу
        weave = _stripes(nt, x, 2 * math.pi / 0.028, 0.25)
        col = _mix(nt, col, (0.10, 0.42, 0.39), _math(nt, "MULTIPLY", weave, 0.25))
        placket = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _math(nt, "LESS_THAN", ax, 0.011)), _band(nt, z, 0.505, 1.29))
        col = _mix(nt, col, (0.19, 0.58, 0.55), placket)
        btn = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", placket, _math(nt, "LESS_THAN", ax, 0.008)),
                    _stripes(nt, z, 2 * math.pi / 0.110, 0.14))
        col = _mix(nt, col, (0.96, 0.94, 0.88), btn)
        # накладні кишені на стегнах
        pocket = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, ax, 0.070, 0.165)), _band(nt, z, 0.66, 0.79))
        col = _mix(nt, col, (0.10, 0.40, 0.38), _math(nt, "MULTIPLY", pocket, 0.65))
        ptrim = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, ax, 0.070, 0.165)), _band(nt, z, 0.778, 0.792))
        col = _mix(nt, col, (0.95, 0.94, 0.90), ptrim)
        # нагрудна кишеня зліва (+X) + бейджик продавчині + червоний ковпачок ручки
        chest_pkt = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, x, 0.062, 0.142)), _band(nt, z, 1.075, 1.155))
        col = _mix(nt, col, (0.10, 0.40, 0.38), _math(nt, "MULTIPLY", chest_pkt, 0.65))
        col = _mix(nt, col, (0.95, 0.94, 0.90),
                   _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, x, 0.062, 0.142)), _band(nt, z, 1.145, 1.156)))
        pen = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, x, 0.076, 0.088)), _band(nt, z, 1.145, 1.185))
        col = _mix(nt, col, (0.82, 0.18, 0.16), pen)
        badge = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, x, 0.060, 0.132)), _band(nt, z, 1.170, 1.202))
        col = _mix(nt, col, (0.96, 0.95, 0.92), badge)
        badge_bar = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, x, 0.066, 0.126)), _band(nt, z, 1.182, 1.190))
        col = _mix(nt, col, (0.14, 0.50, 0.47), badge_bar)
        # біла облямівка подолу (смужка по краю спідниці, темне підшиття знизу)
        col = _mix(nt, col, (0.95, 0.94, 0.90), _band(nt, z, 0.493, 0.514))
        col = _mix(nt, col, (0.06, 0.22, 0.21), _math(nt, "LESS_THAN", z, 0.493))
    elif nm == "collar":
        col = _mix(nt, col, (0.14, 0.50, 0.47), _band(nt, z, 1.279, 1.291))
    elif nm == "belt":
        buckle = _math(nt, "MULTIPLY", front, _math(nt, "LESS_THAN", ax, 0.018))
        col = _mix(nt, col, (0.85, 0.70, 0.28), buckle)
    elif nm == "shoe":
        col = _mix(nt, col, (0.14, 0.08, 0.08), _band(nt, z, -1.0, 0.013))
        instep = _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", y, -0.055), _band(nt, z, 0.048, 0.060))
        col = _mix(nt, col, (0.84, 0.68, 0.28), instep)
    elif nm == "hair_piece":
        wave = _stripes(nt, _math(nt, "SUBTRACT", z, _math(nt, "MULTIPLY", x, 0.5)), 2 * math.pi / 0.028, 0.28)
        col = _mix(nt, col, (0.58, 0.30, 0.15), _math(nt, "MULTIPLY", wave, 0.55))
        band = _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", y, 0.095), _band(nt, z, 1.480, 1.505))
        col = _mix(nt, col, (0.20, 0.08, 0.04), band)
    elif nm == "cap_kokoshnik":
        ribbon = _band(nt, z, 1.555, 1.580)
        col = _mix(nt, col, (0.14, 0.50, 0.47), ribbon)
    elif nm == "face":
        # під волоссям і чепчиком малюємо основу зачіски на черепі
        under = _math(nt, "MAXIMUM", _math(nt, "GREATER_THAN", z, HEAD_C + 0.056 * HS),
                      _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", y, 0.015), _math(nt, "GREATER_THAN", z, HEAD_C - 0.085 * HS)))
        col = _mix(nt, col, (0.38, 0.16, 0.08), under)
        rouge = None
        for sx in (1, -1):
            rb = _blob(nt, x, y, z, sx * 0.050 * HS, HEAD_C - 0.038 * HS, 0.025 * HS, 0.017 * HS)
            rouge = rb if rouge is None else _math(nt, "MAXIMUM", rouge, rb)
        col = _mix(nt, col, (0.94, 0.48, 0.50), _math(nt, "MULTIPLY", rouge, 0.60))
        shadow = None
        for sx in (1, -1):
            sb = _blob(nt, x, y, z, sx * EYE_X * HS, HEAD_C + (EYE_DZ + 0.012) * HS, 0.017 * HS, 0.007 * HS)
            shadow = sb if shadow is None else _math(nt, "MAXIMUM", shadow, sb)
        col = _mix(nt, col, (0.28, 0.72, 0.70), _math(nt, "MULTIPLY", shadow, 0.80))
        nose = _blob(nt, x, y, z, 0.0, HEAD_C - 0.022 * HS, 0.019 * HS, 0.019 * HS)
        col = _mix(nt, col, (0.92, 0.55, 0.50), _math(nt, "MULTIPLY", nose, 0.40))
    elif nm == "face_eye":
        iris = pupil = None
        for sx in (1, -1):
            cx, cz = sx * EYE_X * HS, HEAD_C + EYE_DZ * HS
            ib = _blob(nt, x, y, z, cx, cz, 0.0078 * HS, 0.0078 * HS)
            pb = _blob(nt, x, y, z, cx, cz, 0.0040 * HS, 0.0040 * HS)
            iris = ib if iris is None else _math(nt, "MAXIMUM", iris, ib)
            pupil = pb if pupil is None else _math(nt, "MAXIMUM", pupil, pb)
        col = _mix(nt, col, (0.28, 0.46, 0.26), iris)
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

# ------------------------------------------------------------------ 3. три слоти: тіло, обличчя, брови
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
hair_idx = {i for i, n in enumerate(names) if n.startswith("face_brow")}
_skirt_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("smock") for vi in p.vertices
                   if obj.data.vertices[vi].co.z < 0.79})
face_idx = {i for i, n in enumerate(names) if n.startswith("face")} - hair_idx
_cap_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("cap") for vi in p.vertices})
_head_acc_v = sorted({vi for p in obj.data.polygons
                      if names[p.material_index].startswith(("hair_piece", "jewelry")) for vi in p.vertices})

obj.data.materials.clear()
obj.data.materials.append(mk("M_%s_Body" % NAME))
obj.data.materials.append(mk("M_%s_Face" % NAME))
obj.data.materials.append(mk("M_%s_Hair" % NAME))
for poly, old in zip(obj.data.polygons, old_idx):
    poly.material_index = 2 if old in hair_idx else 1 if old in face_idx else 0

# ------------------------------------------------------------------ 4. скелет під UE5 Mannequin (Галина: 1.66 м)
HIP_X, HIP_Z, LEG_TILT = 0.100, 0.810, 3.0


def leg_pt(t, s=1):
    a = math.radians(LEG_TILT)
    return (s * (HIP_X + t * math.sin(a)), 0.0, HIP_Z - t * math.cos(a))


def arm_pt(t, s=1):
    a = math.radians(ARM_A)
    return (s * (SH_X + t * math.sin(a)), 0.0, SH_Z - t * math.cos(a))


def side(sfx, s):
    knee, ankle = leg_pt(0.37, s), (s * 0.1387, 0.0, 0.080)
    ball, toe = (s * 0.1387, -0.105, 0.030), (s * 0.1387, -0.165, 0.026)
    sh, el, wr, hd = arm_pt(0, s), arm_pt(0.25, s), arm_pt(ARM_LEN + 0.012, s), arm_pt(0.64, s)
    return [
        ("clavicle" + sfx, "spine_03", (s * 0.036, 0.0, 1.265), sh),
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
    ("pelvis", "root", (0, 0, 0.855), (0, 0, 0.925)),
    ("spine_01", "pelvis", (0, 0, 0.925), (0, 0, 1.025)),
    ("spine_02", "spine_01", (0, 0, 1.020), (0, 0, 1.140)),
    ("spine_03", "spine_02", (0, 0, 1.140), (0, 0, 1.265)),
    ("neck_01", "spine_03", (0, 0, 1.265), (0, 0, 1.355)),
    ("head", "neck_01", (0, 0, 1.355), (0, 0, 1.640)),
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

# ------------------------------------------------------------------ 5. скінінг: Automatic Weights на звареній копії ×10
HEAT_SCALE = 10.0
from mathutils.kdtree import KDTree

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
    _, idx, _ = kd.find(v.co)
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
    for vi in wv_idx:
        kdb.insert(obj.data.vertices[vi].co, vi)
    kdb.balance()
    gname = {g.index: g.name for g in obj.vertex_groups}
    copied = 0
    for v in obj.data.vertices:
        if any(g.weight > 1e-4 for g in v.groups):
            continue
        _, src, dist = kdb.find(v.co)
        if dist > 0.06:
            continue
        for g in obj.data.vertices[src].groups:
            if g.weight > 1e-4:
                obj.vertex_groups[gname[g.group]].add([v.index], g.weight, "REPLACE")
        copied += 1
    print("ACCESSORY weights copied from body:", copied)

    def seg_dist(p, h, t):
        d = t - h
        l2 = d.length_squared
        u = 0.0 if l2 == 0 else max(0.0, min(1.0, (p - h).dot(d) / l2))
        return (p - (h + d * u)).length

    segs = {n: (Vector(h) * K, Vector(t) * K) for n, _, h, t in BONES if n != "root"}
    for v in obj.data.vertices:
        if any(g.weight > 1e-4 for g in v.groups):
            continue
        near = sorted((seg_dist(v.co, *segs[n]), n) for n in segs)[:3]
        tot = sum(1.0 / (d + 1e-4) ** 2 for d, _ in near)
        for d, n in near:
            obj.vertex_groups[n].add([v.index], (1.0 / (d + 1e-4) ** 2) / tot, "REPLACE")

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

# ------------------------------------------------------------------ 5d. аналітичні ваги подолу халата (thigh_l / thigh_r / pelvis)
# Оскільки ноги (legShoe) окремі від SK_Halyna, Bone Heat не дифузує ваги стегон у поділ. Пояс і верх стегон
# (z >= 0.79) лишаються на тулубі, а нижче задаємо плавний градієнт до стегон, щоб спідниця не різалася в Гопаку.
for i in _skirt_v:
    v = obj.data.vertices[i]
    z = v.co.z
    tz = max(0.0, min(1.0, (0.79 - z) / 0.22))
    tz = tz * tz * (3.0 - 2.0 * tz)
    u = max(0.0, min(1.0, (v.co.x + 0.08) / 0.16))
    side_ness = abs(2.0 * u - 1.0)
    leg_tot = tz * (0.58 + 0.24 * side_ness)
    w_l = leg_tot * u
    w_r = leg_tot * (1.0 - u)
    w_pelvis = 1.0 - leg_tot
    for g in list(v.groups):
        obj.vertex_groups[g.group].remove([i])
    if w_l > 1e-4:
        obj.vertex_groups["thigh_l"].add([i], w_l, "REPLACE")
    if w_r > 1e-4:
        obj.vertex_groups["thigh_r"].add([i], w_r, "REPLACE")
    if w_pelvis > 1e-4:
        obj.vertex_groups["pelvis"].add([i], w_pelvis, "REPLACE")
print("SKIRT weights analytically weighted on", len(_skirt_v), "verts")

# ------------------------------------------------------------------ 5e. зачіска-пучок і сережки жорстко на head
if _head_acc_v:
    for _g in obj.vertex_groups:
        if _g.name != "head":
            _g.remove(_head_acc_v)
    obj.vertex_groups["head"].add(_head_acc_v, 1.0, "REPLACE")
    print("HEAD hair & jewelry rigid on head:", len(_head_acc_v), "verts")

# ------------------------------------------------------------------ 5a. кістка білого чепчика (cap: кришка самовара у перцівці й чханні)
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
    print("УВАГА: чепчик (матеріал cap*) не знайдено - кістку cap пропущено")

# ------------------------------------------------------------------ 5c. кістки очей (eye_l, eye_r)
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
_eye_sides = {"eye_l": [i for i in _eye_v if obj.data.vertices[i].co.x > 0],
              "eye_r": [i for i in _eye_v if obj.data.vertices[i].co.x <= 0]}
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

# ------------------------------------------------------------------ 5f. маска очей у кольорі вершин (хрінівка)
_eye_mask = set(_eye_v)
for _a in list(obj.data.color_attributes):
    obj.data.color_attributes.remove(_a)
_ca = obj.data.color_attributes.new("EyeMask", "BYTE_COLOR", "POINT")
for _i, _d in enumerate(_ca.data):
    _d.color = (1.0, 0.0, 0.0, 1.0) if _i in _eye_mask else (0.0, 0.0, 0.0, 1.0)
obj.data.color_attributes.active_color = _ca
print("EYEMASK", len(_eye_mask), "vertices")

# ------------------------------------------------------------------ 6. експорт FBX для UE5
for o in bpy.data.objects:
    o.select_set(o in (obj, rig))
bpy.context.view_layer.objects.active = rig
wanted = dict(
    filepath=FBX, use_selection=True, object_types={"ARMATURE", "MESH"},
    add_leaf_bones=False, use_armature_deform_only=True, bake_anim=False,
    path_mode="COPY", embed_textures=True, mesh_smooth_type="FACE",
    apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", global_scale=1.0,
    axis_forward="-Z", axis_up="Y", primary_bone_axis="Y", secondary_bone_axis="X",
    use_mesh_modifiers=True, use_tspace=True, colors_type="LINEAR",
)
props = set(bpy.ops.export_scene.fbx.get_rna_type().properties.keys())
kwargs = {k: v for k, v in wanted.items() if k in props}
bpy.ops.export_scene.fbx(**kwargs)
print("FBX", FBX, os.path.getsize(FBX), "bytes")

# ------------------------------------------------------------------ 7. анімації (anim_halyna.py поруч зі скриптом)
_here = os.path.dirname(os.path.abspath(__file__ if "__file__" in globals() else sys.argv[sys.argv.index("--python") + 1]))
if os.environ.get("SKIP_ANIMS") == "1":
    print("SKIP_ANIMS=1 - експорт анімацій пропущено")
elif os.path.exists(os.path.join(_here, "anim_halyna.py")):
    sys.path.insert(0, _here)
    import anim_halyna
    actions = anim_halyna.build(rig)
    anim_halyna.export(rig, actions, os.path.dirname(FBX), kwargs)
else:
    print("УВАГА: немає anim_halyna.py поруч зі скриптом - анімації пропущено")
print("RESULT OK")
