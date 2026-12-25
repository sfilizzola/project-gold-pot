"""Creates /Game/Characters/Stickman/ABP_Stickman and writes its AnimGraph. Run with:

    scripts/ue py scripts/create_stickman_animbp.py -EnablePlugins=AnimBlueprintToolset

The plugin is only needed to write the graph; the saved asset and the game do not use it. The graph is written with
the engine's AnimBlueprintToolset DSL: blend by gait (USandboxAnimInstance::GaitIndex), then attacks (the DefaultSlot
montages) layered from Spine_01 up, so the legs keep moving while a figure swings or shoots.
"""
import json

import unreal

FOLDER, NAME = "/Game/Characters/Stickman", "ABP_Stickman"
PATH = FOLDER + "/" + NAME
MESH = "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged"
TOOLSET = "AnimBlueprintToolset.AnimBlueprintDslToolset"
BLEND = 0.15


def clip(name):
    return '"%s/A_Stickman_%s.A_Stickman_%s"' % (FOLDER, name, name)


GRAPH = """(animgraph `AnimGraph`
  (bind Idle (`SequencePlayer` :`Sequence` %s))
  (bind Walk (`SequencePlayer` :`Sequence` %s :`PlayRate` (`self.PlayRate`)))
  (bind Jog (`SequencePlayer` :`Sequence` %s :`PlayRate` (`self.PlayRate`)))
  (bind Guard (`SequencePlayer` :`Sequence` %s))
  (bind Gait (`BlendListByInt` :`ActiveChildIndex` (`self.GaitIndex`)
    :`BlendPose_0` Idle :`BlendPose_1` Walk :`BlendPose_2` Jog :`BlendPose_3` Guard
    :`BlendTime` [%.2f %.2f %.2f %.2f]))
  (bind Saved (`SaveCachedPose` :`Pose` Gait :`CacheName` "Gait"))
  (bind Legs (`UseCachedPose` :`Cache` "Gait"))
  (bind Arms (`UseCachedPose` :`Cache` "Gait"))
  (bind Attack (`Slot` :`Source` Arms :`SlotName` "DefaultSlot"))
  (bind Body (`LayeredBoneBlend` :`BasePose` Legs :`BlendPoses_0` Attack :`BlendWeights` [1.0]
    :`LayerSetup` [(struct :`BranchFilters` [(struct :`BoneName` "Spine_01" :`BlendDepth` 0)])]))
  (bind Root_0 (`Root` :`Result` Body)))
""" % (clip("Idle"), clip("Walk"), clip("Jog"), clip("Defend"), BLEND, BLEND, BLEND, BLEND)


def call(tool, **args):
    result = unreal.ToolsetRegistry.execute_tool(TOOLSET, tool, json.dumps(args))
    error = result.get_editor_property("error")
    if error or not result.get_editor_property("is_complete"):
        raise RuntimeError("%s failed: %s" % (tool, error or "did not complete"))
    return json.loads(result.get_editor_property("value"))["returnValue"]


def main():
    if not unreal.EditorAssetLibrary.does_asset_exist(PATH):
        factory = unreal.AnimBlueprintFactory()
        factory.set_editor_property("target_skeleton", unreal.load_asset(MESH).get_editor_property("skeleton"))
        factory.set_editor_property("parent_class", unreal.SandboxAnimInstance)
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.AnimBlueprint, factory)
    asset = PATH + "." + NAME
    print("write:", json.dumps(call("Write", assetPath=asset, dsl=GRAPH))[:1500])
    blueprint = unreal.load_asset(PATH)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_asset(PATH)
    print("read back:", call("Read", assetPath=asset)["dsl"])


main()
