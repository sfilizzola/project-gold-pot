"""Create /Game/Maps/SandboxArena: the playable sandbox, visible in the editor.

Run in a headless or open editor after building the SkirmishSandbox module:
    scripts/ue py scripts/create_sandbox_map.py
The map holds one SandboxArena actor (floor, walls, sun, sky light) and four SandboxDummy actors,
one per squad slot. Play uses them as they are. Existing maps of that name are left untouched.
"""
import unreal

LEVEL = "/Game/Maps/SandboxArena"
# Capsule half-height is 96 cm and the floor top is at Z = 0.
DUMMY_SPOTS = [(-350, -250, 98), (-350, 250, 98), (150, -250, 98), (150, 250, 98)]


def create_map():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if assets.does_asset_exist(LEVEL):
        unreal.log_warning(f"{LEVEL} already exists; leaving it untouched.")
        return
    arena_class = unreal.load_class(None, "/Script/SkirmishSandbox.SandboxArena")
    dummy_class = unreal.load_class(None, "/Script/SkirmishSandbox.SandboxDummy")
    if not arena_class or not dummy_class:
        raise RuntimeError("Build the SkirmishSandboxEditor target first.")
    if not levels.new_level(LEVEL):
        raise RuntimeError(f"Could not create {LEVEL}")

    arena = actors.spawn_actor_from_class(arena_class, unreal.Vector(0, 0, 0))
    if not arena:
        raise RuntimeError("Could not place the arena")
    arena.set_actor_label("Sandbox Arena")
    for slot, spot in enumerate(DUMMY_SPOTS):
        dummy = actors.spawn_actor_from_class(dummy_class, unreal.Vector(*spot))
        if not dummy:
            raise RuntimeError(f"Could not place dummy {slot + 1}")
        dummy.set_editor_property("slot", slot)
        dummy.set_actor_label(f"Dummy {slot + 1}")
        # The editor lifts new actors by their bounds, so set the exact spot afterwards.
        dummy.set_actor_location(unreal.Vector(*spot), False, False)
        dummy.set_actor_rotation(unreal.Rotator(0, 0, 0), False)

    if not levels.save_current_level():
        raise RuntimeError("Could not save the level")
    unreal.log(f"Saved {LEVEL}")


create_map()
