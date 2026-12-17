"""
Blender Cycles-рендер перевірки «пластилінових» облич (Front, 3/4, Side) для одного персонажа або сітки 3×3 для всіх 9.

Запуск:
  blender -b --python render_clay_sheet.py -- Kolyan
  blender -b --python render_clay_sheet.py -- --all
"""
import math
import os
import sys
import bpy
import numpy as np
from mathutils import Vector

SHARED = os.path.dirname(os.path.abspath(__file__))
CHARS_DIR = os.path.abspath(os.path.join(SHARED, ".."))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["--all"]

CHAR_SPECS = [
    ("Sanya",    1.625, 0.90),
    ("Paraska",  1.384, 0.80),
    ("Mykhailo", 1.462, 0.80),
    ("Kolyan",   1.685, 0.84),
    ("Stepan",   1.584, 0.82),
    ("Nina",     1.432, 0.80),
    ("Dimon",    1.642, 0.82),
    ("Valera",   1.599, 0.84),
    ("Halyna",   1.462, 0.80),
]


def setup_scene(samples=24):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.world = bpy.data.worlds.new("StudioWorld")
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.18, 0.19, 0.21, 1.0)
    bg.inputs["Strength"].default_value = 0.55

    def add_light(name, loc, rot_deg, energy, size=2.0):
        ld = bpy.data.lights.new(name, type="AREA")
        ld.energy = energy
        ld.size = size
        lo = bpy.data.objects.new(name, ld)
        lo.location = loc
        lo.rotation_euler = [math.radians(a) for a in rot_deg]
        bpy.context.collection.objects.link(lo)

    add_light("Key", (-1.5, -2.2, 2.3), (62, 0, -32), 110.0, 2.2)
    add_light("Fill", (2.0, -1.8, 1.6), (72, 0, 48), 46.0, 2.8)
    add_light("Rim", (0.2, 2.2, 2.1), (112, 0, 180), 80.0, 2.4)
    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    sc.camera = cam
    return sc, cam, cam_data


def load_char_mesh(name):
    cdir = os.path.join(CHARS_DIR, name)
    fbx = os.path.join(cdir, f"SK_{name}.fbx")
    png = os.path.join(cdir, f"T_{name}_BaseColor.png")
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=fbx)
    new_objs = [o for o in bpy.data.objects if o not in before]
    rig = next((o for o in new_objs if o.type == "ARMATURE"), None)
    mesh = next((o for o in new_objs if o.type == "MESH"), None)
    assert mesh, f"No mesh in {fbx}"
    bpy.context.view_layer.update()
    if mesh.dimensions.z > 20.0:
        target = rig or mesh
        target.scale = (0.01, 0.01, 0.01)
        bpy.context.view_layer.update()
    tex = bpy.data.images.load(png, check_existing=True)
    for slot in mesh.material_slots:
        m = slot.material
        if not m:
            continue
        m.use_nodes = True
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.inputs["Roughness"].default_value = 0.62
        im = nt.nodes.new("ShaderNodeTexImage")
        im.image = tex
        nt.links.new(im.outputs["Color"], bsdf.inputs["Base Color"])
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return new_objs


def aim_cam(cam, cam_data, loc, target, lens=55.0):
    cam_data.lens = lens
    cam.location = Vector(loc)
    d = Vector(target) - Vector(loc)
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def render_tile(sc, cam, cam_data, loc, tgt, w, h, tag, lens=55.0):
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    aim_cam(cam, cam_data, loc, tgt, lens)
    tmp = os.path.join(CHARS_DIR, f"_tmp_clay_{tag}.png")
    sc.render.filepath = tmp
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(tmp)
    arr = np.array(im.pixels[:]).reshape(h, w, 4)
    bpy.data.images.remove(im)
    os.remove(tmp)
    return arr


def clear_objs(objs):
    for o in objs:
        bpy.data.objects.remove(o, do_unlink=True)


if "--all" not in argv:
    name = argv[0]
    hz, dist = next((h, d) for n, h, d in CHAR_SPECS if n == name)
    sc, cam, cam_data = setup_scene(24)
    objs = load_char_mesh(name)
    w, h = 440, 440
    # 3 ракурси як на референсі: Front, 3/4, Side
    rows = [
        render_tile(sc, cam, cam_data, (0.0, -dist, hz + 0.01), (0.0, 0.0, hz + 0.01), w, h, "f", 58.0),
        render_tile(sc, cam, cam_data, (-dist * 0.72, -dist * 0.72, hz + 0.04), (0.0, 0.01, hz + 0.01), w, h, "q", 58.0),
        render_tile(sc, cam, cam_data, (-dist * 0.96, -0.02, hz + 0.02), (0.0, 0.01, hz + 0.01), w, h, "s", 58.0),
    ]
    out_path = os.path.join(CHARS_DIR, name, f"SK_{name}_clay_check.png")
    merged = np.concatenate(rows, axis=1)
    out = bpy.data.images.new("_out_clay", w * 3, h, alpha=True)
    out.pixels[:] = merged.ravel()
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    print("RENDERED", out_path)
else:
    sc, cam, cam_data = setup_scene(20)
    w, h = 320, 320
    cells = []
    for name, hz, dist in CHAR_SPECS:
        objs = load_char_mesh(name)
        t_f = render_tile(sc, cam, cam_data, (0.0, -dist, hz + 0.01), (0.0, 0.0, hz + 0.01), w, h, f"{name}_f", 56.0)
        t_q = render_tile(sc, cam, cam_data, (-dist * 0.72, -dist * 0.72, hz + 0.04), (0.0, 0.01, hz + 0.01), w, h, f"{name}_q", 56.0)
        cell = np.concatenate([t_f, t_q], axis=1)
        cells.append(cell)
        # також зберігаємо індивідуальний SK_<Name>_face_closeup.png
        fp = os.path.join(CHARS_DIR, name, f"SK_{name}_face_closeup.png")
        ind = bpy.data.images.new(f"_fc_{name}", w * 2, h, alpha=True)
        ind.pixels[:] = cell.ravel()
        ind.filepath_raw = fp
        ind.file_format = "PNG"
        ind.save()
        bpy.data.images.remove(ind)
        clear_objs(objs)

    # 3x3 сітка (знизу вгору в пікселях Blender)
    grid_rows = [np.concatenate(cells[r * 3:(r + 1) * 3], axis=1) for r in range(3)]
    merged = np.concatenate(list(reversed(grid_rows)), axis=0)
    out_path = os.path.join(CHARS_DIR, "clay_faces_sheet.png")
    out = bpy.data.images.new("_out_sheet", w * 6, h * 3, alpha=True)
    out.pixels[:] = merged.ravel()
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    print("RENDERED", out_path)
