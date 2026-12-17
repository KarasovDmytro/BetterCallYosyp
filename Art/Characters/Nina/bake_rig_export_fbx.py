"""
Blender 5.x, фонова збірка тітки Ніни: UV, дрібні деталі в текстуру, запікання Base Color в атлас, ригінг під UE5
Mannequin, ваги (м'який поділ халата, як спідниця Параски), кістки зачіски (cap) і очей (eye_l, eye_r), експорт FBX,
анімації (anim_nina.py поруч). Шаблон — Art/Characters/Stepan/bake_rig_export_fbx.py.

Запуск (PowerShell, з папки Art/Characters/Nina):
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Nina.glb T_Nina_BaseColor.png SK_Nina.fbx

Аргументи після `--`: вхідний GLB, вихідний PNG (атлас 1024), вихідний FBX (анімації A_Nina_*.fbx лягають поруч).
Система координат як у Sculta: Z угору, обличчям до -Y, 1 одиниця = 1 м. Ліва сторона персонажа (_l) = +X.
"""
import sys, os, math, bpy
from mathutils import Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import apply_clay_sculpt  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(argv) < 3:
    raise SystemExit("Потрібно 3 аргументи: GLB PNG FBX")
GLB, PNG, FBX = [os.path.abspath(a) for a in argv[:3]]
NAME = "Nina"
HEIGHT = 1.60
SIZE = 1024
K = 1.0                   # масштаб fin() з Nina.sculta (H / TOP у gen_nina.py)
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
obj.name = "SK_" + NAME; obj.data.name = "SK_%s_mesh" % NAME
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in list(bpy.data.objects):
    if o is not obj:
        bpy.data.objects.remove(o)
dims = obj.dimensions
print("DIMS", tuple(round(v, 3) for v in dims))
assert abs(dims.z - HEIGHT) < 0.02, "Висота не %.2f м: %.3f" % (HEIGHT, dims.z)
print("TRIS", sum(len(p.vertices) - 2 for p in obj.data.polygons))
apply_clay_sculpt(obj, 1.432 * K, amp=0.0011, seed=6)

def mat_name(poly):
    m = obj.material_slots[poly.material_index].material
    return m.name if m else ""

# UV: розгортка Sculta може класти острови один на одного (у Параски хвости хустки запікалися кольором блузки),
# тож атлас розгортає Blender (Smart UV Project) — без перекриттів.
bpy.ops.object.select_all(action="DESELECT")
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.004, area_weight=0.0, correct_aspect=True, scale_to_bounds=True)
bpy.ops.object.mode_set(mode="OBJECT")
print("UV smart_project, islands packed")

# ------------------------------------------------------------------ 1b. дрібні деталі в текстуру (K28, K30)
# Деталі проєктуються в шейдері за координатами об'єкта (метри, Z угору, обличчям до -Y) і запікаються в атлас.
# Ніна: квіточки на халаті, планка з ґудзиками, накладні кишені, біла облямівка подолу; в'язка кофта з манжетами;
# хутро на капцях; кучері хімзавивки; рум'янець, блакитні тіні, родимка; сіро-блакитні зіниці на окремих білках очей.
HEAD_C = 1.432 * K                                # центр голови після збільшення (HEAD_Z у gen_nina.py)
HS = 1.12                                         # HEAD_S у gen_nina.py: відступи на голові множимо на нього
EYE_X, EYE_DZ = 0.036, 0.012                      # центр ока в кресленні відносно HEAD_C (gen_nina.py)
SH_X, SH_Z, ARM_A, ARM_LEN = 0.218, 1.235, 38.0, 0.50   # плечовий суглоб і рука (gen_nina.py)

def _math(nt, op, a, b=None):
    n = nt.nodes.new("ShaderNodeMath"); n.operation = op
    for i, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]

def _mix(nt, base, col, fac):
    n = nt.nodes.new("ShaderNodeMix"); n.data_type = "RGBA"; n.blend_type = "MIX"
    nt.links.new(fac, n.inputs["Factor"])
    for name, v in (("A", base), ("B", col)):
        sock = [i for i in n.inputs if i.name == name and i.type == "RGBA"][0]
        if isinstance(v, tuple):
            sock.default_value = (*v[:3], 1.0)
        else:
            nt.links.new(v, sock)
    return [o for o in n.outputs if o.name == "Result" and o.type == "RGBA"][0]

def _band(nt, val, lo, hi):
    return _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", val, lo), _math(nt, "LESS_THAN", val, hi))

