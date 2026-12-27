"""The faded look of a Hidden enemy that the unit sandbox shows on request (G).

Run: scripts/ue py scripts/create_ghost_material.py
"""
import unreal

PATH, NAME = "/Game/Characters", "M_Ghost"
asset = f"{PATH}/{NAME}"
if unreal.EditorAssetLibrary.does_asset_exist(asset):
    unreal.EditorAssetLibrary.delete_asset(asset)
material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("used_with_skeletal_mesh", True)
edit = unreal.MaterialEditingLibrary
colour = edit.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -300, 0)
colour.set_editor_property("constant", unreal.LinearColor(0.55, 0.75, 1.0, 1.0))
edit.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
opacity = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 150)
opacity.set_editor_property("r", 0.3)
edit.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
# No recompile here: scripts/ue py has no renderer. The game compiles it when it first loads it.
unreal.EditorAssetLibrary.save_asset(asset)
unreal.log(f"saved {asset}")
