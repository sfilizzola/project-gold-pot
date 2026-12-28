"""Imports the HUD portraits and creates any missing widget blueprint in /Game/UI.

Run: scripts/ue py scripts/create_hud_assets.py
Existing assets are left alone, so work done in the widget editor is never overwritten.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "UI")
# What each name prefix is, and where it goes (docs/hud-assets.md).
FOLDERS = {
    "T_Order_": "/Game/UI/Icons",
    "T_Icon_": "/Game/UI/Icons",
    "T_Role_": "/Game/UI/Icons",
    "T_Portrait_": "/Game/UI/Portraits",
    "T_Frame_": "/Game/UI/Frames",
    "T_Emblem_": "/Game/UI/Emblems",
}

for name in sorted(os.listdir(SOURCE)):
    stem, ext = os.path.splitext(name)
    if ext.lower() != ".png":
        continue
    folder = next((target for prefix, target in FOLDERS.items() if stem.startswith(prefix)), None)
    if not folder:
        raise RuntimeError(f"unknown kind of art: {name} (see docs/hud-assets.md)")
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

# The body face for menu text; the display face was imported by hand before.
face = "/Game/UI/Fonts/Alegreya-Variable"
if not unreal.EditorAssetLibrary.does_asset_exist(face):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, "Fonts", "Alegreya-Variable.ttf")
    task.destination_path = "/Game/UI/Fonts"
    task.factory = unreal.FontFileImportFactory()
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not unreal.EditorAssetLibrary.does_asset_exist(face):
        raise RuntimeError("import failed: Alegreya-Variable.ttf")
    print("imported Alegreya-Variable")

report = unreal.SkirmishUIGenLibrary.build_hud_widgets()
print(report)
if "FAILED" in report:
    raise RuntimeError("widget generation failed")
