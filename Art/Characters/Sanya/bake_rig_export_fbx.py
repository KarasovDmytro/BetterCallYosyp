"""
Blender 5.x, фонова збірка Сані: запікання Base Color в атлас, ригінг під UE5 Mannequin, експорт FBX.

Запуск (PowerShell, з папки Art/Characters/Sanya):
  & "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Sanya.glb T_Sanya_BaseColor.png SK_Sanya.fbx

Аргументи після `--`: вхідний GLB, вихідний PNG (атлас 1024), вихідний FBX (анімації A_Sanya_*.fbx лягають поруч). Усі шляхи перетворюються на абсолютні.
Поруч із GLB має лежати T_Sanya_Decal_Police.png (напис ПОЛІЦІЯ); без нього напис пропускається.
Система координат як у Sculta: Z вгору, обличчям до -Y, 1 одиниця = 1 м. Ліва сторона персонажа (_l) = +X.
"""
import sys, os, math, bpy
from mathutils import Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import apply_clay_sculpt  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(argv) < 3:
    raise SystemExit("Потрібно 3 аргументи: GLB PNG FBX")
GLB, PNG, FBX = [os.path.abspath(a) for a in argv[:3]]
SIZE = 1024
K = 1.80 / 1.855          # масштаб fin() з Sanya.sculta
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
obj.name = "SK_Sanya"; obj.data.name = "SK_Sanya_mesh"
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in list(bpy.data.objects):
    if o is not obj:
        bpy.data.objects.remove(o)
dims = obj.dimensions
print("DIMS", tuple(round(v, 3) for v in dims))
assert abs(dims.z - 1.80) < 0.02, "Висота не 1.80 м: %.3f" % dims.z
apply_clay_sculpt(obj, 1.645 * K, amp=0.0012, seed=9)

# ------------------------------------------------------------------ 1b. дрібні деталі в текстуру (K28)
# Деталі проєктуються в шейдері за координатами об'єкта (метри, Z вгору, обличчям до -Y) і запікаються
# в той самий атлас: світловідбивні смуги й напис ПОЛІЦІЯ на жилеті, темний околиш і кокарда на кашкеті.
DECAL = os.path.join(os.path.dirname(GLB), "T_Sanya_Decal_Police.png")   # білий напис на прозорому тлі
STRIPES = [(1.105, 1.140), (1.185, 1.220)]       # світловідбивні смуги на жилеті, діапазони Z
STRIPE_COL = (0.62, 0.64, 0.66)                  # сріблясто-сірі (лінійний колір)
TEXT_COL = (0.010, 0.016, 0.060)                 # темно-синій напис
TEXT_BACK = dict(cx=0.0, cz=1.305, w=0.330, h=0.077, back=True)
TEXT_CHEST = dict(cx=0.0, cz=1.335, w=0.170, h=0.040, back=False)
CAP_BAND = (0.0, 1.703, (0.004, 0.004, 0.006))   # околиш від низу кашкета до Z=1.703, майже чорний
BADGE = dict(cx=0.0, cz=1.727, rx=0.017, rz=0.021, col=(0.80, 0.55, 0.12))   # кокарда спереду

def _math(nt, op, a, b, loc=None):
    n = nt.nodes.new("ShaderNodeMath"); n.operation = op
    for i, v in enumerate((a, b)):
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

def _band(nt, z, lo, hi):
    return _math(nt, "MULTIPLY", _math(nt, "GREATER_THAN", z, lo), _math(nt, "LESS_THAN", z, hi))

