"""Gray and color review renders of the finished model. Blender --background <blend> --python <this file>"""
import bpy, math, os
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Previews", "raw")
K = 175 / 734
scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light, sh.color_type, sh.single_color, sh.show_cavity = "STUDIO", "SINGLE", (.5, .5, .5), True
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.clip_start, cam.data.clip_end = 1, 10000


def shot(name, location, target, w, h, ortho=None, lens=50):
    cam.location = location
    cam.rotation_euler = (Vector(target) - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.type = "ORTHO" if ortho else "PERSP"
    cam.data.sensor_fit = "AUTO"
    if ortho:
        cam.data.ortho_scale = ortho
    cam.data.lens = lens
    scene.render.resolution_x, scene.render.resolution_y = w, h
    scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)


# overlay views: same world window as the drawing crops
for name, az, axis, width in (("front", 0, 176.5, 398), ("side", 270, 150, 395), ("back", 180, 243, 425)):
    a = math.radians(az)
    right, back = Vector((math.cos(a), math.sin(a), 0)), Vector((math.sin(a), -math.cos(a), 0))
    centre = right * ((width / 2 - axis) * K) + Vector((0, 0, (754 - 382) * K))
    shot(name, centre + back * 1000, centre, width * 2, 764 * 2, ortho=764 * K)
for i, az in enumerate((35, 125, 215, 305)):
    a = math.radians(az)
    shot(f"turn{i}", (700*math.sin(a), -700*math.cos(a), 190), (0, 0, 92), 500, 800, ortho=230)
shot("follow", (60, 420, 330), (0, -60, 95), 900, 800)

# color: same cameras as the overlays, then a three-quarter head and the weapons alone
scene.render.engine = "BLENDER_EEVEE"
world = scene.world = bpy.data.worlds.new("w")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (1, 1, 1, 1)
world.node_tree.nodes["Background"].inputs["Strength"].default_value = .55
sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
sun.data.energy = 2.2
sun.rotation_euler = (math.radians(45), 0, math.radians(-30))
scene.collection.objects.link(sun)
for name, az, axis, width in (("front", 0, 176.5, 398), ("side", 270, 150, 395), ("back", 180, 243, 425)):
    a = math.radians(az)
    right, back = Vector((math.cos(a), math.sin(a), 0)), Vector((math.sin(a), -math.cos(a), 0))
    centre = right * ((width / 2 - axis) * K) + Vector((0, 0, (754 - 382) * K))
    sun.rotation_euler.z = math.radians(az - 30)
    shot("color_" + name, centre + back * 1000, centre, width * 2, 764 * 2, ortho=764 * K)
for i, az in enumerate((35, 125, 215, 305)):
    a = math.radians(az)
    shot(f"color_turn{i}", (700*math.sin(a), -700*math.cos(a), 190), (0, 0, 92), 500, 800, ortho=230)
sun.rotation_euler.z = math.radians(-30)
shot("color_head", (-170, -260, 185), (0, 0, 155), 700, 700, ortho=52)
body = bpy.data.objects["SK_Skeleton_Archer_03_LOD0"]
body.hide_render = True
for i, az in enumerate((20, 75)):
    a = math.radians(az)
    shot(f"color_weapon{i}", (700*math.sin(a), -700*math.cos(a), 150), (0, 0, 95), 700, 900, ortho=200)
body.hide_render = False
scene.render.engine = "BLENDER_WORKBENCH"

# formation beside existing masters
x = 110
for path in ("Elves/Ranger_02/Ranger_02.blend", "Orcs_and_Goblins/Goblin_Spearman/Goblin_Spearman.blend"):
    blend = os.path.join(HERE, "..", "..", "..", path)
    with bpy.data.libraries.load(blend) as (src, dst):
        dst.objects = src.objects
    top = [o for o in dst.objects if o]
    for o in top:
        scene.collection.objects.link(o)
        o.hide_render = not (o.type == "MESH" and o.name.endswith("_LOD0"))
    for o in top:
        if o.parent is None:
            o.location.x += x
    x += 130
shot("formation", (130, -1200, 200), (130, 0, 95), 1200, 700, ortho=420)
