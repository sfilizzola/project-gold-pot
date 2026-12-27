"""Export the two rigid weapons from the army bind poses without saving the masters."""
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1] / 'SourceArt'
DEST = ROOT / 'Weapons/Projectiles'
DEST.mkdir(parents=True, exist_ok=True)


def export(unit, source, name, ring):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'Armies' / unit / (unit.split('/')[-1] + '.blend')))
    assert abs(bpy.context.scene.unit_settings.scale_length - .01) < .00001
    mesh = bpy.data.objects[source].data.copy()
    assert mesh.color_attributes.get('Color')
    # The first and fourth vertex rings encircle the shaft in both masters.
    points = [v.co.copy() for v in mesh.vertices]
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


export('Dwarves/Berserker', 'Hatchet_LOD0', 'SM_ThrowingAxe', 6)
export('Orcs_and_Goblins/Goblin_Spearman', 'Spear_LOD0', 'SM_ThrowingSpear', 7)
