"""Imports Valera the factory worker (Art/Characters/Valera) into /Game/Characters/Valera as a Skeletal Mesh.

Source files (produced by Art/Characters/Valera/bake_rig_export_fbx.py):
  Art/Characters/Valera/SK_Valera.fbx         mesh + UE5 Mannequin-named skeleton (root + 22 bones + cap + eye_l/eye_r), 178 cm
  Art/Characters/Valera/T_Valera_BaseColor.png  1024x1024 baked atlas
  Art/Characters/Valera/SM_Valera_Hammer.glb    fitter's hammer, pivot at the grip, Z along the forearm (hand prop on hand_r)
  Art/Characters/Valera/A_Valera_<Name>.fbx     animations (skeleton only, in place): Idle, Talk, Angry, Attack, Hit, Hopak, RedEyes (khrinivka); samohon: Woozy, SitDown, Sit, LieDown, Sleep, GetUp, Shuffle; pertsivka: Boil, FireBreath, PanicRun, Dunk, Walk; by a wall: WallSitDown, WallSit, WallLieDown, WallSleep, WallGetUp

Creates or refreshes:
  /Game/Characters/Valera/SK_Valera             Skeletal Mesh (+ SK_Valera_Skeleton, SK_Valera_PhysicsAsset)
  /Game/Characters/Valera/T_Valera_BaseColor    Texture (sRGB, Character LOD group)
  /Game/Characters/Valera/M_Valera_Body         Material: atlas -> Base Color
  /Game/Characters/Valera/M_Valera_Face         Material: atlas blended toward FaceTint (vector parameter, white = unchanged;
                                                  AYosypClient makes the face red in a fight and blue from samohon;
                                                  HeatLevel/HeatTint for pertsivka; EyeRed 0..1 reddens the eye whites)
  /Game/Characters/Valera/M_Valera_Hair         Material: moustache and brows, Soot 0..1 (scorched by pertsivka)
  /Game/Characters/Valera/SM_Valera_Hammer      Static Mesh (+ its glTF materials)
  /Game/Characters/Valera/A_Valera_<Name>       Anim Sequences on SK_Valera_Skeleton

AYosypClient (ClientId = Valera) picks SK_Valera, the hammer and the animations up through Project Settings -> Game -> Yosyp Art
-> Characters (the +Characters=(Key="Client.Valera",...) line in Config/DefaultGame.ini), so every Valera client on any map
becomes the animated character. No map is touched by this script.

Run:
  Windows (editor open): Tools -> Execute Python Script... -> scripts/import_valera_ue5.py
  Linux (editor closed): ./scripts/run-editor-python.sh scripts/import_valera_ue5.py
"""
import os
import unreal

NAME = "Valera"
HEIGHT = 178.0
DEST = "/Game/Characters/" + NAME
SPAWN_PREVIEW = False

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
src_dir = os.path.join(project_dir, "Art", "Characters", NAME)
content_dir = os.path.join(project_dir, "Content", "Characters", NAME)
FBX = os.path.join(src_dir, "SK_%s.fbx" % NAME)
PNG = os.path.join(src_dir, "T_%s_BaseColor.png" % NAME)
PROP_NAME = "SM_%s_Hammer" % NAME
PROP_PATH = os.path.join(src_dir, "%s.glb" % PROP_NAME)
ANIMS = (
    "Idle", "Talk", "Angry", "Attack", "Hit", "Hopak", "RedEyes",
    "Woozy", "SitDown", "Sit", "LieDown", "Sleep", "GetUp", "Shuffle",
    "Boil", "FireBreath", "PanicRun", "Dunk", "Walk",
    "WallSitDown", "WallSit", "WallLieDown", "WallSleep", "WallGetUp",
)
ANIM_FILES = [os.path.join(src_dir, "A_%s_%s.fbx" % (NAME, a)) for a in ANIMS]


def fail(msg):
    unreal.log_error("import_valera: " + msg)
    raise RuntimeError(msg)


