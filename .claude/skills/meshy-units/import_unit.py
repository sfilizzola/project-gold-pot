"""Blender: save a Meshy GLB as a new .blend and draw it under its drawings.

-- <glb> <out.blend> <sheet.png> <front.png> <left.png> <back.png>
"""
import math, sys, tempfile
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

SIZE = 700
glb, out, sheet, *drawings = sys.argv[sys.argv.index("--") + 1:]
out = Path(out).resolve()
if out.exists():
    sys.exit(f"refusing to overwrite {out}")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
bpy.ops.file.pack_all()
for screen in bpy.data.screens:  # Solid view, the default, shows only grey.
    for area in screen.areas:
        if area.type == "VIEW_3D":
            area.spaces.active.shading.type = "MATERIAL"
out.parent.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out))

meshes = [o for o in bpy.data.objects if o.type == "MESH"]
for mesh in meshes:
    mesh.data.calc_loop_triangles()
print("TRIS", sum(len(o.data.loop_triangles) for o in meshes))

corners = [o.matrix_world @ Vector(c) for o in meshes for c in o.bound_box]
low, high = Vector(map(min, zip(*corners))), Vector(map(max, zip(*corners)))
middle, size = (low + high) / 2, max(high - low)

scene = bpy.context.scene
camera = bpy.data.objects.new("review", bpy.data.cameras.new("review"))
scene.collection.objects.link(camera)
scene.camera = camera
camera.data.type = "ORTHO"
camera.data.ortho_scale = size * 1.1
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light = "FLAT"
scene.display.shading.color_type = "TEXTURE"
scene.view_settings.view_transform = "Standard"
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.render.film_transparent = True


def tile(path):
    """Pixels of an image, squared to SIZE on white."""
    image = bpy.data.images.load(str(path))
    image.scale(SIZE, SIZE)
    pixels = np.empty(SIZE * SIZE * 4, np.float32)
    image.pixels.foreach_get(pixels)
    pixels = pixels.reshape(SIZE, SIZE, 4)
    alpha = pixels[..., 3:]
    pixels[..., :3] = pixels[..., :3] * alpha + (1 - alpha)
    pixels[..., 3] = 1
    return pixels


renders = []
with tempfile.TemporaryDirectory() as temp:
    # Same sides as the drawings: front is -Y, and the left view looks from -X.
    for i, yaw in enumerate((0, 270, 180)):
        turn = math.radians(yaw)
        camera.location = middle + Vector((math.sin(turn), -math.cos(turn), 0)) * size * 4
        camera.rotation_euler = (math.pi / 2, 0, turn)
        scene.render.filepath = f"{temp}/{i}.png"
        bpy.ops.render.render(write_still=True)
        renders.append(tile(scene.render.filepath))

# Blender stores rows bottom-up, so the drawings go second to end up on top.
pixels = np.vstack([np.hstack(renders), np.hstack([tile(p) for p in drawings])])
result = bpy.data.images.new("sheet", SIZE * 3, SIZE * 2, alpha=True)
result.pixels.foreach_set(pixels.ravel())
result.filepath_raw = str(Path(sheet).resolve())
result.file_format = "PNG"
result.save()
