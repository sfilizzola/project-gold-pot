"""Stage 7: write the draft over the master, with the army's material in place of Meshy's textured one.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/promote.py
"""
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
NAME = 'Forged | RGB pigment • A metal'  # taken from the former master, so the import finds the same slot

with bpy.data.libraries.load(str(HERE / 'Original.blend')) as (_, wanted):
    wanted.materials = [NAME]
for mesh in bpy.data.meshes:
    mesh.materials.clear()
    mesh.materials.append(bpy.data.materials[NAME])
bpy.data.orphans_purge(do_local_ids=True, do_recursive=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(HERE.parent / 'Boar_Rider.blend'), compress=True)
print('MASTER', [m.name for m in bpy.data.materials], [i.name for i in bpy.data.images])
