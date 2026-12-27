"""Run in Unreal with the legacy FBX factory. Only writes the two projectile meshes."""
from pathlib import Path
import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DEST = '/Game/Weapons/Projectiles'
assets = u.EditorAssetLibrary
material = assets.load_asset('/Game/Characters/Armies/M_ArmyVertex')
assert material


def import_weapon(name):
    task = u.AssetImportTask()
    task.filename = str(ROOT / 'SourceArt/Weapons/Projectiles' / (name + '.fbx'))
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    options = u.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    data = options.static_mesh_import_data
    data.auto_generate_collision = False
    data.generate_lightmap_u_vs = False
    data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task.options = options
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh, = task.get_objects()
    assert isinstance(mesh, u.StaticMesh)
    mesh.set_material(0, material)
    assert assets.save_loaded_asset(mesh, False)
    print(name, mesh.get_bounding_box())


for weapon in ('SM_ThrowingAxe', 'SM_ThrowingSpear'):
    import_weapon(weapon)
