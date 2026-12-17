"""
Blender 5.x, фонова збірка баби Параски: доводка форми (складки спідниці), запікання Base Color в атлас,
ригінг під UE5 Mannequin, м'які ваги спідниці, експорт FBX, анімації (anim_paraska.py поруч).
Шаблон — Art/Characters/Sanya/bake_rig_export_fbx.py; відмінності позначено «Параска».

Запуск (PowerShell, з папки Art/Characters/Paraska):
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Paraska.glb T_Paraska_BaseColor.png SK_Paraska.fbx

Аргументи після `--`: вхідний GLB, вихідний PNG (атлас 1024), вихідний FBX (анімації A_Paraska_*.fbx лягають поруч).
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
NAME = "Paraska"
HEIGHT = 1.55
SIZE = 1024
K = 1.55 / 1.552          # масштаб fin() з Paraska.sculta (TOP у gen_paraska.py)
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
apply_clay_sculpt(obj, 1.384 * K, amp=0.0011, seed=8)

def mat_name(poly):
    m = obj.material_slots[poly.material_index].material
    return m.name if m else ""

# ------------------------------------------------------------------ 1a. Параска: доводка форми в Blender (гібрид)
# Складки спідниці й фартуха: радіальний зсув вершин за кутом навколо осі тіла, що росте до низу.
# Sculta дає гладкий конус; складки роблять силует «тканинним», не додаючи жодного трикутника.
FOLDS = 9                  # складок по колу
FOLD_AMP = 0.011           # м, на подолі
FOLD_TOP, FOLD_HEM = 0.66, 0.30
cloth_verts = set()
for p in obj.data.polygons:
    if mat_name(p).split(".")[0] in ("skirt", "apron"):
        cloth_verts.update(p.vertices)
for i in cloth_verts:
    v = obj.data.vertices[i]
    x, y, z = v.co
    if z > FOLD_TOP:
        continue
    f = min(1.0, (FOLD_TOP - z) / (FOLD_TOP - FOLD_HEM)) ** 1.5
    th = math.atan2(x, -y)
    r = math.hypot(x, y)
    if r < 1e-4:
        continue
    d = FOLD_AMP * f * math.sin(FOLDS * th + 0.6)
    v.co.x += x / r * d
    v.co.y += y / r * d
print("FOLDS on", len(cloth_verts), "cloth verts")

# UV: розгортка Sculta (unwrap) у Параски клала острови кофти й хустки один на одного, і при запіканні
# хвости хустки ставали кольору блузки. Тож атлас розгортає Blender (Smart UV Project) — без перекриттів.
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
# Українське: плахта, рушниковий орнамент на фартусі, вишиванка в розрізі кофти, хустка з трояндами й каймою, крайка.
HEAD_C = 1.384 * K                                # центр голови після збільшення (HEAD_Z у gen_paraska.py)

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
    if nm == "skirt":
        # плахта: шахівниця червоних і темно-зелених клітин, у кожній — вохристий ромб із жовтим осердям,
        # чорні лінії між клітинами, темний поділ
        u = _math(nt, "MULTIPLY", theta, 16.0 / (2 * math.pi))          # 16 клітин по колу
        v = _math(nt, "DIVIDE", z, 0.085)
        chk = _math(nt, "FLOORED_MODULO", _math(nt, "ADD", _math(nt, "FLOOR", u), _math(nt, "FLOOR", v)), 2.0)
        col = _mix(nt, (0.55, 0.06, 0.05), (0.07, 0.17, 0.10), chk)
        fu = _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", _math(nt, "FRACT", u), 0.5))
        fv = _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", _math(nt, "FRACT", v), 0.5))
        d = _math(nt, "ADD", fu, fv)
        col = _mix(nt, col, (0.85, 0.55, 0.12), _band(nt, d, 0.27, 0.35))
        col = _mix(nt, col, (0.95, 0.80, 0.25), _math(nt, "LESS_THAN", d, 0.10))
        col = _mix(nt, col, (0.03, 0.03, 0.03), _math(nt, "GREATER_THAN", _math(nt, "MAXIMUM", fu, fv), 0.465))
        col = _mix(nt, col, (0.05, 0.03, 0.02), _band(nt, z, 0.0, 0.325 * K))
    elif nm == "apron":
        # рушниковий орнамент над подолом: ланцюжок червоних ромбів із чорним осердям між двома парами ліній,
        # і тонка червоно-чорна смуга вище
        u = _math(nt, "DIVIDE", x, 0.045)
        fu = _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", _math(nt, "FRACT", u), 0.5))
        fv = _math(nt, "ABSOLUTE", _math(nt, "DIVIDE", _math(nt, "SUBTRACT", z, 0.425), 0.045))
        d = _math(nt, "ADD", fu, fv)
        inband = _band(nt, z, 0.395, 0.455)
        col = _mix(nt, col, (0.62, 0.05, 0.05), _math(nt, "MULTIPLY", inband, _math(nt, "LESS_THAN", d, 0.50)))
        col = _mix(nt, col, (0.05, 0.03, 0.03), _math(nt, "MULTIPLY", inband, _math(nt, "LESS_THAN", d, 0.24)))
        col = _mix(nt, col, (0.62, 0.05, 0.05), _math(nt, "MULTIPLY", inband, _math(nt, "LESS_THAN", d, 0.09)))
        lines = None
        for lo, hi in ((0.384, 0.390), (0.460, 0.466), (0.588, 0.594)):
            b = _band(nt, z, lo, hi)
            lines = b if lines is None else _math(nt, "MAXIMUM", lines, b)
        col = _mix(nt, col, (0.62, 0.05, 0.05), lines)
        dots = _math(nt, "MULTIPLY", _band(nt, z, 0.597, 0.606), _stripes(nt, x, 170.0, 0.35))
        col = _mix(nt, col, (0.05, 0.03, 0.03), dots)
    elif nm == "cardigan":
        # вишиванка в розрізі кофти: біле полотно, по центру — червоно-чорна вишивка ромбами (пазуха),
        # по боках тонкі червоні смужки; темніші краї розрізу, ґудзики
        front = _math(nt, "LESS_THAN", y, 0.0)
        ax = _math(nt, "ABSOLUTE", x)
        shirt = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", ax, 0.050), _band(nt, z, 0.98, 1.30)), front)
        col = _mix(nt, col, (0.93, 0.91, 0.86), shirt)
        v = _math(nt, "DIVIDE", z, 0.032)
        fv = _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", _math(nt, "FRACT", v), 0.5))
        d = _math(nt, "ADD", fv, _math(nt, "DIVIDE", ax, 0.032))
        emb = _math(nt, "MULTIPLY", shirt, _math(nt, "LESS_THAN", ax, 0.024))
        col = _mix(nt, col, (0.68, 0.04, 0.04), _math(nt, "MULTIPLY", emb, _math(nt, "LESS_THAN", d, 0.62)))
        col = _mix(nt, col, (0.04, 0.03, 0.03), _math(nt, "MULTIPLY", emb, _math(nt, "LESS_THAN", d, 0.30)))
        side = _math(nt, "MULTIPLY", shirt, _band(nt, ax, 0.031, 0.037))
        col = _mix(nt, col, (0.68, 0.04, 0.04), side)
        edge = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _band(nt, ax, 0.050, 0.062), _band(nt, z, 0.70, 1.30)), front)
        col = _mix(nt, col, (0.30, 0.17, 0.08), edge)
        btn = None
        for bz in (0.92, 1.00, 1.08):
            bb = _blob(nt, x, y, z, -0.078, bz, 0.010, 0.010)
            btn = bb if btn is None else _math(nt, "MAXIMUM", btn, bb)
        col = _mix(nt, col, (0.18, 0.10, 0.05), btn)
    elif nm == "scarf":
        # хустка з трояндами: на червоному тлі великі бордові троянди з рожевою серединою й темним осердям,
        # зелене листя; на хвості ззаду — темна кайма з жовтою смужкою й бахромою по краю
        def voro(scale, offset):
            vm = nt.nodes.new("ShaderNodeVectorMath"); vm.operation = "ADD"
            nt.links.new(tc.outputs["Object"], vm.inputs[0]); vm.inputs[1].default_value = offset
            vo = nt.nodes.new("ShaderNodeTexVoronoi"); vo.inputs["Scale"].default_value = scale
            nt.links.new(vm.outputs[0], vo.inputs["Vector"])
            return vo.outputs["Distance"]
        rd = voro(13.0, (0.0, 0.0, 0.0))
        ld = voro(13.0, (0.031, 0.047, 0.023))
        leaf = _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", ld, 0.20), _math(nt, "GREATER_THAN", rd, 0.30))
        col = _mix(nt, col, (0.12, 0.40, 0.12), leaf)
        col = _mix(nt, col, (0.36, 0.02, 0.05), _math(nt, "LESS_THAN", rd, 0.30))
        col = _mix(nt, col, (0.92, 0.42, 0.48), _math(nt, "LESS_THAN", rd, 0.19))
        col = _mix(nt, col, (0.50, 0.04, 0.08), _math(nt, "LESS_THAN", rd, 0.07))
        # кайма вздовж двох нижніх країв трикутного хвоста (відстань до лінії від вершини (0, 1.02) до (0.26, 1.33))
        back = _math(nt, "GREATER_THAN", y, 0.02)
        dk = _math(nt, "SUBTRACT", _math(nt, "MULTIPLY", _math(nt, "ABSOLUTE", x), 0.766), _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", z, 1.02 * K), 0.643))
        low = _math(nt, "LESS_THAN", z, 1.30 * K)
        border = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", back, low), _math(nt, "GREATER_THAN", dk, -0.034))
        col = _mix(nt, col, (0.06, 0.04, 0.04), border)
        col = _mix(nt, col, (0.90, 0.68, 0.15), _math(nt, "MULTIPLY", border, _band(nt, dk, -0.026, -0.020)))
        fringe = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", border, _math(nt, "GREATER_THAN", dk, -0.010)), _stripes(nt, z, 420.0, 0.6))
        col = _mix(nt, col, (0.62, 0.08, 0.06), fringe)
    elif nm == "belt":
        # крайка: дві жовті смужки й чорні рисочки між ними
        st = _math(nt, "MAXIMUM", _band(nt, z, 0.806, 0.811), _band(nt, z, 0.849, 0.854))
        col = _mix(nt, col, (0.92, 0.70, 0.15), _math(nt, "MULTIPLY", st, _math(nt, "LESS_THAN", z, 0.87)))
        dash = _math(nt, "MULTIPLY", _band(nt, z, 0.826, 0.834), _stripes(nt, theta, 60.0, 0.5))
        col = _mix(nt, col, (0.05, 0.03, 0.03), dash)
    elif nm == "face":
        # рум'янець, сиве волосся під хусткою над лобом, зморшки біля очей
        blush = None
        for sx in (1, -1):
            bb = _blob(nt, x, y, z, sx * 0.058, HEAD_C - 0.047, 0.030, 0.022)
            blush = bb if blush is None else _math(nt, "MAXIMUM", blush, bb)
        col = _mix(nt, col, (0.86, 0.42, 0.38), _math(nt, "MULTIPLY", blush, 0.7))
        col = _mix(nt, col, (0.80, 0.79, 0.77), _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", z, HEAD_C + 0.066), _math(nt, "LESS_THAN", y, 0.0)))
        wr = _math(nt, "MULTIPLY", _band(nt, z, HEAD_C + 0.072 - 0.008, HEAD_C + 0.072 - 0.005), _math(nt, "LESS_THAN", _math(nt, "ABSOLUTE", x), 0.05))
        col = _mix(nt, col, (0.62, 0.42, 0.34), wr)
    elif nm == "boots":
        col = _mix(nt, col, (0.07, 0.05, 0.04), _band(nt, z, -1.0, 0.018))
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

# ------------------------------------------------------------------ 3. два слоти: тіло і обличчя (мат. face*)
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
face_idx = {i for i, n in enumerate(names) if n.startswith("face")}
skirt_idx = {i for i, n in enumerate(names) if n.split(".")[0] in ("skirt", "apron")}
skirt_polys = [p.index for p, old in zip(obj.data.polygons, old_idx) if old in skirt_idx]
obj.data.materials.clear()
obj.data.materials.append(mk("M_%s_Body" % NAME))
obj.data.materials.append(mk("M_%s_Face" % NAME))
for poly, old in zip(obj.data.polygons, old_idx):
    poly.material_index = 1 if old in face_idx else 0

# ------------------------------------------------------------------ 4. скелет під UE5 Mannequin (Параска: 1.55 м)
# Числа суглобів — з gen_paraska.py (HIP, LEG_TILT, SHOULDER, ARM_A, ARM_LEN), у кресленні; K переводить у метри.
HIP_X, HIP_Z, LEG_TILT = 0.090, 0.76, 3.0
SH_X, SH_Z, ARM_A, ARM_LEN = 0.205, 1.19, 38.0, 0.47

def leg_pt(t, s=1):
    a = math.radians(LEG_TILT)
    return (s * (HIP_X + t * math.sin(a)), 0.0, HIP_Z - t * math.cos(a))
def arm_pt(t, s=1):
    a = math.radians(ARM_A)
    return (s * (SH_X + t * math.sin(a)), 0.0, SH_Z - t * math.cos(a))

def side(sfx, s):
    knee, ankle = leg_pt(0.34, s), (s * 0.120, 0.0, 0.085)
    ball, toe = (s * 0.118, -0.100, 0.035), (s * 0.118, -0.150, 0.030)
    sh, el, wr, hd = arm_pt(0, s), arm_pt(0.24, s), arm_pt(ARM_LEN, s), arm_pt(0.60, s)
    return [
        ("clavicle" + sfx, "spine_03", (s * 0.035, 0.0, 1.17), sh),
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
    ("pelvis", "root", (0, 0, 0.79), (0, 0, 0.86)),
    ("spine_01", "pelvis", (0, 0, 0.86), (0, 0, 0.96)),
    ("spine_02", "spine_01", (0, 0, 0.96), (0, 0, 1.06)),
    ("spine_03", "spine_02", (0, 0, 1.06), (0, 0, 1.17)),
    ("neck_01", "spine_03", (0, 0, 1.17), (0, 0, 1.26)),
    ("head", "neck_01", (0, 0, 1.26), (0, 0, 1.55)),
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
    # Прикраси (намисто, крайка, манжети) — окремі шматки меша, Bone Heat їх не бачить. Вони беруть ваги
    # найближчої зваженої вершини тіла: намисто йде за грудьми, манжети — за передпліччям.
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

# 5a. Параска: м'які ваги довгої спідниці й фартуха. Bone Heat чіпляє подол до гомілок, і між ногами тканина
# рвалася б. Тож ноги в спідниці впливають слабше, а решту бере таз: подол лише злегка йде за стегнами.
SKIRT_LEG = 0.45                       # частка впливу ніг, що лишається тканині
skirt_v = set()
for pi in skirt_polys:
    skirt_v.update(obj.data.polygons[pi].vertices)
gidx = {g.name: g.index for g in obj.vertex_groups}
for i in skirt_v:
    v = obj.data.vertices[i]
    cur = {obj.vertex_groups[g.group].name: g.weight for g in v.groups}
    tot = sum(cur.values()) or 1.0
    cur = {k: w / tot for k, w in cur.items()}
    new = {}
    to_pelvis = 0.0
    for sfx in ("_l", "_r"):
        leg = sum(cur.get(b + sfx, 0.0) for b in ("thigh", "calf", "foot", "ball"))
        if leg > 0:
            new["thigh" + sfx] = SKIRT_LEG * leg
            to_pelvis += (1.0 - SKIRT_LEG) * leg
    for k, wv in cur.items():
        if not any(k.startswith(b) for b in ("thigh", "calf", "foot", "ball")):
            new[k] = new.get(k, 0.0) + wv
    new["pelvis"] = new.get("pelvis", 0.0) + to_pelvis
    for g in list(v.groups):
        obj.vertex_groups[g.group].remove([i])
    for k, wv in new.items():
        if wv > 1e-4:
            obj.vertex_groups[k].add([i], wv, "REPLACE")
print("SKIRT weights softened on", len(skirt_v), "verts")

obj.parent = rig
obj.parent_type = "OBJECT"
obj.matrix_parent_inverse = rig.matrix_world.inverted()
mod = obj.modifiers.new("Armature", "ARMATURE")
mod.object = rig
left = [v.index for v in obj.data.vertices if not any(g.weight > 1e-4 for g in v.groups)]
print("VERTEX_GROUPS", len(obj.vertex_groups), "вершин без ваг:", len(left))
assert not left, "Є вершини без ваг"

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
    use_mesh_modifiers=True, use_tspace=True,
)
props = set(bpy.ops.export_scene.fbx.get_rna_type().properties.keys())
kwargs = {k: v for k, v in wanted.items() if k in props}
print("FBX опції, яких немає в цій версії Blender:", sorted(set(wanted) - set(kwargs)))
bpy.ops.export_scene.fbx(**kwargs)
print("FBX", FBX, os.path.getsize(FBX), "bytes")

# ------------------------------------------------------------------ 7. анімації (anim_paraska.py поруч зі скриптом)
_here = os.path.dirname(os.path.abspath(__file__ if "__file__" in globals() else sys.argv[sys.argv.index("--python") + 1]))
if os.environ.get("SKIP_ANIMS") == "1":
    print("SKIP_ANIMS=1 - експорт анімацій пропущено")
elif os.path.exists(os.path.join(_here, "anim_paraska.py")):
    sys.path.insert(0, _here)
    import anim_paraska
    actions = anim_paraska.build(rig)
    anim_paraska.export(rig, actions, os.path.dirname(FBX), kwargs)
else:
    print("УВАГА: немає anim_paraska.py поруч зі скриптом - анімації пропущено")
print("RESULT OK")