def _stripes(nt, val, freq, width):
    """1 там, де sin(val*freq) > 1-width (тонкі смужки), інакше 0."""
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
    theta = _math(nt, "ARCTAN2", x, _math(nt, "MULTIPLY", y, -1.0))     # кут навколо тіла, 0 = спереду
    col = base
    nm = m.name.split(".")[0]
    front = _math(nt, "LESS_THAN", y, 0.0)
    ax = _math(nt, "ABSOLUTE", x)
    if nm == "robe":
        # халат у квіточку: рожеві квіти з жовтою серединкою й білі цяточки на синьому, планка з ґудзиками спереду,
        # накладні кишені на стегнах, біла облямівка подолу
        # квітка — гратка куль у просторі об'єкта (добуток синусів по x, y, z): на будь-якій поверхні круглі плями
        F = 2 * math.pi / 0.085
        def _lat(dx, dy, dz):
            sx = _math(nt, "SINE", _math(nt, "MULTIPLY", _math(nt, "ADD", x, dx), F))
            sy = _math(nt, "SINE", _math(nt, "MULTIPLY", _math(nt, "ADD", y, dy), F))
            sz = _math(nt, "SINE", _math(nt, "MULTIPLY", _math(nt, "ADD", z, dz), F))
            return _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", sx, sy), sz)
        fl = _lat(0.0, 0.0, 0.0)
        col = _mix(nt, col, (0.92, 0.56, 0.68), _math(nt, "GREATER_THAN", fl, 0.42))
        col = _mix(nt, col, (0.98, 0.84, 0.30), _math(nt, "GREATER_THAN", fl, 0.80))
        dots = _lat(0.0425, 0.0425, 0.0425)
        col = _mix(nt, col, (0.92, 0.94, 0.96), _math(nt, "GREATER_THAN", dots, 0.70))
        placket = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _math(nt, "LESS_THAN", ax, 0.010)), _band(nt, z, 0.45, 1.25))
        col = _mix(nt, col, (0.22, 0.32, 0.56), placket)
        btn = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", placket, _math(nt, "LESS_THAN", ax, 0.008)), _stripes(nt, z, 2 * math.pi / 0.090, 0.10))
        col = _mix(nt, col, (0.95, 0.93, 0.88), btn)
        pocket = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, ax, 0.070, 0.170)), _band(nt, z, 0.66, 0.78))
        col = _mix(nt, col, (0.26, 0.37, 0.62), _math(nt, "MULTIPLY", pocket, 0.6))
        ptrim = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _band(nt, ax, 0.070, 0.170)), _band(nt, z, 0.770, 0.782))
        col = _mix(nt, col, (0.95, 0.93, 0.88), ptrim)
        col = _mix(nt, col, (0.95, 0.93, 0.88), _math(nt, "LESS_THAN", z, 0.458))
    elif nm == "collar":
        # мереживний край комірця: дрібні зубчики
        col = _mix(nt, col, (0.80, 0.78, 0.72), _math(nt, "MULTIPLY", _stripes(nt, theta, 60.0, 0.3), _math(nt, "LESS_THAN", z, 1.262)))
    elif nm == "cardigan":
        # в'язка кофта: дрібний рубчик і темніші манжети біля зап'ястя
        ux, uz = math.sin(math.radians(ARM_A)), -math.cos(math.radians(ARM_A))
        along = _math(nt, "ADD", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", ax, SH_X), ux), _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", z, SH_Z), uz))
        col = _mix(nt, col, (0.60, 0.44, 0.16), _math(nt, "MULTIPLY", _stripes(nt, along, 2 * math.pi / 0.010, 0.35), 0.6))
        col = _mix(nt, col, (0.56, 0.40, 0.14), _math(nt, "GREATER_THAN", along, ARM_LEN - 0.040))
    elif nm == "slippers":
        # капці: пухнасте світле хутро по верху, темна підошва
        col = _mix(nt, col, (0.93, 0.88, 0.80), _band(nt, z, 0.048, 0.080))
        col = _mix(nt, col, (0.16, 0.10, 0.08), _band(nt, z, -1.0, 0.012))
    elif nm == "capperm":
        # кучері: темніші завитки й світліші відблиски
        curl = _math(nt, "MULTIPLY", _math(nt, "SINE", _math(nt, "MULTIPLY", _math(nt, "ADD", x, y), 2 * math.pi / 0.022)),
                     _math(nt, "SINE", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", z, y), 2 * math.pi / 0.022)))
        col = _mix(nt, col, (0.30, 0.10, 0.25), _math(nt, "GREATER_THAN", curl, 0.45))
        col = _mix(nt, col, (0.62, 0.32, 0.52), _math(nt, "LESS_THAN", curl, -0.70))
    elif nm == "face":
        # рум'янець на щоках, блакитні тіні на повіках, рожевий кінчик носа, родимка біля губ, зморшки на лобі;
        # під хімзавивкою — її ж волосся (у перцівці зачіска злітає кришкою, і голова не мусить світити лисиною)
        under = _math(nt, "MAXIMUM", _math(nt, "GREATER_THAN", z, HEAD_C + 0.058 * HS),
                      _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", y, 0.010), _math(nt, "GREATER_THAN", z, HEAD_C - 0.080 * HS)))
        col = _mix(nt, col, (0.36, 0.13, 0.30), under)
        rouge = None
        for sx in (1, -1):
            rb = _blob(nt, x, y, z, sx * 0.052 * HS, HEAD_C - 0.040 * HS, 0.026 * HS, 0.018 * HS)
            rouge = rb if rouge is None else _math(nt, "MAXIMUM", rouge, rb)
        col = _mix(nt, col, (0.92, 0.48, 0.50), _math(nt, "MULTIPLY", rouge, 0.65))
        shadow = None
        for sx in (1, -1):
            sb = _blob(nt, x, y, z, sx * EYE_X * HS, HEAD_C + (EYE_DZ + 0.012) * HS, 0.017 * HS, 0.007 * HS)
            shadow = sb if shadow is None else _math(nt, "MAXIMUM", shadow, sb)
        col = _mix(nt, col, (0.44, 0.62, 0.86), _math(nt, "MULTIPLY", shadow, 0.8))
        nose = _blob(nt, x, y, z, 0.0, HEAD_C - 0.024 * HS, 0.020 * HS, 0.020 * HS)
        col = _mix(nt, col, (0.90, 0.52, 0.48), _math(nt, "MULTIPLY", nose, 0.45))
        col = _mix(nt, col, (0.30, 0.16, 0.12), _blob(nt, x, y, z, -0.030 * HS, HEAD_C - 0.062 * HS, 0.0045 * HS, 0.0045 * HS))
        brow_zone = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", front, _math(nt, "LESS_THAN", ax, 0.045 * HS)),
                          _band(nt, z, HEAD_C + 0.058 * HS, HEAD_C + 0.085 * HS))
        col = _mix(nt, col, (0.76, 0.54, 0.46), _math(nt, "MULTIPLY", brow_zone, _stripes(nt, z, 2 * math.pi / (0.011 * HS), 0.12)))
    elif nm == "face_eye":
        # сіро-блакитні райдужки й зіниці спереду білків (параметр EyeRed червонить білки в UE)
        iris = pupil = None
        for sx in (1, -1):
            cx, cz = sx * EYE_X * HS, HEAD_C + EYE_DZ * HS
            ib = _blob(nt, x, y, z, cx, cz, 0.0078 * HS, 0.0078 * HS)
            pb = _blob(nt, x, y, z, cx, cz, 0.0040 * HS, 0.0040 * HS)
            iris = ib if iris is None else _math(nt, "MAXIMUM", iris, ib)
            pupil = pb if pupil is None else _math(nt, "MAXIMUM", pupil, pb)
        col = _mix(nt, col, (0.36, 0.48, 0.58), iris)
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

# ------------------------------------------------------------------ 3. три слоти: тіло, обличчя (мат. face*), брови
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
# вершини білків очей (окремі шматки меша) — для кісток eye_l/eye_r у кроці 5c (поки ще видно вихідні матеріали)
_eye_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("face_eye") for vi in p.vertices})
# брови — окремий слот M_<Name>_Hair (параметр Soot: обпалені перцівкою)
hair_idx = {i for i, n in enumerate(names) if n.startswith("face_brow")}
# поділ халата: вершини матеріалу robe нижче талії — м'які ваги (крок 5d)
_skirt_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("robe") for vi in p.vertices
                   if obj.data.vertices[vi].co.z < 0.80})
