"""Export the rigid projectiles from the army masters without saving them."""
import os
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1] / 'SourceArt'
DEST = ROOT / 'Weapons/Projectiles'
DEST.mkdir(parents=True, exist_ok=True)


def export(unit, source, name, ring, frame=None):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'Armies' / unit / (unit.split('/')[-1] + '.blend')))
    assert abs(bpy.context.scene.unit_settings.scale_length - .01) < .00001
    src = bpy.data.objects[source]
    if frame is not None:
        bpy.context.scene.frame_set(frame)
        deps = bpy.context.evaluated_depsgraph_get()
        ev = src.evaluated_get(deps)
        mesh = bpy.data.meshes.new_from_object(ev, depsgraph=deps)
        mesh.transform(ev.matrix_world)
    else:
        mesh = src.data.copy()
    assert mesh.color_attributes.get('Color')
    points = [v.co.copy() for v in mesh.vertices]
    if frame is not None:
        # Turn the arrow so the end weighted to `point` faces +X.
        groups = {g.index: g.name for g in src.vertex_groups}
        by_group = {}
        for v in mesh.vertices:
            best = max(v.groups, key=lambda g: g.weight)
            by_group.setdefault(groups[best.group], []).append(v.co.copy())
        back = sum(by_group['arrow'], Vector()) / len(by_group['arrow'])
        tip = sum(by_group['point'], Vector()) / len(by_group['point'])
        shaft = (tip - back).normalized()
        up = (Vector((0, 0, 1)) - shaft * shaft.z).normalized()
        basis = Matrix((shaft, up.cross(shaft), up))
    else:
        # The first and fourth vertex rings encircle the shaft in both masters.
        def centre(start):
            return sum(points[start:start+ring], Vector()) / ring
        base = centre(0)
        shaft = (centre(3*ring) - base).normalized()
        if source == 'Hatchet_LOD0':
            # The two faces of the axe head start at vertices 36 and 44.
            side = (points[44] - points[36]).normalized()
            forward = side.cross(shaft).normalized()
            if forward.dot(points[40] - base) < 0:
                forward.negate()
            basis = Matrix((forward, shaft.cross(forward), shaft))
        else:
            assert (points[-1] - base).normalized().dot(shaft) > .9999
            side = (points[71] - points[73]).normalized()
            up = shaft.cross(side).normalized()
            basis = Matrix((shaft, up.cross(shaft), up))
    mesh.transform(basis.to_4x4())
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.origin_set(type='ORIGIN_CENTER_OF_VOLUME')
    obj.location = (0, 0, 0)
    # Supply non-degenerate UVs for Unreal's tangent calculation.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=.01)
    bpy.ops.object.mode_set(mode='OBJECT')
    print(name, tuple(obj.dimensions))
    bpy.ops.export_scene.fbx(filepath=str(DEST / (name + '.fbx')), use_selection=True,
        object_types={'MESH'}, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
        use_triangles=True, colors_type='LINEAR', bake_anim=False, path_mode='STRIP')


WEAPONS = [
    ('Dwarves/Berserker', 'Hatchet_LOD0', 'SM_ThrowingAxe', 6, None),
    ('Orcs_and_Goblins/Goblin_Spearman', 'Spear_LOD0', 'SM_ThrowingSpear', 7, None),
    ('Elves/Ranger_02', 'Ranger_02_Arrow_LOD0', 'SM_ElfArrow', 0, 301),
    ('Undead/Skeleton_Archer_03', 'Arrow_LOD0', 'SM_SkeletonArrow', 0, 1),
]
only = [x.strip() for x in os.environ.get('ARMY_PROJECTILES', '').split(',') if x.strip()]
if only:
    known = {w[2] for w in WEAPONS}
    unknown = [x for x in only if x not in known]
    if unknown:
        raise ValueError(f'Unknown ARMY_PROJECTILES: {", ".join(unknown)}')
    WEAPONS = [w for w in WEAPONS if w[2] in set(only)]
for args in WEAPONS:
    export(*args)
