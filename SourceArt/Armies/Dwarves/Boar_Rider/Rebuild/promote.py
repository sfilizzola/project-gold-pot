"""Stage 7: write the draft over the master. Meshy's textured material stays, under the former material's name.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/promote.py
"""
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
# The import replaces the former unit's mesh, whose one material slot has this name.
material = bpy.data.objects['SK_Boar_LOD0'].data.materials[0]
material.name = 'Forged | RGB pigment • A metal'
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(HERE.parent / 'Boar_Rider.blend'), compress=True)
print('MASTER', [m.name for m in bpy.data.materials], [i.name for i in bpy.data.images if i.users])
