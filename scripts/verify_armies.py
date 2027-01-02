"""Reload the saved army packages and sample every animation frame in Unreal."""
from pathlib import Path
import unreal as u
import json

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'SourceArt/Armies'
base = '/Game/Characters/Armies'
material = u.load_asset(base+'/M_ArmyVertex')
assert material
sk = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
options = u.AnimPoseEvaluationOptions()
poses = u.AnimPoseExtensions
total = 0
for manifest in sorted(root.glob('*/FBX/*/manifest.json')):
    folder = manifest.parent
    unit = folder.name
    dest = base+'/'+folder.parents[1].name+'/'+unit+'/'
    data = json.loads(manifest.read_text())
    mesh = u.load_asset(dest+'SK_'+unit)
    skeleton = mesh.get_editor_property('skeleton')
    bones = sk.list_bones(mesh)
    assert len(bones) == data['bones']
    bone_names = {str(b.get_editor_property('name')) for b in bones}
    tracked = [b for b in ('head', 'hand_r') if b in bone_names]
    assert mesh.has_vertex_colors()
    assert sk.get_lod_count(mesh) == 4
    vertices = [sk.get_num_verts(mesh, i) for i in range(4)]
    assert vertices[0] > vertices[1] > vertices[2] > vertices[3] > 0
    slots = mesh.get_editor_property('materials')
    wanted = u.load_asset(dest+'M_'+unit) if 'texture' in data else material
    assert wanted and len(slots) == 1 and slots[0].get_editor_property('material_interface') == wanted
    print('CHECK', unit, vertices)
    for move, frames in data['clips'].items():
        seq = u.load_asset(dest+'A_'+unit+'_'+move)
        assert seq.get_editor_property('skeleton') == skeleton
        assert abs(seq.get_play_length()*30 - frames) < .01
        total += 1
        samples = set()
        for frame in range(frames+1):
            pose = poses.get_anim_pose_at_frame(seq, frame, options)
            samples.add(tuple(round(v, 4) for b in tracked
                for v in poses.get_bone_pose(pose, b, u.AnimPoseSpaces.WORLD).translation.to_tuple()))
        assert len(samples) > 1, (unit, move, 'static pose')
print('VERIFIED',total,'sequences')
