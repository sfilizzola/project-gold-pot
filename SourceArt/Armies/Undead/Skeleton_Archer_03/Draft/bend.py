"""Stage 3 bend test: four stress poses, checked and rendered from three sides. Poses are not saved.
Blender --background Skeleton_Archer_03.blend --python bend.py"""
import bpy, json, math, os
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Previews", "raw")
scene = bpy.context.scene
rig = bpy.data.objects["SK_Skeleton_Archer_03"]
meshes = {n: bpy.data.objects[n + "_LOD0"] for n in ("SK_Skeleton_Archer_03", "Bow", "String", "Arrow")}
PB, DB = rig.pose.bones, rig.data.bones
rest_head = {b.name: b.head_local.copy() for b in DB}
rest_tail = {b.name: b.tail_local.copy() for b in DB}


def update():
    bpy.context.view_layer.update()


def turn(name, rotation):
    """Rotate a bone about its own head by a rotation given in world axes."""
    update()
    pb = PB[name]
    at = Matrix.Translation(pb.head)
    pb.matrix = at @ rotation.to_matrix().to_4x4() @ at.inverted() @ pb.matrix
    update()


def aim(name, direction):
    update()
    turn(name, (PB[name].tail - PB[name].head).rotation_difference(Vector(direction)))


def reach(upper, lower, target, pole):
    """Two-bone solve: put the end of `lower` on `target`, bending towards `pole`."""
    update()
    start, target = PB[upper].head.copy(), Vector(target)
    a, b = DB[upper].length, DB[lower].length
    line = target - start
    d = min(line.length, a + b - .01)
    along = line.normalized()
    side = (Vector(pole) - along * Vector(pole).dot(along)).normalized()
    x = (a*a - b*b + d*d) / (2*d)
    joint = start + along * x + side * math.sqrt(max(0, a*a - x*x))
    aim(upper, joint - start)
    aim(lower, start + along * d - PB[lower].head)


def carried(bone, point):
    """Where a rest-pose point attached to `bone` is now."""
    update()
    return PB[bone].matrix @ DB[bone].matrix_local.inverted() @ point


def stretch(name, head, tail):
    """Lay a bone from head to tail, lengthening it along its own axis."""
    update()
    rest = DB[name].matrix_local
    swing = (rest_tail[name] - rest_head[name]).rotation_difference(tail - head).to_matrix().to_4x4()
    pb = PB[name]
    pb.matrix = Matrix.Translation(head) @ swing @ rest.to_3x3().to_4x4()
    pb.scale.y = (tail - head).length / DB[name].length
    update()


def restring(nock=None):
    """Keep the string on the limb tips, and on `nock` when drawn."""
    tips = {s: carried("limb_" + s, rest_tail["string_" + s]) for s in ("top", "base")}
    nock = nock or carried("bow_l", rest_head["string_top"])
    for s, tip in tips.items():
        stretch("string_" + s, nock, tip)
    return tips


def hold_arrow():
    """The loose arrow stays in the right fist."""
    update()
    stretch("arrow", carried("hand_r", rest_head["arrow"]), carried("hand_r", rest_tail["arrow"]))


def neutral():
    restring()
    hold_arrow()


def crouch():
    PB["pelvis"].location = DB["pelvis"].matrix_local.to_3x3().inverted() @ Vector((0, 6, -30))
    for bone, angle in (("spine_01", 16), ("spine_02", 14), ("neck_01", -12), ("head", -10)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "X").to_quaternion())
    for s, out in (("r", -1), ("l", 1)):
        foot = PB["foot_" + s]
        reach("thigh_" + s, "calf_" + s, rest_head["foot_" + s], (out * .25, -1, 0))
        aim(foot.name, rest_tail[foot.name] - rest_head[foot.name])
    restring()
    hold_arrow()


def overhead():
    for s, out in (("r", -1), ("l", 1)):
        turn("clavicle_" + s, Matrix.Rotation(math.radians(-18 * out), 3, "Y").to_quaternion())
        aim("upperarm_" + s, (out * .45, -.1, .9))
        aim("lowerarm_" + s, (out * .15, -.15, 1))
    restring()
    hold_arrow()


def twist():
    for bone, angle in (("spine_01", 24), ("spine_02", 28), ("neck_01", -16), ("head", -20)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "Z").to_quaternion())
    restring()
    hold_arrow()