face_idx = {i for i, n in enumerate(names) if n.startswith("face")} - hair_idx
_cap_v = sorted({vi for p in obj.data.polygons if names[p.material_index].startswith("cap") for vi in p.vertices})
obj.data.materials.clear()
obj.data.materials.append(mk("M_%s_Body" % NAME))
obj.data.materials.append(mk("M_%s_Face" % NAME))
obj.data.materials.append(mk("M_%s_Hair" % NAME))
for poly, old in zip(obj.data.polygons, old_idx):
    poly.material_index = 2 if old in hair_idx else 1 if old in face_idx else 0

# ------------------------------------------------------------------ 4. скелет під UE5 Mannequin (Ніна: 1.60 м)
# Числа суглобів — з gen_nina.py (HIP, LEG_TILT, SHOULDER, ARM_A, ARM_LEN), у кресленні; K переводить у метри.
HIP_X, HIP_Z, LEG_TILT = 0.098, 0.77, 3.0

def leg_pt(t, s=1):
    a = math.radians(LEG_TILT)
    return (s * (HIP_X + t * math.sin(a)), 0.0, HIP_Z - t * math.cos(a))
def arm_pt(t, s=1):
    a = math.radians(ARM_A)
    return (s * (SH_X + t * math.sin(a)), 0.0, SH_Z - t * math.cos(a))

