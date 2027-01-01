"""Stage 6: three simpler copies of the model, checked through every action and rendered beside LOD0.
Run after keys.py, from review.py. Blender --background Skeleton_Archer_03.blend --python lods.py -- <render folder>"""
import bmesh, bpy, json, math, os, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import posing
from posing import rig, meshes, crossings, posed

OUT = sys.argv[sys.argv.index("--") + 1]
scene = bpy.context.scene
RANGE = {0: (6000, 10000), 1: (2000, 3000), 2: (800, 1400), 3: (300, 600)}
# level: (triangles per mesh, parts smaller than this many cm are dropped)
TARGET = {1: ({"SK_Skeleton_Archer_03": 2200, "Bow": 240, "String": 80, "Arrow": 80}, 1.5),
          2: ({"SK_Skeleton_Archer_03": 900, "Bow": 120, "String": 48, "Arrow": 40}, 4),
          3: ({"SK_Skeleton_Archer_03": 400, "Bow": 110, "String": 40, "Arrow": 24}, 6)}
full = dict(meshes)


def triangles(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.polygons)


def drop_small(mesh, limit):
    bm = bmesh.new()
    bm.from_mesh(mesh)
    seen = set()
    for v in list(bm.verts):
        if v in seen:
            continue
        part, stack = [v], [v]
        seen.add(v)
        while stack:
            for e in stack.pop().link_edges:
                for b in e.verts:
                    if b not in seen:
                        seen.add(b)
                        part.append(b)
                        stack.append(b)
        if max(max(a.co[i] for a in part) - min(a.co[i] for a in part) for i in range(3)) < limit:
            bmesh.ops.delete(bm, geom=part, context="VERTS")
    bm.to_mesh(mesh)
    bm.free()


def simplify(source, name, target, small):
    o = source.copy()
    o.data = source.data.copy()
    o.name = o.data.name = name
    o.modifiers.clear()
    if not name.startswith(("String", "Arrow")):
        drop_small(o.data, small)
    scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    free = o.vertex_groups.new(name="_free")    # the sole contact points stay where they are
    free.add([v.index for v in o.data.vertices if v.co.z > 1.5], 1, "REPLACE")
    m = o.modifiers.new("d", "DECIMATE")
    m.vertex_group = free.name
    m.ratio, m.use_collapse_triangulate = min(1, target / triangles(o.data)), True
    bpy.ops.object.modifier_apply(modifier="d")
    o.vertex_groups.remove(o.vertex_groups["_free"])
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.dissolve_degenerate(bm, dist=.01, edges=bm.edges)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_area() < 1e-6], context="FACES_ONLY")
    bm.to_mesh(o.data)
    bm.free()
    o.modifiers.new("Armature", "ARMATURE").object = rig
    for v in o.data.vertices:
        assert 0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 1e-3, (name, v.index)
    assert "Color" in o.data.color_attributes, name
    return o


levels = {0: full}
for level, (targets, small) in TARGET.items():
    collection = bpy.data.collections.new(f"LOD{level}")
    scene.collection.children.link(collection)
    levels[level] = {}
    for key, source in full.items():
        o = simplify(source, f"{key}_LOD{level}", targets[key], small)
        scene.collection.objects.unlink(o)
        collection.objects.link(o)
        levels[level][key] = o
counts = {level: {k: triangles(o.data) for k, o in parts.items()} for level, parts in levels.items()}


def show(level):
    for n, parts in levels.items():
        for o in parts.values():
            o.hide_render = n != level
    meshes.update(levels[level])            # posed() and crossings() now measure this level


def play(action, frame):
    a = bpy.data.actions["A_Skeleton_Archer_03_" + action]
    rig.animation_data.action = a
    rig.animation_data.action_slot = a.slots[0]
    scene.frame_set(frame)
    posing.update()


# the motion checks at every level: floor, planted travel, bow, string and arrow against the body
report = {}
actions = sorted(a.name.rsplit("_", 1)[1] for a in bpy.data.actions)
for level in levels:
    show(level)
    result = {"triangles": counts[level], "total": sum(counts[level].values())}
    for action in actions:
        end = int(bpy.data.actions["A_Skeleton_Archer_03_" + action].frame_range[1])
        low, through, feet = 1e9, {}, []
        for frame in range(1, end + 1):
            play(action, frame)
            shape = posed()
            low = min(low, min(v.z for verts, _, _ in shape.values() for v in verts))
            body, _faces, bones = shape["SK_Skeleton_Archer_03"]
            feet.append({s: [v for b, v in zip(bones, body) if b == "foot_" + s] for s in "rl"})
            for prop, allowed in (("Bow", {"hand_l", "lowerarm_l"}), ("String", {"hand_r", "fingers_r", "hand_l", "lowerarm_l"}),
                                  ("Arrow", {"hand_r", "fingers_r", "lowerarm_r", "hand_l"})):
                if prop == "Arrow" and rig.pose.bones["arrow"].scale.length < .1:
                    continue
                for bone in crossings(shape, prop, allowed):
                    through.setdefault(f"{prop} {bone}", []).append(frame)
        result[action] = {"lowest_cm": round(low, 2), "crossings": through}
        if action in ("Walk", "Run"):
            slide = 0
            for s in "rl":
                steps = []
                for a, b in zip(feet, feet[1:]):
                    down = [q.y - p.y for p, q in zip(a[s], b[s]) if p.z < .8 and q.z < .8]
                    if down:
                        steps.append(sum(down) / len(down))
                assert steps, (level, action, s, "never planted")
                middle = sorted(steps)[len(steps) // 2]
                slide = max(slide, max(abs(v - middle) for v in steps))
            result[action]["slide_cm_per_frame"] = round(slide, 2)
            result[action]["airborne_frames"] = [i + 1 for i, f in enumerate(feet)
                                                 if min(v.z for s in "rl" for v in f[s]) > .8]
    report[f"LOD{level}"] = result
    print("LOD", level, result["total"], {a: result[a] for a in actions})
json.dump(report, open(os.path.join(HERE, "lods.checks.json"), "w"), indent=2)

# the same poses at every level, for the comparison sheet
scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light, sh.color_type, sh.show_cavity = "STUDIO", "VERTEX", True
scene.view_settings.view_transform = "Standard"
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_x, scene.render.resolution_y = 500, 560
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type, cam.data.ortho_scale, cam.data.clip_end = "ORTHO", 230, 10000
a = math.radians(35)
target = Vector((0, -10, 95))
cam.location = target + Vector((math.sin(a), -math.cos(a), .35)) * 900
cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
for level in levels:
    show(level)
    for i, (action, frame) in enumerate((("Idle", 1), ("Walk", 1), ("Shoot", 50))):
        play(action, frame)
        scene.render.filepath = os.path.join(OUT, f"lod{level}_{i}.png")
        bpy.ops.render.render(write_still=True)

show(0)
meshes.update(full)
for level, parts in levels.items():
    for o in parts.values():
        o.hide_render = False
        o.hide_set(level != 0)
rig.animation_data.action = None
posing.reset()
bpy.data.objects.remove(cam)
bpy.ops.wm.save_mainfile(compress=True)

bad = [f"LOD{n} {sum(c.values())}" for n, c in counts.items() if not RANGE[n][0] <= sum(c.values()) <= RANGE[n][1]]
assert not bad, ("triangle range", bad, counts)
print("LOD COUNTS", counts)
