"""Imports Art/Textures/*.png into /Game/Materials/Textures/ and builds M_LowPolyTextured + Shack instances.

Run headless (editor must be closed):
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/import_textures.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput
"""
import glob
import os
import unreal

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.join(REPO_ROOT, "Art", "Textures")
TEX_DEST = "/Game/Materials/Textures"
MAT_DEST = "/Game/Materials"
MASTER_PATH = "/Game/Materials/M_LowPolyTextured"
CONTENT_MAT_DIR = os.path.join(REPO_ROOT, "Content", "Materials")
CONTENT_TEX_DIR = os.path.join(CONTENT_MAT_DIR, "Textures")

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary


def fail(msg):
    unreal.log_error("import_textures: " + msg)
    raise RuntimeError(msg)


def is_readonly(uasset_path):
    return os.path.exists(uasset_path) and not os.access(uasset_path, os.W_OK)


def import_textures():
    pngs = sorted(glob.glob(os.path.join(SRC_DIR, "*.png")))
    if not pngs:
        fail("no PNG textures in " + SRC_DIR)

    tasks = []
    stems = []
    for png in pngs:
        stem = os.path.splitext(os.path.basename(png))[0]
        stems.append(stem)
        if is_readonly(os.path.join(CONTENT_TEX_DIR, stem + ".uasset")):
            continue
        task = unreal.AssetImportTask()
        task.filename = png
        task.destination_path = TEX_DEST
        task.destination_name = stem
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    if tasks:
        asset_tools.import_asset_tasks(tasks)

    loaded = {}
    for stem in stems:
        tex = unreal.load_asset("%s/%s" % (TEX_DEST, stem))
        if not tex:
            fail("failed to load texture " + stem)
        loaded[stem] = tex
    return loaded


def ensure_master_material(default_tex):
    if assets.does_asset_exist(MASTER_PATH) and is_readonly(os.path.join(CONTENT_MAT_DIR, "M_LowPolyTextured.uasset")):
        return unreal.load_asset(MASTER_PATH)

    if assets.does_asset_exist(MASTER_PATH):
        master_mat = unreal.load_asset(MASTER_PATH)
        mel.delete_all_material_expressions(master_mat)
    else:
        master_mat = asset_tools.create_asset(
            "M_LowPolyTextured", MAT_DEST, unreal.Material, unreal.MaterialFactoryNew()
        )
    if not master_mat:
        fail("cannot create " + MASTER_PATH)

    uv_node = mel.create_material_expression(master_mat, unreal.MaterialExpressionTextureCoordinate, -760, -180)
    tile_u = mel.create_material_expression(master_mat, unreal.MaterialExpressionScalarParameter, -760, -40)
    tile_u.set_editor_property("parameter_name", "TileU")
    tile_u.set_editor_property("default_value", 1.0)
    tile_v = mel.create_material_expression(master_mat, unreal.MaterialExpressionScalarParameter, -760, 40)
    tile_v.set_editor_property("parameter_name", "TileV")
    tile_v.set_editor_property("default_value", 1.0)

    append_uv = mel.create_material_expression(master_mat, unreal.MaterialExpressionAppendVector, -580, 0)
    mel.connect_material_expressions(tile_u, "", append_uv, "A")
    mel.connect_material_expressions(tile_v, "", append_uv, "B")

    mul_uv = mel.create_material_expression(master_mat, unreal.MaterialExpressionMultiply, -440, -120)
    mel.connect_material_expressions(uv_node, "", mul_uv, "A")
    mel.connect_material_expressions(append_uv, "", mul_uv, "B")

    tex_param = mel.create_material_expression(master_mat, unreal.MaterialExpressionTextureSampleParameter2D, -260, -120)
    tex_param.set_editor_property("parameter_name", "AlbedoTex")
    tex_param.set_editor_property("texture", default_tex)
    mel.connect_material_expressions(mul_uv, "", tex_param, "UVs")
    mel.connect_material_property(tex_param, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = mel.create_material_expression(master_mat, unreal.MaterialExpressionScalarParameter, -260, 120)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.90)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal = mel.create_material_expression(master_mat, unreal.MaterialExpressionScalarParameter, -260, 220)
    metal.set_editor_property("parameter_name", "Metallic")
    metal.set_editor_property("default_value", 0.0)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    mel.recompile_material(master_mat)
    assets.save_asset(MASTER_PATH, only_if_is_dirty=False)
    return master_mat


def create_instances(master_mat, textures):
    specs = (
        ("MI_ShackWallWeathered", "T_ShackWallWeathered", 0.95, 2.0, 1.0),
        ("MI_ShackFloorOldWood", "T_ShackFloorOldWood", 0.86, 3.0, 2.5),
        ("MI_ShackRugWorn", "T_ShackRugWorn", 0.95, 1.0, 1.0),
    )
    count = 0
    for mi_name, tex_name, roughness, tile_u, tile_v in specs:
        path = MAT_DEST + "/" + mi_name
        if is_readonly(os.path.join(CONTENT_MAT_DIR, mi_name + ".uasset")):
            count += 1
            continue
        mi = unreal.load_asset(path) if assets.does_asset_exist(path) else asset_tools.create_asset(
            mi_name, MAT_DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()
        )
        if not mi:
            fail("cannot create " + path)
        mel.set_material_instance_parent(mi, master_mat)
        mel.set_material_instance_texture_parameter_value(mi, "AlbedoTex", textures[tex_name])
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
        mel.set_material_instance_scalar_parameter_value(mi, "TileU", tile_u)
        mel.set_material_instance_scalar_parameter_value(mi, "TileV", tile_v)
        mel.update_material_instance(mi)
        assets.save_asset(path, only_if_is_dirty=False)
        count += 1
    return count


def main():
    textures = import_textures()
    master = ensure_master_material(textures["T_ShackWallWeathered"])
    mi_count = create_instances(master, textures)
    unreal.log("import_textures: textures=%d materials=%d" % (len(textures), 1 + mi_count))


if __name__ == "__main__":
    main()