def side(sfx, s):
    knee, ankle = leg_pt(0.34, s), (s * 0.135, 0.0, 0.080)
    ball, toe = (s * 0.135, -0.105, 0.032), (s * 0.135, -0.165, 0.028)
    sh, el, wr, hd = arm_pt(0, s), arm_pt(0.245, s), arm_pt(ARM_LEN + 0.012, s), arm_pt(0.62, s)
    return [
        ("clavicle" + sfx, "spine_03", (s * 0.036, 0.0, 1.215), sh),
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
    ("pelvis", "root", (0, 0, 0.79), (0, 0, 0.87)),
    ("spine_01", "pelvis", (0, 0, 0.87), (0, 0, 0.98)),
    ("spine_02", "spine_01", (0, 0, 0.98), (0, 0, 1.09)),
    ("spine_03", "spine_02", (0, 0, 1.09), (0, 0, 1.215)),
    ("neck_01", "spine_03", (0, 0, 1.215), (0, 0, 1.31)),
    ("head", "neck_01", (0, 0, 1.31), (0, 0, 1.60)),
] + side("_l", 1) + side("_r", -1)

arm_data = bpy.data.armatures.new("SK_%s_Armature" % NAME)
# Об'єкт скелета саме "Armature": інакше FBX-імпортер UE додає його як зайву кореневу кістку над root.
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
    for d in (Vector((1,0,0)), Vector((-1,0,0)), Vector((0,1,0)), Vector((0,-1,0)), Vector((0,0,1)), Vector((0,0,-1))):
        hit, loc, nrm, _ = obj.ray_cast(p, d)
        votes += 1 if hit and nrm.dot(d) > 0 else 0
    return votes >= 4
outside = [b.name for b in arm_data.bones if b.name != "root" and not _inside(b.head_local)]
print("JOINTS inside mesh:", len(arm_data.bones) - 1 - len(outside), "of", len(arm_data.bones) - 1, "outside:", outside)

# ------------------------------------------------------------------ 5. скінінг: Automatic Weights (як у Сані)
HEAT_SCALE = 10.0
from mathutils.kdtree import KDTree
tmp = obj.copy(); tmp.data = obj.data.copy(); tmp.name = "_weld_tmp"
bpy.context.collection.objects.link(tmp)
bpy.ops.object.select_all(action="DESELECT")
tmp.select_set(True)
bpy.context.view_layer.objects.active = tmp
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.remove_doubles(threshold=1e-5)
bpy.ops.object.mode_set(mode="OBJECT")
print("WELD verts", len(obj.data.vertices), "->", len(tmp.data.vertices))
rig_tmp = rig.copy(); rig_tmp.data = rig.data.copy(); rig_tmp.name = "_heat_rig_tmp"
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
    # Лямки й ґудзики лямок — окремі шматки меша, Bone Heat їх не бачить. Вони беруть ваги
    # найближчої зваженої вершини тіла: лямка йде за грудьми й плечем.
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
    def seg_dist(p, h, t):
        d = t - h; l2 = d.length_squared
        u = 0.0 if l2 == 0 else max(0.0, min(1.0, (p - h).dot(d) / l2))
        return (p - (h + d * u)).length
    segs = {n: (Vector(h) * K, Vector(t) * K) for n, p, h, t in BONES if n != "root"}
    for v in obj.data.vertices:
        if any(g.weight > 1e-4 for g in v.groups):
            continue
        near = sorted((seg_dist(v.co, *segs[n]), n) for n in segs)[:3]
        tot = sum(1.0 / (d + 1e-4) ** 2 for d, _ in near)
        for d, n in near:
            obj.vertex_groups[n].add([v.index], (1.0 / (d + 1e-4) ** 2) / tot, "REPLACE")
bpy.data.objects.remove(tmp)
_ad = rig_tmp.data; bpy.data.objects.remove(rig_tmp); bpy.data.armatures.remove(_ad)


