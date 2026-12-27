"""Creates ABP_<unit> beside each army mesh and writes its AnimGraph. Run with:

    scripts/ue py scripts/create_army_animbps.py -EnablePlugins=AnimBlueprintToolset

The graph is the Stickman's (scripts/create_stickman_animbp.py): blend by gait, then attacks (the DefaultSlot montages)
layered over the upper body. A rider attacks from its own spine, so the mount's legs and head keep their gait.
"""
import json

import unreal

BASE = "/Game/Characters/Armies"
TOOLSET = "AnimBlueprintToolset.AnimBlueprintDslToolset"
BLEND = 0.15
UNITS = {
    "Dwarves": {"Commander": "spine_01", "Warrior": "spine_01", "Berserker": "spine_01", "Boar_Rider": "rider_spine_01"},
    "Orcs_and_Goblins": {"Worg_Commander": "rider_spine_01", "Battle_Orc": "spine_01",
                         "Goblin_Spearman": "spine_01", "Troll": "spine_01"},
}

GRAPH = """(animgraph `AnimGraph`
  (bind Idle (`SequencePlayer` :`Sequence` {idle}))
  (bind Walk (`SequencePlayer` :`Sequence` {walk} :`PlayRate` (`self.PlayRate`)))
  (bind Jog (`SequencePlayer` :`Sequence` {run} :`PlayRate` (`self.PlayRate`)))
  (bind Guard (`SequencePlayer` :`Sequence` {guard}))
  (bind Gait (`BlendListByInt` :`ActiveChildIndex` (`self.GaitIndex`)
    :`BlendPose_0` Idle :`BlendPose_1` Walk :`BlendPose_2` Jog :`BlendPose_3` Guard
    :`BlendTime` [{blend:.2f} {blend:.2f} {blend:.2f} {blend:.2f}]))
  (bind Saved (`SaveCachedPose` :`Pose` Gait :`CacheName` "Gait"))
  (bind Legs (`UseCachedPose` :`Cache` "Gait"))
  (bind Arms (`UseCachedPose` :`Cache` "Gait"))
  (bind Attack (`Slot` :`Source` Arms :`SlotName` "DefaultSlot"))
  (bind Body (`LayeredBoneBlend` :`BasePose` Legs :`BlendPoses_0` Attack :`BlendWeights` [1.0]
    :`LayerSetup` [(struct :`BranchFilters` [(struct :`BoneName` "{spine}" :`BlendDepth` 0)])]))
  (bind Root_0 (`Root` :`Result` Body)))
"""


def call(tool, **args):
    result = unreal.ToolsetRegistry.execute_tool(TOOLSET, tool, json.dumps(args))
    error = result.get_editor_property("error")
    if error or not result.get_editor_property("is_complete"):
        raise RuntimeError("%s failed: %s" % (tool, error or "did not complete"))
    return json.loads(result.get_editor_property("value"))["returnValue"]


def build(army, unit, spine):
    folder = "%s/%s/%s" % (BASE, army, unit)
    name = "ABP_" + unit
    path = folder + "/" + name

    def clip(move):
        asset = "A_%s_%s" % (unit, move)
        return '"%s/%s.%s"' % (folder, asset, asset)

    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        factory = unreal.AnimBlueprintFactory()
        mesh = unreal.load_asset("%s/SK_%s" % (folder, unit))
        factory.set_editor_property("target_skeleton", mesh.get_editor_property("skeleton"))
        factory.set_editor_property("parent_class", unreal.SandboxAnimInstance)
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.AnimBlueprint, factory)
    graph = GRAPH.format(idle=clip("Idle"), walk=clip("Walk"), run=clip("Run"), guard=clip("Guard"),
                         blend=BLEND, spine=spine)
    call("Write", assetPath=path + "." + name, dsl=graph)
    unreal.BlueprintEditorLibrary.compile_blueprint(unreal.load_asset(path))
    unreal.EditorAssetLibrary.save_asset(path)
    print("BUILT", path)


for army, units in UNITS.items():
    for unit, spine in units.items():
        build(army, unit, spine)
