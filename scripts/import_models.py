"""Imports Art/Models/<Name>/<Name>.glb into /Game/Models/<Name>/SM_<Name> (one combined static mesh + box collision).

Materials: the glTF ones are not imported. Each material slot gets MI_<Name>_<slot>, an instance of
/Game/Models/_Shared/M_YosypModel (opaque) or M_YosypModelGlass (translucent), with Color/Metallic/Roughness/Emissive
(and Opacity) read from the .glb. The vector parameter "Color" also makes «Tint By State» in Yosyp Art work.

The .sculta script is the source of truth: edit it, run ./scripts/build-models.sh, then ./scripts/import-models.sh.
The folder /Game/Models/<Name> is recreated on every import. Names to import can be passed in YOSYP_MODELS
(space-separated); empty = all.
"""
import json
import os
import struct
import unreal

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
SHARED = "/Game/Models/_Shared"
manager = unreal.InterchangeManager.get_interchange_manager_scripted()
project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
art_dir = os.path.join(project_dir, "Art", "Models")

wanted = os.environ.get("YOSYP_MODELS", "").split()
names = wanted or sorted(n for n in os.listdir(art_dir) if os.path.isfile(os.path.join(art_dir, n, n + ".glb")))



def set_collision(mesh):
    """Collision for line traces (E-interaction) and for blocking the player.

    add_simple_collisions() silently does nothing in commandlets in 5.8 (no simple shapes are created), and a mesh
    without simple shapes is invisible to ordinary traces. The models are low-poly, so their own triangles are used as
    collision ("complex as simple")."""
    # Nanite is off for the project (DefaultEngine.ini), so a Nanite mesh is drawn from its decimated fallback,
    # which turns thin parts of large models (a whole yard with a porch) into stray spikes. Keep the real triangles.
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.enabled = False
    mesh.set_editor_property("nanite_settings", nanite)
    body = mesh.get_editor_property("body_setup")
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    mesh.modify()
    mesh.post_edit_change() if hasattr(mesh, "post_edit_change") else None


def disable_nanite(mesh):
    """Project sets r.Nanite.ProjectEnabled=False (GTX 1650 target); Nanite fallback decimates low-poly geometry."""
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.enabled:
        nanite.enabled = False
        try:
            unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, nanite, True)
        except Exception:
            mesh.set_editor_property("nanite_settings", nanite)
            mesh.post_edit_change()


def make_pipeline():
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.common_meshes_properties.force_all_mesh_as_type = unreal.InterchangeForceMeshType.IFMT_STATIC_MESH
    pipeline.mesh_pipeline.import_static_meshes = True
    pipeline.mesh_pipeline.combine_static_meshes_behavior = unreal.InterchangeCombineStaticMeshesBehavior.ALL
    pipeline.mesh_pipeline.collision = False
    pipeline.mesh_pipeline.import_skeletal_meshes = False
    pipeline.animation_pipeline.import_animations = False
    try:
        pipeline.mesh_pipeline.build_nanite = False
    except Exception:
        pass
    try:
        pipeline.material_pipeline.set_editor_property("material_import", unreal.InterchangeMaterialImportOption.DO_NOT_IMPORT)
    except Exception:
        pass
    return pipeline


def master(name, glass):
    path = SHARED + "/" + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    mat = tools.create_asset(name, SHARED, unreal.Material, unreal.MaterialFactoryNew())
    def param(cls, pname, x, y, prop, default):
        node = mel.create_material_expression(mat, cls, x, y)
        node.set_editor_property("parameter_name", pname)
        node.set_editor_property("default_value", default)
        mel.connect_material_property(node, "", prop)
    param(unreal.MaterialExpressionVectorParameter, "Color", -400, -200, unreal.MaterialProperty.MP_BASE_COLOR, unreal.LinearColor(1, 1, 1, 1))
    param(unreal.MaterialExpressionScalarParameter, "Metallic", -400, 0, unreal.MaterialProperty.MP_METALLIC, 0.0)
    param(unreal.MaterialExpressionScalarParameter, "Roughness", -400, 100, unreal.MaterialProperty.MP_ROUGHNESS, 0.5)
    param(unreal.MaterialExpressionVectorParameter, "Emissive", -400, 200, unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.LinearColor(0, 0, 0, 1))
    if glass:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
        param(unreal.MaterialExpressionScalarParameter, "Opacity", -400, 300, unreal.MaterialProperty.MP_OPACITY, 0.5)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


