"""Матеріал об'ємної трави M_YosypFoliage (/Game/Materials/Foliage): колір і шорсткість — параметри.

Трава (AYosypGrassField) малює пучки інстансами (HISM), а матеріали моделей (M_YosypModel) не мають прапорця
«Used with Instanced Static Meshes» — без нього UE підставляє сірий матеріал за замовчуванням. Тому пучки
перефарбовуються цим матеріалом під час гри: колір береться з параметра Color їхнього MI_<Model>_<матеріал>.

Плавна поява: між дистанціями StartCull і EndCull шару (YosypGrassField: 0.6..1.0 від CullDistance) рушій рахує
PerInstanceFadeAmount (1 поруч → 0 на межі), а маска розсипає пучок дизерингом — травинки тануть, а не вискакують.

Редактор закритий:
  ./scripts/run-editor-python.sh scripts/make_foliage_material.py
"""
import unreal

FOLDER = "/Game/Materials/Foliage"
NAME = "M_YosypFoliage"

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def node(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def main():
    path = FOLDER + "/" + NAME
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mat = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)

    color = node(mat, unreal.MaterialExpressionVectorParameter, -500, -200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.2, 0.4, 0.1, 1))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = node(mat, unreal.MaterialExpressionScalarParameter, -500, 0)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.85)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    fade = node(mat, unreal.MaterialExpressionPerInstanceFadeAmount, -700, 300)
    dither = node(mat, unreal.MaterialExpressionMaterialFunctionCall, -400, 300)
    dither.set_editor_property("material_function", unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    mel.connect_material_expressions(fade, "", dither, "Alpha Threshold")
    mel.connect_material_property(dither, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    unreal.log("make_foliage_material: " + path)


main()