def check_writable(asset_name):
    """Existing .uasset files are LFS-lockable and stay read-only until locked."""
    path = os.path.join(content_dir, asset_name + ".uasset")
    if os.path.isfile(path) and not os.access(path, os.W_OK):
        fail("%s is read-only (not locked). Run: git lfs lock Content/Characters/%s/%s.uasset"
             % (asset_name, NAME, asset_name))


def run_import(task):
    tools.import_asset_tasks([task])
    paths = list(task.get_editor_property("imported_object_paths") or [])
    if not paths:
        fail("nothing imported from " + task.get_editor_property("filename"))
    return paths


for f in [FBX, PNG, PROP_PATH] + ANIM_FILES:
    if not os.path.isfile(f):
        fail("missing " + f)
for a in ["SK_" + NAME, "T_%s_BaseColor" % NAME, "M_%s_Body" % NAME, "M_%s_Face" % NAME, "M_%s_Hair" % NAME, PROP_NAME] + \
        ["A_%s_%s" % (NAME, a) for a in ANIMS]:
    check_writable(a)

# ---------------------------------------------------------------- 0. drop a broken earlier import (wrong scale or no cap bone)
old_mesh_path = DEST + "/SK_" + NAME
if assets.does_asset_exist(old_mesh_path):
    old_mesh = unreal.load_asset(old_mesh_path)
    old_height = old_mesh.get_bounds().box_extent.z * 2.0 if isinstance(old_mesh, unreal.SkeletalMesh) else 0.0
    no_cap = not assets.does_asset_exist(DEST + "/A_%s_Boil" % NAME)
    if abs(old_height - HEIGHT) > 5.0 or no_cap:
        unreal.log_warning("import_valera: existing SK_%s is %.1f cm tall%s; deleting %s and importing from scratch"
                           % (NAME, old_height, " and has no cap bone" if no_cap else "", DEST))
        old_mesh = None
        if not assets.delete_directory(DEST):
            fail("cannot delete %s; delete the folder in the Content Browser and run the script again" % DEST)

# ---------------------------------------------------------------- 1. texture
task = unreal.AssetImportTask()
task.set_editor_property("filename", PNG)
task.set_editor_property("destination_path", DEST)
task.set_editor_property("destination_name", "T_%s_BaseColor" % NAME)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
task.set_editor_property("save", False)
run_import(task)
tex = unreal.load_asset(DEST + "/T_%s_BaseColor" % NAME)
tex.set_editor_property("srgb", True)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)

# ---------------------------------------------------------------- 2. skeletal mesh
CVAR = "Interchange.FeatureFlags.Import.FBX"
unreal.SystemLibrary.execute_console_command(None, CVAR + " false")
try:
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", True)
    existing_skel = unreal.load_asset(DEST + "/SK_%s_Skeleton" % NAME) if assets.does_asset_exist(
        DEST + "/SK_%s_Skeleton" % NAME) else None
    if existing_skel:
        ui.set_editor_property("skeleton", existing_skel)
    sk_data = ui.get_editor_property("skeletal_mesh_import_data")
    sk_data.set_editor_property("import_morph_targets", False)
    sk_data.set_editor_property("convert_scene", True)
    sk_data.set_editor_property("convert_scene_unit", True)
    sk_data.set_editor_property("force_front_x_axis", False)
    sk_data.set_editor_property("import_uniform_scale", 1.0)
    sk_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", FBX)
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", "SK_" + NAME)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", ui)
    run_import(task)

    # ------------------------------------------------------------ 2b. animations on the same skeleton
    skeleton = unreal.load_asset(DEST + "/SK_%s_Skeleton" % NAME)
    if not skeleton:
        fail("SK_%s_Skeleton not found after the mesh import" % NAME)
    for anim, path in zip(ANIMS, ANIM_FILES):
        target = DEST + "/A_%s_%s" % (NAME, anim)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("create_physics_asset", False)
        ui.set_editor_property("skeleton", skeleton)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        ad = ui.get_editor_property("anim_sequence_import_data")
        ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        ad.set_editor_property("convert_scene", True)
        ad.set_editor_property("convert_scene_unit", True)
        ad.set_editor_property("force_front_x_axis", False)
        ad.set_editor_property("import_bone_tracks", True)
        ad.set_editor_property("remove_redundant_keys", False)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", DEST)
        task.set_editor_property("destination_name", "A_%s_%s" % (NAME, anim))
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        task.set_editor_property("options", ui)
        seq = None
        for p in run_import(task):
            obj = unreal.load_asset(p)
            if isinstance(obj, unreal.AnimSequence):
                seq = obj
                break
        if not seq:
            fail("no AnimSequence imported from " + path)
        seq_path = seq.get_path_name().split(".")[0]
        if seq_path != target:
            if assets.does_asset_exist(target):
                assets.delete_asset(target)
            if not assets.rename_asset(seq_path, target):
                fail("cannot rename %s to %s" % (seq_path, target))
            seq = unreal.load_asset(target)
        unreal.log("import_valera: %s %.2f s" % (target, seq.get_play_length()))
