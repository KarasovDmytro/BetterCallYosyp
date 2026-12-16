"""Creates /Game/Models/_Shared/M_YosypHitFlash: unlit translucent red that a punched character flashes with
(overlay material, UYosypCombatFeedbackSubsystem). Usable on static and skeletal meshes.

Run with the editor closed:  ./scripts/run-editor-python.sh scripts/make_hit_flash.py
"""
import unreal

PATH = "/Game/Models/_Shared/M_YosypHitFlash"
assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

if assets.does_asset_exist(PATH):
    assets.delete_asset(PATH)
material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_YosypHitFlash", "/Game/Models/_Shared", unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
for flag in ("used_with_skeletal_mesh", "used_with_static_lighting"):
    material.set_editor_property(flag, True)

color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -300, 0)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.05, 0.02, 1.0))
mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
opacity = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -300, 200)
opacity.set_editor_property("parameter_name", "Opacity")
opacity.set_editor_property("default_value", 0.5)
mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

mel.recompile_material(material)
assets.save_asset(PATH, only_if_is_dirty=False)
unreal.log("make_hit_flash: %s" % PATH)
