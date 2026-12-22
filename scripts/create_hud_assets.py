"""Imports the HUD portraits and creates any missing widget blueprint in /Game/UI.

Run: scripts/ue py scripts/create_hud_assets.py
Existing assets are left alone, so work done in the widget editor is never overwritten.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "UI")

for name in sorted(os.listdir(SOURCE)):
    stem, ext = os.path.splitext(name)
    if ext.lower() != ".png":
        continue
    folder = "/Game/UI/Icons" if stem.startswith("T_Order_") else "/Game/UI/Portraits"
    path = f"{folder}/{stem}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        print(f"kept {stem}")
        continue
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, name)
    task.destination_path = folder
    task.automated = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(path)
    if not texture:
        raise RuntimeError(f"import failed: {name}")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    print(f"imported {stem}")

report = unreal.SandboxUIGenLibrary.build_hud_widgets()
print(report)
if "FAILED" in report:
    raise RuntimeError("widget generation failed")