def add_details(m):
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    base = tuple(bsdf.inputs["Base Color"].default_value)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    x, y, z = sep.outputs["X"], sep.outputs["Y"], sep.outputs["Z"]
    col = base
    if m.name == "vest":
        st = None
        for lo, hi in STRIPES:
            b = _band(nt, z, lo, hi)
            st = b if st is None else _math(nt, "MAXIMUM", st, b)
        col = _mix(nt, col, STRIPE_COL, st)
        if os.path.exists(DECAL):
            img = bpy.data.images.load(DECAL, check_existing=True)
            for t in (TEXT_BACK, TEXT_CHEST):
                sgn = -1.0 if t["back"] else 1.0           # зі спини напис читається при погляді з +Y
                u = _math(nt, "ADD", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", x, t["cx"]), sgn / t["w"]), 0.5)
                v = _math(nt, "ADD", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", z, t["cz"]), 1.0 / t["h"]), 0.5)
                cmb = nt.nodes.new("ShaderNodeCombineXYZ")
                nt.links.new(u, cmb.inputs[0]); nt.links.new(v, cmb.inputs[1])
                tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = img
                tex.extension = "CLIP"; tex.interpolation = "Linear"
                nt.links.new(cmb.outputs[0], tex.inputs["Vector"])
                side = _math(nt, "GREATER_THAN" if t["back"] else "LESS_THAN", y, 0.0)
                col = _mix(nt, col, TEXT_COL, _math(nt, "MULTIPLY", tex.outputs["Alpha"], side))
        else:
            print("УВАГА: немає", DECAL, "- напис ПОЛІЦІЯ пропущено")
    elif m.name == "cap":
        col = _mix(nt, col, CAP_BAND[2], _band(nt, z, CAP_BAND[0], CAP_BAND[1]))
        dx = _math(nt, "DIVIDE", _math(nt, "SUBTRACT", x, BADGE["cx"]), BADGE["rx"])
        dz = _math(nt, "DIVIDE", _math(nt, "SUBTRACT", z, BADGE["cz"]), BADGE["rz"])
        r2 = _math(nt, "ADD", _math(nt, "MULTIPLY", dx, dx), _math(nt, "MULTIPLY", dz, dz))
        badge = _math(nt, "MULTIPLY", _math(nt, "LESS_THAN", r2, 1.0), _math(nt, "LESS_THAN", y, 0.0))
        col = _mix(nt, col, BADGE["col"], badge)
    else:
        return
    nt.links.new(col, bsdf.inputs["Base Color"])
    print("DETAILS", m.name)

for slot in obj.material_slots:
    if slot.material:
        add_details(slot.material)

# ------------------------------------------------------------------ 2. запікання Base Color в атлас
img = bpy.data.images.new("T_Sanya_BaseColor", SIZE, SIZE, alpha=False)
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
obj.data.materials.clear()
obj.data.materials.append(mk("M_Sanya_Body"))
obj.data.materials.append(mk("M_Sanya_Face"))
for poly, old in zip(obj.data.polygons, old_idx):
    poly.material_index = 1 if old in face_idx else 0

# ------------------------------------------------------------------ 4. скелет під UE5 Mannequin
def leg_pt(t, s=1):                     # точка на нозі: t метрів вздовж осі від стегна (нахил 6 градусів)
    a = math.radians(6)
    return (s * (0.11 + t * math.sin(a)), 0.0, 0.90 - t * math.cos(a))
def arm_pt(t, s=1):                     # точка на руці: t метрів від плеча (A-поза 38 градусів)
    a = math.radians(38)
    return (s * (0.262 + t * math.sin(a)), 0.0, 1.355 - t * math.cos(a))

def side(sfx, s):
    knee, ankle = leg_pt(0.40, s), (s * 0.20, 0.0, 0.125)
    ball, toe = (s * 0.215, -0.12, 0.045), (s * 0.215, -0.205, 0.040)
    sh, el, wr, hd = arm_pt(0, s), arm_pt(0.30, s), arm_pt(0.60, s), arm_pt(0.78, s)
    return [
        ("clavicle" + sfx, "spine_03", (s * 0.04, 0.0, 1.38), sh),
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
    ("pelvis", "root", (0, 0, 0.93), (0, 0, 1.00)),
    ("spine_01", "pelvis", (0, 0, 1.00), (0, 0, 1.12)),
    ("spine_02", "spine_01", (0, 0, 1.12), (0, 0, 1.25)),
    ("spine_03", "spine_02", (0, 0, 1.25), (0, 0, 1.38)),
    ("neck_01", "spine_03", (0, 0, 1.38), (0, 0, 1.50)),
    ("head", "neck_01", (0, 0, 1.50), (0, 0, 1.80)),
] + side("_l", 1) + side("_r", -1)

arm_data = bpy.data.armatures.new("SK_Sanya_Armature")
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
    b.use_deform = True           # root теж експортується (use_armature_deform_only)
for name, parent, h, t in BONES:
    if parent:
        eb[name].parent = eb[parent]
        eb[name].use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")
print("BONES", len(arm_data.bones))
# перевірка: кожен суглоб (голова кістки, крім root) має лежати всередині меша
def _inside(p):
    # промені в 6 напрямках: точка всередині, якщо перший перетин дивиться нормаллю назовні від неї
    votes = 0
    for d in (Vector((1,0,0)), Vector((-1,0,0)), Vector((0,1,0)), Vector((0,-1,0)), Vector((0,0,1)), Vector((0,0,-1))):
        hit, loc, nrm, _ = obj.ray_cast(p, d)
        votes += 1 if hit and nrm.dot(d) > 0 else 0
    return votes >= 4
outside = [b.name for b in arm_data.bones if b.name != "root" and not _inside(b.head_local)]
print("JOINTS inside mesh:", len(arm_data.bones) - 1 - len(outside), "of", len(arm_data.bones) - 1, "outside:", outside)

# ------------------------------------------------------------------ 5. скінінг: Automatic Weights
# 1) glTF-імпорт розколює вершини за UV/нормалями, тож ваги рахуються на копії зі злитими вершинами
#    і копіюються на оригінал по збігу позицій.
# 2) Bone Heat у Blender не знаходить розв'язку на дрібному масштабі (1.8 м): усі вершини лишаються без ваг.
#    Тому копію меша й копію скелета тимчасово збільшуємо в HEAT_SCALE разів.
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
    for name, w in ws:
        obj.vertex_groups[name].add([v.index], w, "REPLACE")
print("HEAT: вершин без ваг після Bone Heat:", unweighted, "з", len(obj.data.vertices))
if unweighted:
    # запасний варіант: вага за відстанню до найближчих кісток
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

# ------------------------------------------------------------------ 5b. сантиметри для UE5
# Експортер FBX пише вершини в одиницях Blender, а масштаб — лише в UnitScaleFactor, який імпортер UE за замовчуванням
# ігнорує (Convert Scene Unit вимкнено). На метрах це давало Саню 1.8 см. Тому переводимо сцену в сантиметри:
# 1 одиниця Blender = 1 см, у FBX ідуть вершини 0..180 і UnitScaleFactor = 1.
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
assert abs(obj.dimensions.z - 180.0) < 2.0, "Після переходу на сантиметри висота не 180: %.1f" % obj.dimensions.z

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

# ------------------------------------------------------------------ 7. анімації (anim_sanya.py поруч зі скриптом)
_here = os.path.dirname(os.path.abspath(__file__ if "__file__" in globals() else sys.argv[sys.argv.index("--python") + 1]))
if os.environ.get("SKIP_ANIMS") == "1":
    print("SKIP_ANIMS=1 - експорт анімацій пропущено")
elif os.path.exists(os.path.join(_here, "anim_sanya.py")):
    sys.path.insert(0, _here)
    import anim_sanya
    actions = anim_sanya.build(rig)
    anim_sanya.export(rig, actions, os.path.dirname(FBX), kwargs)
else:
    print("УВАГА: немає anim_sanya.py поруч зі скриптом - анімації пропущено")
print("RESULT OK")
