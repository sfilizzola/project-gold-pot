"""Run inside Unreal Editor to create a separate, editable viewport preview.

The gameplay map and runtime spawning are left unchanged.
"""
import unreal

LEVEL = "/Game/Maps/SkirmishPreview"


def create_preview():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if assets.does_asset_exist(LEVEL):
        unreal.log_warning(f"{LEVEL} already exists. Open it from the Content Browser.")
        return

    character_class = unreal.load_class(None, "/Script/SkirmishSandbox.SkirmishCharacter")
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    if not character_class or not cube:
        raise RuntimeError("Build SkirmishSandboxEditor and reopen the project first.")

    # NewLevel closes the current level. Save your work before running this script.
    if not levels.new_level(LEVEL):
        raise RuntimeError(f"Could not create {LEVEL}")

    blocks = [
        ((0, 0, -50), (20, 20, 1), "Floor"),
        ((0, 1000, 75), (20, .5, 1.5), "Wall North"),
        ((0, -1000, 75), (20, .5, 1.5), "Wall South"),
        ((1000, 0, 75), (.5, 20, 1.5), "Wall East"),
        ((-1000, 0, 75), (.5, 20, 1.5), "Wall West"),
    ]
    for position, scale, label in blocks:
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*position))
        if not actor:
            raise RuntimeError(f"Could not create {label}")
        mesh = actor.get_component_by_class(unreal.StaticMeshComponent)
        mesh.set_static_mesh(cube)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        actor.set_actor_label(label)

    positions = [(-350, -250, 96), (-350, 250, 96), (150, -250, 96), (150, 250, 96)]
    for index, position in enumerate(positions):
        character = actors.spawn_actor_from_class(character_class, unreal.Vector(*position))
        if not character:
            raise RuntimeError(f"Could not create character {index + 1}")
        character.set_actor_label(f"Preview Character {index + 1}")

    sun = actors.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0, 0, 1200),
        unreal.Rotator(pitch=-55, yaw=-35, roll=0)
    )
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1300))
    atmosphere = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    if atmosphere:
        atmosphere.set_actor_label("Preview Sky Atmosphere")
    if sun:
        sun.get_component_by_class(unreal.DirectionalLightComponent).set_editor_property(
            "atmosphere_sun_light", True
        )
        sun.set_actor_label("Preview Sun")
    if sky:
        sky.set_actor_label("Preview Sky")

    if not levels.save_current_level():
        raise RuntimeError("The preview level could not be saved.")

    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    editor.set_level_viewport_camera_info(
        unreal.Vector(-700, -850, 500), unreal.Rotator(pitch=-22, yaw=45, roll=0)
    )
    unreal.log(f"Saved {LEVEL}. This is a viewport preview. Use Entry for the runtime sandbox.")


create_preview()