obj.parent = rig
obj.parent_type = "OBJECT"
obj.matrix_parent_inverse = rig.matrix_world.inverted()
mod = obj.modifiers.new("Armature", "ARMATURE")
mod.object = rig
left = [v.index for v in obj.data.vertices if not any(g.weight > 1e-4 for g in v.groups)]
print("VERTEX_GROUPS", len(obj.vertex_groups), "вершин без ваг:", len(left))
assert not left, "Є вершини без ваг"

# ------------------------------------------------------------------ 5d. м'який поділ халата (як спідниця Параски)
# Bone Heat чіпляє поділ до стегон, і між ногами тканина рвалася б. Тож ноги впливають слабше, решту бере таз.
SKIRT_LEG = 0.5
for i in _skirt_v:
    v = obj.data.vertices[i]
    cur = {obj.vertex_groups[g.group].name: g.weight for g in v.groups}
    tot = sum(cur.values()) or 1.0
    cur = {k: wv / tot for k, wv in cur.items()}
    new, to_pelvis = {}, 0.0
    for sfx in ("_l", "_r"):
        legw = sum(cur.get(b + sfx, 0.0) for b in ("thigh", "calf", "foot", "ball"))
        if legw > 0:
            new["thigh" + sfx] = SKIRT_LEG * legw
            to_pelvis += (1.0 - SKIRT_LEG) * legw
    for k, wv in cur.items():
        if not any(k.startswith(b) for b in ("thigh", "calf", "foot", "ball")):
            new[k] = new.get(k, 0.0) + wv
    new["pelvis"] = new.get("pelvis", 0.0) + to_pelvis
    for g in list(v.groups):
        obj.vertex_groups[g.group].remove([i])
    for k, wv in new.items():
        if wv > 1e-4:
            obj.vertex_groups[k].add([i], wv, "REPLACE")
print("SKIRT weights softened on", len(_skirt_v), "verts")

# ------------------------------------------------------------------ 5a. кістка зачіски (кришка самовара, перцівка) (кришка самовара, перцівка)
# Хімзавивка (матеріал capperm) повністю на окремій кістці cap, дочірній head: анімація Boil (Shared/fire_anims.py)
# підкидає її, як кришку, решта анімацій лишає в спокої. Додається після ваг, тож Bone Heat її не бачить.
if _cap_v:
    _cc = [obj.data.vertices[i].co for i in _cap_v]
    _cx = sum(c.x for c in _cc) / len(_cc); _cy = sum(c.y for c in _cc) / len(_cc)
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
    print("УВАГА: зачіски (матеріал capperm) не знайдено - кістку cap пропущено")

# ------------------------------------------------------------------ 5c. кістки очей (хрінівка: «очі на лоба»)
# Білки очей — окремі шматки меша, кожен повністю на своїй кістці eye_l / eye_r (дочірні head, голова в центрі ока,
# хвіст дивиться вперед). Анімація RedEyes (anim_nina.py) вирячує їх масштабом і висуває вперед.
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
_eye_sides = {"eye_l": [i for i in _eye_v if obj.data.vertices[i].co.x > 0], "eye_r": [i for i in _eye_v if obj.data.vertices[i].co.x <= 0]}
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

# ------------------------------------------------------------------ 5b. сантиметри для UE5 (як у Сані)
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

# ------------------------------------------------------------------ 5d. маска очей у кольорі вершин (хрінівка)
# R = 1 на всіх вершинах очей (білок, райдужка, зіниця), решта 0: матеріал обличчя в UE червонить за нею все око (EyeRed).
_eye_mask = set(_eye_v)  # зібрано до злиття слотів матеріалів (розділ 5c бере ті самі індекси)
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
print("FBX опції, яких немає в цій версії Blender:", sorted(set(wanted) - set(kwargs)))
bpy.ops.export_scene.fbx(**kwargs)
print("FBX", FBX, os.path.getsize(FBX), "bytes")

# ------------------------------------------------------------------ 7. анімації (anim_nina.py поруч зі скриптом)
_here = os.path.dirname(os.path.abspath(__file__ if "__file__" in globals() else sys.argv[sys.argv.index("--python") + 1]))
if os.environ.get("SKIP_ANIMS") == "1":
    print("SKIP_ANIMS=1 - експорт анімацій пропущено")
elif os.path.exists(os.path.join(_here, "anim_nina.py")):
    sys.path.insert(0, _here)
    import anim_nina
    actions = anim_nina.build(rig)
    anim_nina.export(rig, actions, os.path.dirname(FBX), kwargs)
else:
    print("УВАГА: немає anim_nina.py поруч зі скриптом - анімації пропущено")
print("RESULT OK")
