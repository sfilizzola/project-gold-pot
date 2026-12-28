"""Check the assets that point at C++ types: scripts/ue py scripts/verify_renames.py

Every widget and animation blueprint must load, compile and have a renamed parent, and both maps must load with
their actors. A parent is read from the saved asset, so an asset that still relies on a redirect fails too.
"""
import unreal

# The unit sandbox's own widgets keep their names.
KEPT = {"SandboxSetupWidget", "SandboxLogWidget"}
MAPS = {"/Game/Maps/SkirmishArena": "SkirmishArena", "/Game/Maps/SkirmishPreview": "SkirmishCharacter"}


def parent_name(data):
    """The class name out of a tag like /Script/CoreUObject.Class'/Script/Module.Name'."""
    tag = data.get_tag_value("ParentClass") or ""
    return str(tag).rstrip("'").rsplit(".", 1)[-1]


def blueprints(registry):
    for data in registry.get_assets_by_path("/Game", recursive=True):
        name = str(data.asset_name)
        if name.startswith(("WBP_", "ABP_")):
            yield str(data.package_name), data


def main():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    wrong, checked = [], 0
    for path, data in blueprints(registry):
        checked += 1
        parent = parent_name(data)
        asset = unreal.load_asset(path)
        if not asset:
            wrong.append(f"{path}: does not load")
            continue
        unreal.BlueprintEditorLibrary.compile_blueprint(asset)
        if not unreal.BlueprintEditorLibrary.generated_class(asset):
            wrong.append(f"{path}: has no class")
        if not parent or ("Sandbox" in parent and parent not in KEPT):
            wrong.append(f"{path}: parent is '{parent}'")
    if not checked:
        wrong.append("no widget or animation blueprint found")

    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for level, wanted in MAPS.items():
        if not unreal.EditorAssetLibrary.does_asset_exist(level) or not levels.load_level(level):
            wrong.append(f"{level}: does not load")
            continue
        placed = actors.get_all_level_actors()
        # A character saved before its camera arm changed class must still come up with one.
        for actor in placed:
            if isinstance(actor, unreal.SkirmishCharacter):
                arm = actor.get_editor_property("camera_arm")
                if not arm or arm.get_class().get_name() != "SkirmishCameraRigComponent":
                    wrong.append(f"{level}: {actor.get_name()} has camera arm {arm and arm.get_class().get_name()}")
        names = {actor.get_class().get_name() for actor in placed}
        if wanted not in names:
            wrong.append(f"{level}: no {wanted} actor, only {sorted(names)}")

    for line in wrong:
        print(line)
    print(f"RENAMES OK: {checked} blueprints, {len(MAPS)} maps" if not wrong else f"RENAMES FAIL: {len(wrong)}")


main()
