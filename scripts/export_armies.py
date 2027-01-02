"""Blender background exporter. Run from the checkout. Never saves a Blender scene."""
from pathlib import Path
import json
import os

ROOT = Path(__file__).resolve().parents[1] / "SourceArt/Armies"


def exported_parent(bone, parent):
    return 'spine_02' if bone == 'arrow' else parent


def listed_masters(root, only=()):
    units = json.loads((root / 'units.json').read_text())
    wanted = [u.strip() for u in only if u.strip()]
    known = {unit for names in units.values() for unit in names}
    unknown = [u for u in wanted if u not in known]
    if unknown:
        raise ValueError(f'Unknown army units: {", ".join(unknown)}')
    keep = set(wanted)
    masters = [
        root / army / unit / f'{unit}.blend'
        for army, names in units.items()
        for unit in names
        if not keep or unit in keep
    ]
    if not masters:
        raise RuntimeError(f'No army masters listed in {root / "units.json"}')
    missing = [str(path) for path in masters if not path.is_file()]
    if missing:
        raise FileNotFoundError(f'Missing listed army masters: {", ".join(missing)}')
    return masters


def export(master):
    import bpy

    def select(*objects):
        bpy.ops.object.select_all(action='DESELECT')
        for obj in objects:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = objects[0]

    bpy.ops.wm.open_mainfile(filepath=str(master))
    scene = bpy.context.scene
    unit = master.stem
    out = master.parent.parent / "FBX" / unit
    out.mkdir(exist_ok=True, parents=True)
    assert scene.render.fps == 30 and abs(scene.unit_settings.scale_length - .01) < .00001
    for collection in bpy.data.collections:
        collection.hide_viewport = False
        collection.hide_render = False
    for obj in scene.objects:
        obj.hide_viewport = False
        obj.hide_set(False)
    rigs = sorted((o for o in scene.objects if o.type == 'ARMATURE'), key=lambda o: bool(o.parent))
    actions = list(bpy.data.actions)
    for rig in rigs:
        rig.data.pose_position = 'REST'
        rig.animation_data_clear()
        if rig.name == 'Armature':
            rig.name = 'Source'
    scene.frame_set(1)

    # Build a single export hierarchy, including the rider below the mount's seat.
    def name(rig, bone):
        return ('rider_' if rig.parent else '') + bone

    bpy.ops.object.armature_add(enter_editmode=True, location=(0, 0, 0))
    target = bpy.context.object
    target.name = 'Armature'
    bones = target.data.edit_bones
    bones.remove(bones[0])
    for rig in rigs:
        for src in rig.data.bones:
            dst = bones.new(name(rig, src.name))
            dst.length = src.length
            dst.matrix = rig.matrix_world @ src.matrix_local
    for rig in rigs:
        for src in rig.data.bones:
            dst = bones[name(rig, src.name)]
            parent_name = exported_parent(src.name, src.parent.name if src.parent else None)
            if parent_name:
                dst.parent = bones[name(rig, parent_name)]
            elif rig.parent:
                dst.parent = bones[rig.parent_bone]
    bpy.ops.object.mode_set(mode='OBJECT')
    info = dict(bones=len(target.data.bones), triangles=[], clips={})

    def write(filename, animated):
        result = bpy.ops.export_scene.fbx(
            filepath=str(out / (filename + '.fbx')), use_selection=True,
            object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
            apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
            use_triangles=True, colors_type='LINEAR', bake_anim=animated,
            bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False,
            bake_anim_simplify_factor=0, use_custom_props=False)
        assert 'FINISHED' in result

    for level in range(4):
        parts = [o for o in scene.objects if o.type == 'MESH' and o.name.endswith('_LOD'+str(level))]
        assert len(parts) >= len(rigs)
        for part in parts:
            rig = part.parent
            world = part.matrix_world.copy()
            for group in part.vertex_groups:
                group.name = name(rig, group.name)
            part.modifiers.clear()
            part.parent = None
            part.matrix_world = world
        select(*parts)
        bpy.ops.object.join()
        mesh = parts[0]
        # A unit painted by a texture, not by face colors, brings the texture with it.
        paint = mesh.active_material and next((l.from_node.image for l in mesh.active_material.node_tree.links
                                               if l.to_socket.name == 'Base Color' and l.from_node.type == 'TEX_IMAGE'), None)
        if paint and not level:
            info['texture'] = 'T_'+unit+('.jpg' if paint.file_format == 'JPEG' else '.png')
            paint.save(filepath=str(out / info['texture']))
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        mesh.parent = target
        mesh.modifiers.new('Skin', 'ARMATURE').object = target
        assert mesh.data.color_attributes.get('Color')
        info['triangles'].append(sum(len(p.vertices)-2 for p in mesh.data.polygons))
        select(target, mesh)
        write('SK_'+unit+('_LOD'+str(level) if level else ''), False)

    select(target)
    for rig in rigs:
        rig.data.pose_position = 'POSE'
        rig.animation_data_create()
        for bone in rig.data.bones:
            constraint = target.pose.bones[name(rig, bone.name)].constraints.new('COPY_TRANSFORMS')
            constraint.target = rig
            constraint.subtarget = bone.name
    for move in sorted({a.name.split('_')[-1] for a in actions}):
        for rig in rigs:
            action = bpy.data.actions['A_'+(unit if len(rigs)==1 else rig.name)+'_'+move]
            rig.animation_data.action = action
            rig.animation_data.action_slot = action.slots[0]
        scene.frame_start, scene.frame_end = map(int, action.frame_range)
        scene.frame_set(scene.frame_start)
        info['clips'][move] = scene.frame_end - scene.frame_start
        write('A_'+unit+'_'+move, True)
    (out / 'manifest.json').write_text(json.dumps(info, indent=2)+'\n')


if __name__ == '__main__':
    only = os.environ.get('ARMY_UNITS', '').split(',')
    for path in listed_masters(ROOT, only):
        export(path)