def draw():
    # stand side on, head towards the target
    for bone, angle in (("spine_01", -35), ("spine_02", -40), ("neck_01", 30), ("head", 45)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "Z").to_quaternion())
    update()
    # turn the wrist until the bow stands upright with the string towards the face
    def frame(grip, top, base, nock):
        up = (top - base).normalized()
        back = nock - grip
        back = (back - up * back.dot(up)).normalized()
        return Matrix((back.cross(up), back, up)).transposed()
    # the grip goes straight ahead of the chin, a little to the draw side, so the string clears the skull
    update()
    anchor = PB["head"].head + Vector((-13, -6, 1))
    goal = Vector((anchor.x, PB["upperarm_l"].head.y - 50, anchor.z - 6))   # the arrow rests above the fist
    wrist = goal.copy()
    for _ in range(4):      # turning the wrist moves the grip, so close in on it
        reach("upperarm_l", "lowerarm_l", wrist, (1, 0, -.4))
        now = frame(carried("bow_l", rest_head["bow_l"]), carried("limb_top", rest_tail["string_top"]),
                    carried("limb_base", rest_tail["string_base"]), carried("bow_l", rest_head["string_top"]))
        want = Matrix((Vector((0, 1, 0)).cross(Vector((0, 0, 1))), Vector((0, 1, 0)), Vector((0, 0, 1)))).transposed()
        turn("hand_l", (want @ now.inverted()).to_quaternion())
        wrist += goal - carried("bow_l", rest_head["bow_l"])
    for s, tilt in (("top", 1), ("base", -1)):      # the limbs give under the pull
        turn("limb_" + s, Matrix.Rotation(math.radians(-9 * tilt), 3, "X").to_quaternion())
    update()
    grip = carried("bow_l", rest_head["bow_l"])
    nock = Vector((grip.x, anchor.y, grip.z + 6))
    reach("upperarm_r", "lowerarm_r", nock + Vector((-3, 9, -1)), (-.6, 1, .25))
    aim("hand_r", nock - PB["hand_r"].head)
    restring(nock)
    stretch("arrow", nock, nock + Vector((0, -1, 0)) * DB["arrow"].length)


def posed():
    """World-space vertices and faces of every mesh, and each vertex's main bone."""
    update()
    dg = bpy.context.evaluated_depsgraph_get()
    out = {}
    for name, o in meshes.items():
        me = o.evaluated_get(dg).data
        bones = [o.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name for v in o.data.vertices]
        out[name] = ([v.co.copy() for v in me.vertices], [tuple(p.vertices) for p in me.polygons], bones)
    return out


def crossings(shape, prop, allowed):
    """Bones whose body parts the prop passes through, other than those meant to hold it."""
    body, faces, bones = shape["SK_Skeleton_Archer_03"]
    verts, prop_faces, _ = shape[prop]
    keep = [f for f in faces if bones[f[0]] not in allowed]
    hits = BVHTree.FromPolygons(verts, prop_faces).overlap(BVHTree.FromPolygons(body, keep))
    return sorted({bones[keep[j][0]] for _, j in hits})


scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light, sh.color_type, sh.show_cavity = "STUDIO", "VERTEX", True
scene.view_settings.view_transform = "Standard"
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_x, scene.render.resolution_y = 700, 900
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type, cam.data.ortho_scale = "ORTHO", 300
cam.data.clip_end = 10000

report = {}
for pose in (neutral, crouch, overhead, twist, draw):
    for pb in PB:
        pb.matrix_basis.identity()
    update()
    pose()
    shape = posed()
    name = pose.__name__
    low = min(v.z for verts, _, _ in shape.values() for v in verts)
    tips = {s: carried("limb_" + s, rest_tail["string_" + s]) for s in ("top", "base")}
    loose = max((PB["string_" + s].tail - tip).length for s, tip in tips.items())
    gap = (carried("hand_l", rest_head["bow_l"]) - PB["bow_l"].head).length
    report[name] = {
        "lowest_point_cm": round(low, 2), "string_off_limb_tip_cm": round(loose, 2), "bow_off_hand_cm": round(gap, 2),
        "bow_through": crossings(shape, "Bow", {"hand_l", "lowerarm_l"}),
        "string_through": crossings(shape, "String", {"hand_r", "fingers_r", "hand_l", "lowerarm_l"}),
        "arrow_through": crossings(shape, "Arrow", {"hand_r", "fingers_r", "lowerarm_r", "hand_l"}),
    }
    print(name, report[name])
    for view, az in (("a", 20), ("b", 90), ("c", -100)):
        a = math.radians(az)
        target = Vector((0, -10, 118))
        cam.location = target + Vector((math.sin(a), -math.cos(a), .12)) * 900
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(OUT, f"{name}_{view}.png")
        bpy.ops.render.render(write_still=True)

json.dump(report, open(os.path.join(HERE, "bend.checks.json"), "w"), indent=2)
for name, r in report.items():
    assert r["lowest_point_cm"] > -1.5 and r["string_off_limb_tip_cm"] < .5 and r["bow_off_hand_cm"] < .1, (name, r)
print("BEND PASS")