def gltf_materials(glb):
    with open(glb, "rb") as f:
        data = f.read()
    length, kind = struct.unpack_from("<II", data, 12)
    doc = json.loads(data[20:20 + length].decode("utf-8"))
    result = {}
    for m in doc.get("materials", []):
        pbr = m.get("pbrMetallicRoughness", {})
        result[m.get("name", "")] = {
            "color": pbr.get("baseColorFactor", [1, 1, 1, 1]),
            "metallic": pbr.get("metallicFactor", 1.0),
            "roughness": pbr.get("roughnessFactor", 1.0),
            "emissive": m.get("emissiveFactor", [0, 0, 0]),
            "strength": m.get("extensions", {}).get("KHR_materials_emissive_strength", {}).get("emissiveStrength", 1.0),
            "glass": m.get("alphaMode") == "BLEND",
        }
    return result


def assign_materials(name, mesh, glb):
    props = gltf_materials(glb)
    opaque, glass = master("M_YosypModel", False), master("M_YosypModelGlass", True)
    folder = "/Game/Models/" + name
    for index, slot in enumerate(mesh.static_materials):
        slot_name = str(slot.material_slot_name)
        p = props.get(slot_name) or next((v for k, v in props.items() if slot_name.startswith(k)), None)
        if p is None:
            unreal.log_warning("import_models: %s: no glTF material for slot %s" % (name, slot_name))
            continue
        mi = tools.create_asset("MI_%s_%s" % (name, slot_name), folder, unreal.MaterialInstanceConstant,
                                unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", glass if p["glass"] else opaque)
        c, e, k = p["color"], p["emissive"], p["strength"]
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(c[0], c[1], c[2], 1))
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", p["metallic"])
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", p["roughness"])
        mel.set_material_instance_vector_parameter_value(mi, "Emissive", unreal.LinearColor(e[0] * k, e[1] * k, e[2] * k, 1))
        if p["glass"]:
            mel.set_material_instance_scalar_parameter_value(mi, "Opacity", c[3] if len(c) > 3 else 0.5)
        mesh.set_material(index, mi)


collision_only = os.environ.get("YOSYP_COLLISION_ONLY") == "1"
for name in names:
    if collision_only:
        # Fix the collision of already imported models without reimporting (only SM_<Name>.uasset changes).
        path = "/Game/Models/%s/SM_%s" % (name, name)
        mesh = unreal.EditorAssetLibrary.load_asset(path)
        if not mesh:
            unreal.log_error("import_models: %s not found" % path)
            continue
        set_collision(mesh)
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
        unreal.log("import_models: %s collision -> complex as simple" % path)
        continue
    glb = os.path.join(art_dir, name, name + ".glb")
    dest = "/Game/Models/" + name
    if assets.does_directory_exist(dest):
        assets.delete_directory(dest)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    pipeline = make_pipeline()
    try:
        params.override_pipelines.append(pipeline)
    except TypeError:
        params.override_pipelines.append(unreal.SoftObjectPath(pipeline.get_path_name()))
    manager.import_asset(dest, manager.create_source_data(glb), params)

    found = [p for p in assets.list_assets(dest, recursive=True, include_folder=False)
             if isinstance(assets.load_asset(p), unreal.StaticMesh)]
    if len(found) != 1:
        unreal.log_error("import_models: %s gave %d static meshes: %s" % (name, len(found), found))
        continue
    target = dest + "/SM_" + name
    mesh_path = found[0].split(".")[0]
    if mesh_path != target:
        assets.rename_asset(mesh_path, target)
    mesh = assets.load_asset(target)
    assign_materials(name, mesh, glb)
    # Interchange also creates its own glTF materials (broken in 5.8 for alpha); they are not used — delete them.
    for path in assets.list_assets(dest, recursive=True, include_folder=False):
        short = path.split("/")[-1].split(".")[0]
        if not short.startswith(("SM_", "MI_")):
            assets.delete_asset(path)
    set_collision(mesh)
    disable_nanite(mesh)
    assets.save_directory(dest, only_if_is_dirty=False, recursive=True)
    box = mesh.get_bounding_box()
    nanite_on = mesh.get_editor_property("nanite_settings").enabled
    try:
        tris = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_number_triangles(mesh, 0)
    except Exception:
        tris = -1
    unreal.log("import_models: %s -> %s  min=(%.0f %.0f %.0f) max=(%.0f %.0f %.0f) cm  nanite=%s tris=%d" % (
        name, target, box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z, nanite_on, tris))
