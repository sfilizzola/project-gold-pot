"""Pose helpers for the skeleton rig, shared by bend.py and keys.py. Import with the draft blend open."""
import bpy, math
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

rig = bpy.data.objects["SK_Skeleton_Archer_03"]
meshes = {n: bpy.data.objects[n + "_LOD0"] for n in ("SK_Skeleton_Archer_03", "Bow", "String", "Arrow")}
PB, DB = rig.pose.bones, rig.data.bones
rest_head = {b.name: b.head_local.copy() for b in DB}
rest_tail = {b.name: b.tail_local.copy() for b in DB}


def reset():
    for pb in PB:
        pb.matrix_basis.identity()
    update()


def bow_frame(grip, top, base, nock):
    """Axes of a bow: across, towards the string, up."""
    up = (top - base).normalized()
    back = nock - grip
    back = (back - up * back.dot(up)).normalized()
    return Matrix((back.cross(up), back, up)).transposed()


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
