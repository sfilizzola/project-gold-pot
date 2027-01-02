"""Import Blender exports in Unreal Editor with scripts/ue py scripts/import_armies.py."""
from pathlib import Path
import json
import os
import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'SourceArt/Armies'
BASE = '/Game/Characters/Armies'
TOOLS = u.AssetToolsHelpers.get_asset_tools()
ASSETS = u.EditorAssetLibrary
SK = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)


def material():
    name = 'M_ArmyVertex'
    if ASSETS.does_asset_exist(BASE+'/'+name):
        return ASSETS.load_asset(BASE+'/'+name)
    mat = TOOLS.create_asset(name, BASE, u.Material, u.MaterialFactoryNew())
    edit = u.MaterialEditingLibrary
    color = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -380, 0)
    assert edit.connect_material_property(color, '', u.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_property(color, 'A', u.MaterialProperty.MP_METALLIC)
    edit.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    assert ASSETS.save_loaded_asset(mat, False)
    return mat


def textured(path, dest, unit):
    """A material of its own for a unit that brings a texture."""
    task = u.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(path), dest, path.stem
    task.automated = task.replace_existing = task.save = True
    TOOLS.import_asset_tasks([task])
    name = 'M_'+unit
    # It points at the texture just imported, so it is built only once. Rebuilding its graph crashes the editor.
    if ASSETS.does_asset_exist(dest+'/'+name):
        return ASSETS.load_asset(dest+'/'+name)
    texture = ASSETS.load_asset(dest+'/'+path.stem)
    mat = TOOLS.create_asset(name, dest, u.Material, u.MaterialFactoryNew())
    edit = u.MaterialEditingLibrary
    sample = edit.create_material_expression(mat, u.MaterialExpressionTextureSample, -380, 0)
    sample.set_editor_property('texture', texture)
    assert edit.connect_material_property(sample, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
    edit.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    assert ASSETS.save_loaded_asset(mat, False)
    return mat


def read(path, dest, skeleton=None):
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = dest
    task.destination_name = path.stem
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    options = u.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.import_as_skeletal = True
    options.import_materials = False
    options.import_textures = False
    options.create_physics_asset = False
    options.import_mesh = skeleton is None
    options.import_animations = skeleton is not None
    if skeleton:
        options.skeleton = skeleton
        options.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
    else:
        options.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
        data = options.skeletal_mesh_import_data
        data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
        data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task.options = options
    TOOLS.import_asset_tasks([task])
    print('IMPORTED', task.imported_object_paths)
    return next(obj for obj in task.get_objects() if isinstance(obj, u.AnimSequence if skeleton else u.SkeletalMesh))


def assign_material(mesh, mat):
    slots = mesh.get_editor_property('materials')
    assert len(slots) == 1
    slot = slots[0]
    slot.set_editor_property('material_interface', mat)
    mesh.set_editor_property('materials', [slot])
    assert mesh.get_editor_property('materials')[0].get_editor_property('material_interface') == mat


def build(path, mat):
    unit = path.parent.name
    dest = BASE+'/'+path.parents[2].name+'/'+unit
    info = json.loads(path.read_text())
    stem = 'SK_'+unit
    mesh = read(path.with_name(stem+'.fbx'), dest)
    print('BONES',len(SK.list_bones(mesh)),info['bones'])
    assert len(SK.list_bones(mesh)) == info['bones']
    for i in range(1,4):
        assert SK.import_lod(mesh, i, str(path.with_name(stem+'_LOD'+str(i)+'.fbx'))) == i
    print('LEVELS', [SK.get_num_verts(mesh, i) for i in range(4)])
    assign_material(mesh, textured(path.with_name(info['texture']), dest, unit) if 'texture' in info else mat)
    assert ASSETS.save_loaded_asset(mesh.get_editor_property('skeleton'), False)
    assert ASSETS.save_loaded_asset(mesh, False)
    for move, frames in info['clips'].items():
        seq = read(path.with_name('A_'+unit+'_'+move+'.fbx'), dest, mesh.get_editor_property('skeleton'))
        assert abs(seq.get_play_length()*30 - frames) < .01
        assert ASSETS.save_loaded_asset(seq, False)
    print('COMPLETE',unit)


u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
print('MODE',u.SystemLibrary.get_console_variable_bool_value('Interchange.FeatureFlags.Import.FBX'))
mat = material()
manifests = sorted(ROOT.glob('*/FBX/*/manifest.json'))
only = [x.strip() for x in os.environ.get('ARMY_UNITS', '').split(',') if x.strip()]
if only:
    known = {m.parent.name for m in manifests}
    unknown = [x for x in only if x not in known]
    if unknown:
        raise ValueError(f'Unknown ARMY_UNITS: {", ".join(unknown)}')
    manifests = [m for m in manifests if m.parent.name in set(only)]
for manifest in manifests:
    build(manifest, mat)