finally:
    unreal.SystemLibrary.execute_console_command(None, CVAR + " true")

mesh = unreal.load_asset(DEST + "/SK_" + NAME)
if not isinstance(mesh, unreal.SkeletalMesh):
    fail("SK_%s is not a SkeletalMesh (got %s)" % (NAME, type(mesh).__name__))
bounds = mesh.get_bounds()
height = bounds.box_extent.z * 2.0
unreal.log("import_valera: SK_%s height %.1f cm (expected ~%.0f)" % (NAME, height, HEIGHT))
if abs(height - HEIGHT) > 5.0:
    fail("SK_%s is %.1f cm tall instead of ~178: wrong FBX scale. Re-export it with Art/Characters/%s/bake_rig_export_fbx.py "
         "(the FBX must be in centimetres), nothing was saved" % (NAME, height, NAME))


# ---------------------------------------------------------------- 3. materials
def make_material(asset_name, face, hair=False):
    path = DEST + "/" + asset_name
    if assets.does_asset_exist(path):
        mat = unreal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(asset_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    tex_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    tex_node.set_editor_property("parameter_name", "BaseColor")
    tex_node.set_editor_property("texture", tex)
    color_out = tex_node
    if face:
        tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 250)
        tint.set_editor_property("parameter_name", "FaceTint")
        tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))

        def _link(src, out_pin, dst, in_pin):
            if not mel.connect_material_expressions(src, out_pin, dst, in_pin):
                fail("face material: cannot connect %s.%s -> %s.%s" % (type(src).__name__, out_pin, type(dst).__name__, in_pin))

        rgb = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -450, 250)
        for ch in ("r", "g", "b"):
            rgb.set_editor_property(ch, True)
        _link(tint, "", rgb, "")
        weights = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, 0)
        weights.set_editor_property("constant", unreal.LinearColor(0.30, 0.59, 0.11, 1.0))
        lum = mel.create_material_expression(mat, unreal.MaterialExpressionDotProduct, -450, 50)
        _link(tex_node, "RGB", lum, "A")
        _link(weights, "", lum, "B")
        lum_k = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 50)
        lum_k.set_editor_property("const_b", 1.5)
        _link(lum, "", lum_k, "A")
        target = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 150)
        _link(rgb, "", target, "A")
        _link(lum_k, "", target, "B")
        min_rg = mel.create_material_expression(mat, unreal.MaterialExpressionMin, -450, 400)
        _link(tint, "R", min_rg, "A")
        _link(tint, "G", min_rg, "B")
        min_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionMin, -350, 400)
        _link(min_rg, "", min_rgb, "A")
        _link(tint, "B", min_rgb, "B")
        strength = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -250, 400)
        _link(min_rgb, "", strength, "")
        mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, 200)
        _link(tex_node, "RGB", mix, "A")
        _link(target, "", mix, "B")
        _link(strength, "", mix, "Alpha")

        heat_level = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 600)
        heat_level.set_editor_property("parameter_name", "HeatLevel")
        heat_level.set_editor_property("default_value", -1000.0)
        heat_tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 750)
        heat_tint.set_editor_property("parameter_name", "HeatTint")
        heat_tint.set_editor_property("default_value", unreal.LinearColor(1.0, 0.32, 0.08, 1.0))
        if not hasattr(unreal, "MaterialExpressionPreSkinnedPosition"):
            fail("face material: MaterialExpressionPreSkinnedPosition is not available in this engine")
        pre_pos = mel.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, -600, 900)
        pre_z = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -450, 900)
        pre_z.set_editor_property("b", True)
        _link(pre_pos, "", pre_z, "")
        pre_z_px = mel.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -400, 950)
        _link(pre_z, "", pre_z_px, "")
        below = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -350, 700)
        _link(heat_level, "", below, "A")
        _link(pre_z_px, "", below, "B")
        soft = mel.create_material_expression(mat, unreal.MaterialExpressionDivide, -250, 700)
        soft.set_editor_property("const_b", 4.0)
        _link(below, "", soft, "A")
        heat_mask = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -150, 700)
        _link(soft, "", heat_mask, "")
        heat_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -450, 750)
        for ch in ("r", "g", "b"):
            heat_rgb.set_editor_property(ch, True)
        _link(heat_tint, "", heat_rgb, "")
        heat_target = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 800)
        _link(heat_rgb, "", heat_target, "A")
        _link(lum_k, "", heat_target, "B")
        heat_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 500)
        _link(mix, "", heat_mix, "A")
        _link(heat_target, "", heat_mix, "B")
        _link(heat_mask, "", heat_mix, "Alpha")

        eye_red = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 1100)
        eye_red.set_editor_property("parameter_name", "EyeRed")
        eye_red.set_editor_property("default_value", 0.0)
        tex_min_rg = mel.create_material_expression(mat, unreal.MaterialExpressionMin, -450, 1150)
        _link(tex_node, "R", tex_min_rg, "A")
        _link(tex_node, "G", tex_min_rg, "B")
        tex_min = mel.create_material_expression(mat, unreal.MaterialExpressionMin, -350, 1150)
        _link(tex_min_rg, "", tex_min, "A")
        _link(tex_node, "B", tex_min, "B")
        sclera_off = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -250, 1150)
        sclera_off.set_editor_property("const_b", 0.6)
        _link(tex_min, "", sclera_off, "A")
        sclera_k = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -170, 1150)
        sclera_k.set_editor_property("const_b", 5.0)
        _link(sclera_off, "", sclera_k, "A")
        sclera = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -100, 1150)
        _link(sclera_k, "", sclera, "")
        eye_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -30, 1100)
        _link(sclera, "", eye_alpha, "A")
        _link(eye_red, "", eye_alpha, "B")
        eye_color = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -100, 1250)
        eye_color.set_editor_property("constant", unreal.LinearColor(0.85, 0.06, 0.05, 1.0))
        eye_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 40, 800)
        _link(heat_mix, "", eye_mix, "A")
        _link(eye_color, "", eye_mix, "B")
        _link(eye_alpha, "", eye_mix, "Alpha")
        color_out = eye_mix
        mel.connect_material_property(color_out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    elif hair:
        soot = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 250)
        soot.set_editor_property("parameter_name", "Soot")
        soot.set_editor_property("default_value", 0.0)
        soot_color = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, 400)
        soot_color.set_editor_property("constant", unreal.LinearColor(0.025, 0.02, 0.018, 1.0))
        soot_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -250, 150)
        for src, out_pin, pin in ((tex_node, "RGB", "A"), (soot_color, "", "B"), (soot, "", "Alpha")):
            if not mel.connect_material_expressions(src, out_pin, soot_mix, pin):
                fail("hair material: cannot connect %s -> Lerp.%s" % (type(src).__name__, pin))
        mel.connect_material_property(soot_mix, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        mel.connect_material_property(color_out, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 300)
    rough.set_editor_property("r", 0.8)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(mat)
    return mat


body = make_material("M_%s_Body" % NAME, face=False)
face = make_material("M_%s_Face" % NAME, face=True)
hair = make_material("M_%s_Hair" % NAME, face=False, hair=True)

found = set()
new_slots = []
for slot in mesh.get_editor_property("materials"):
    slot_name = str(slot.get_editor_property("material_slot_name"))
    kind = "Face" if slot_name.endswith("_Face") else "Hair" if slot_name.endswith("_Hair") else "Body"
    slot.set_editor_property("material_interface", {"Face": face, "Hair": hair, "Body": body}[kind])
    found.add(kind)
    new_slots.append(slot)
mesh.modify()
mesh.set_editor_property("materials", new_slots)
if found != {"Body", "Face", "Hair"}:
    unreal.log_warning("import_valera: expected slots M_%s_Body, M_%s_Face and M_%s_Hair, got %s"
                       % (NAME, NAME, NAME, [str(s.get_editor_property("material_slot_name")) for s in new_slots]))
for slot in mesh.get_editor_property("materials"):
    assigned = slot.get_editor_property("material_interface")
    unreal.log("import_valera: slot %s -> %s" % (slot.get_editor_property("material_slot_name"),
                                                assigned.get_path_name() if assigned else None))
    if not assigned or assigned.get_name() not in ("M_%s_Body" % NAME, "M_%s_Face" % NAME, "M_%s_Hair" % NAME):
        fail("material slot %s of SK_%s was not assigned" % (slot.get_editor_property("material_slot_name"), NAME))

# ---------------------------------------------------------------- 4. hammer prop (glTF, imported by Interchange)
task = unreal.AssetImportTask()
task.set_editor_property("filename", PROP_PATH)
task.set_editor_property("destination_path", DEST)
task.set_editor_property("destination_name", PROP_NAME)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
task.set_editor_property("save", False)
prop_mesh = None
for p in run_import(task):
    obj = unreal.load_asset(p)
    if isinstance(obj, unreal.StaticMesh):
        prop_mesh = obj
        break
if not prop_mesh:
    fail("no StaticMesh imported from " + PROP_PATH)
prop_path = prop_mesh.get_path_name().split(".")[0]
if prop_path != DEST + "/" + PROP_NAME:
    if assets.does_asset_exist(DEST + "/" + PROP_NAME):
        assets.delete_asset(DEST + "/" + PROP_NAME)
    if not assets.rename_asset(prop_path, DEST + "/" + PROP_NAME):
        fail("cannot rename %s to %s" % (prop_path, PROP_NAME))
    prop_mesh = unreal.load_asset(DEST + "/" + PROP_NAME)
size = prop_mesh.get_bounds().box_extent * 2.0
unreal.log("import_valera: %s %.1f x %.1f x %.1f cm" % (PROP_NAME, size.x, size.y, size.z))

# ---------------------------------------------------------------- 5. save assets (never the map)
saved = 0
for p in assets.list_assets(DEST, recursive=True, include_folder=False):
    p = p.split(".")[0]
    if not assets.save_asset(p, only_if_is_dirty=False):
        fail("cannot save " + p)
    saved += 1
unreal.log("import_valera: saved %d assets in %s" % (saved, DEST))

# ---------------------------------------------------------------- 6. optional preview in the open level (not saved)
if SPAWN_PREVIEW:
    try:
        cam_loc, cam_rot = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_level_viewport_camera_info()
        fwd = cam_rot.get_forward_vector()
        loc = cam_loc + unreal.Vector(fwd.x, fwd.y, 0.0) * 300.0
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        actor = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(loc.x, loc.y, 0.0),
                                              unreal.Rotator(0.0, 0.0, cam_rot.yaw + 90.0))
        actor.skeletal_mesh_component.set_skeletal_mesh_asset(mesh)
        actor.set_actor_label("SK_%s_Preview (do not save)" % NAME)
        unreal.log("import_valera: preview actor placed at Z=0 in front of the camera; the level is NOT saved")
    except Exception as e:
        unreal.log_warning("import_valera: preview skipped: %s" % e)
