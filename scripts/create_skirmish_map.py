"""Create /Game/Maps/SkirmishArena, the level the editor opens on, with every army model lined up.

Run in a headless or open editor after building the SkirmishSandbox module:
    scripts/ue py scripts/create_skirmish_map.py
The map holds one SkirmishArena actor (floor, walls, sun, sky light) and the lineup: each model standing in its
idle pose, Dwarves on the left, Orcs & Goblins on the right, Elves in front of them and Undead behind. The lineup is for looking
at only; the game removes it when play starts. An existing map keeps everything else and gets the lineup placed again.
"""
import unreal

LEVEL = "/Game/Maps/SkirmishArena"
ARMIES = "/Game/Characters/Armies"
# ASkirmishGameMode destroys actors with this tag.
TAG = "EditorLineup"
# Army folder, label, models from left to right, row X, and side (-1 left, 1 right, 0 centred on Y 0).
LINEUP = [
    ("Dwarves", "DWARVES", ["Commander", "Warrior", "Berserker", "Gate_Warden", "Boar_Rider", "Forge_Golem"], 0, -1),
    ("Orcs_and_Goblins", "ORCS & GOBLINS", ["Worg_Commander", "Battle_Orc", "Goblin_Spearman", "Tuskwall_Orc", "Goblin_Wolf_Rider", "Troll"], 0, 1),
    ("Elves", "ELVES", ["High_Archer", "Woodland_Swordsman_01", "Ranger_02", "Ent"], -600, 0),
    ("Undead", "UNDEAD", ["Skeleton_Archer_03"], 600, 0),
]
SPACING = 360
# From the middle of the arena to the first model of each army.
ARMY_GAP = 350


def place_lineup():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    # The four characters of older maps go too.
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag(TAG) or actor.get_class().get_name() == "SkirmishCharacter":
            actors.destroy_actor(actor)

    def place(cls, label, spot, yaw):
        actor = actors.spawn_actor_from_class(cls, unreal.Vector(*spot))
        if not actor:
            raise RuntimeError(f"Could not place {label}")
        actor.set_actor_label(label)
        actor.set_editor_property("tags", [TAG])
        actor.set_folder_path("Lineup")
        # The editor lifts new actors by their bounds, so set the exact spot afterwards.
        actor.set_actor_location(unreal.Vector(*spot), False, False)
        actor.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=yaw), False)
        return actor

    for folder, title, models, x, side in LINEUP:
        for index, model in enumerate(models):
            path = f"{ARMIES}/{folder}/{model}"
            mesh = unreal.load_asset(f"{path}/SK_{model}")
            idle = unreal.load_asset(f"{path}/A_{model}_Idle")
            if not mesh or not idle:
                raise RuntimeError(f"Missing mesh or idle clip in {path}")
            # Left to right as seen looking along +X; side 0 centres the row on Y 0.
            if side == 0:
                y = (index - (len(models) - 1) / 2) * SPACING
            else:
                step = index if side > 0 else len(models) - 1 - index
                y = side * (ARMY_GAP + step * SPACING)
            # The models face +Y; a yaw of 90 turns them to face the viewer.
            actor = place(unreal.SkeletalMeshActor, f"{title.title()} {model.replace('_', ' ')}", (x, y, 0), 90)
            body = actor.skeletal_mesh_component
            body.set_skeletal_mesh_asset(mesh)
            body.set_cast_shadow(False)
            body.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            body.override_animation_data(idle, True, True, 0.0, 1.0)
            body.set_update_animation_in_editor(True)
        middle = 0 if side == 0 else side * (ARMY_GAP + (len(models) - 1) * SPACING / 2)
        text = place(unreal.TextRenderActor, f"{title.title()} label", (x, middle, 420), 180).text_render
        text.set_editor_property("text", title)
        text.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        text.set_editor_property("world_size", 90.0)

    # The view the level opens with.
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(
        unreal.Vector(-2650, 0, 550), unreal.Rotator(roll=0, pitch=-8, yaw=0))


def create_map():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if assets.does_asset_exist(LEVEL):
        if not levels.load_level(LEVEL):
            raise RuntimeError(f"Could not open {LEVEL}")
    else:
        arena_class = unreal.load_class(None, "/Script/SkirmishSandbox.SkirmishArena")
        if not arena_class:
            raise RuntimeError("Build the SkirmishSandboxEditor target first.")
        if not levels.new_level(LEVEL):
            raise RuntimeError(f"Could not create {LEVEL}")
        arena = actors.spawn_actor_from_class(arena_class, unreal.Vector(0, 0, 0))
        if not arena:
            raise RuntimeError("Could not place the arena")
        arena.set_actor_label("Skirmish Arena")

    place_lineup()
    if not levels.save_current_level():
        raise RuntimeError("Could not save the level")
    unreal.log(f"Saved {LEVEL}")


create_map()
