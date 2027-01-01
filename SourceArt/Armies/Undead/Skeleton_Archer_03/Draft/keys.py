"""Stage 4 key poses, following the approved Ranger 02 actions on the same bone names.
Saves one action per move with keys only at the key moments, and renders each beside its reference.
Blender --background Skeleton_Archer_03.blend --python keys.py -- <folder for reference sheets>"""
import bpy, json, math, os, sys
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
from posing import *

REF_OUT = sys.argv[sys.argv.index("--") + 1]
OUT = os.path.join(HERE, "Previews", "raw")
scene = bpy.context.scene

# mouth and foot of the quiver at rest
P_QUIVER = [Vector(((x - 176.5) * 175 / 734, -(sx - 150) * 175 / 734, (754 - y) * 175 / 734))
            for x, sx, y in ((81, 66, 142), (144, 122, 366))]

# action: (label, our frame, reference action, reference frame)
KEYS = {
    "Idle": (("rest", 1, "Idle", 1), ("breath in", 31, "Idle", 31)),
    "Walk": (("contact L", 1, "Walk", 1), ("passing", 9, "Walk", 9), ("contact R", 17, "Walk", 17),
             ("passing", 25, "Walk", 25)),
    "Run": (("contact L", 1, "Run", 1), ("flight", 9, "Run", 9), ("contact R", 11, "Run", 11), ("flight", 19, "Run", 19)),
    "Guard": (("low", 1, "Guard", 1), ("breath", 31, "Guard", 31)),
    "Hit": (("before", 1, "Hit", 1), ("impact", 6, "Hit", 6), ("recover", 13, "Hit", 13)),
    "Death": (("struck", 8, "Death", 8), ("buckling", 18, "Death", 18), ("falling", 28, "Death", 28),
              ("down", 47, "Death", 47)),
    # the Elf archers' timing, which Unreal already hides and fires the arrow on; the arrow starts in the fist
    "Shoot": (("ready", 1, "Idle", 1), ("nock", 36, "Shoot", 36), ("anchor", 50, "Shoot", 50),
              ("hold", 57, "Shoot", 57), ("release", 58, "Shoot", 58), ("reach", 65, "Shoot", 13),
              ("ready", 80, "Idle", 1)),
}

with bpy.data.libraries.load(os.path.join(HERE, "../../../Elves/Ranger_02/Ranger_02.blend")) as (src, dst):
    dst.objects = src.objects
    dst.actions = src.actions
ref_objects = [o for o in dst.objects if o]
for o in ref_objects:
    scene.collection.objects.link(o)
ref = next(o for o in ref_objects if o.type == "ARMATURE")
ref_meshes = [o for o in ref_objects if o.type == "MESH" and o.name.endswith("_LOD0")]
RB = ref.data.bones
for track in ref.animation_data.nla_tracks:
    track.mute = True


def ref_pose(action, frame):
    a = bpy.data.actions["A_Ranger_02_" + action]
    ref.animation_data.action = a
    ref.animation_data.action_slot = a.slots[0]
    scene.frame_set(frame)
    update()


def head(name):
    return ref.pose.bones[name].head.copy()


def delta(name):
    """How far a reference bone has turned from its rest."""
    return (ref.pose.bones[name].matrix.to_3x3() @ RB[name].matrix_local.to_3x3().inverted()).normalized()


def orient(name, change):
    update()
    now = (PB[name].matrix.to_3x3() @ DB[name].matrix_local.to_3x3().inverted()).normalized()
    turn(name, (change @ now.inverted()).to_quaternion())


def length(bones, *names):
    return sum(bones[n].length for n in names)


def copy_limb(upper, lower, end, aside=Vector((0, 0, 0))):
    """Put our hand or foot where the reference's is, measured from the shoulder or hip and scaled to our limb."""
    scale = length(DB, upper, lower) / length(RB, upper, lower)
    start, mid, tip = head(upper), head(lower), head(end)
    update()
    if upper.startswith("thigh"):
        target = rest_head[end] + (tip - RB[end].head_local) * scale
    else:
        target = PB[upper].head + (tip - start) * scale + aside
    reach(upper, lower, target, mid - (start + tip) / 2)


def ref_bow():
    return (head("bow_l"), ref.pose.bones["string_top"].tail.copy(), ref.pose.bones["string_base"].tail.copy(),
            head("string_top"))


def pose(action, label):
    reset()
    legs = length(DB, "thigh_l", "calf_l") / length(RB, "thigh_l", "calf_l")
    move = (head("pelvis") - RB["pelvis"].head_local) * legs
    PB["pelvis"].location = DB["pelvis"].matrix_local.to_3x3().inverted() @ move
    for name in ("pelvis", "spine_01", "spine_02", "neck_01", "head", "clavicle_r", "clavicle_l", "tabard"):
        orient(name, delta(name))
    for s in "rl":
        copy_limb("thigh_" + s, "calf_" + s, "foot_" + s)
        orient("foot_" + s, delta("foot_" + s))
        # walking, the held arrow needs to hang clear of the leg
        copy_limb("upperarm_" + s, "lowerarm_" + s, "hand_" + s, Vector((-5, 0, 0) if (action, s) == ("Walk", "r") else (0, 0, 0)))
    # turn the wrist until our bow lies as the reference's does
    want = bow_frame(*ref_bow())
    for _ in range(2):
        now = bow_frame(carried("bow_l", rest_head["bow_l"]), carried("limb_top", rest_tail["string_top"]),
                        carried("limb_base", rest_tail["string_base"]), carried("bow_l", rest_head["string_top"]))
        turn("hand_l", (want @ now.inverted()).to_quaternion())
    grip, top, base, nock = ref_bow()
    drawn = label in ("nock", "anchor", "hold")
    if drawn:
        bent = max(0, (nock - grip).length - (RB["string_top"].head_local - RB["bow_l"].head_local).length)
        across = want.col[0]
        for s, way in (("top", -1), ("base", 1)):
            turn("limb_" + s, Matrix.Rotation(way * math.radians(bent * .3), 3, across).to_quaternion())
        ours = carried("bow_l", rest_head["bow_l"]) + (nock - grip) + Vector((0, 0, 6))
        reach("upperarm_r", "lowerarm_r", ours + (head("hand_r") - nock) + Vector((-4, 10, 0)), (-1, .5, .2))
        aim("hand_r", ours - PB["hand_r"].head)
        restring(ours)
        along = (carried("bow_l", rest_head["bow_l"]) + Vector((0, 0, 6)) - ours).normalized()
        stretch("arrow", ours, ours + along * DB["arrow"].length)
    else:
        restring()
        if label == "release":
            PB["arrow"].scale = (0, 0, 0)       # it has left; the game throws its own
        else:
            hold_arrow()
    if action in ("Walk", "Run"):             # the wrist gives, so the held arrow stays point down
        orient("hand_r", delta("spine_02"))
        hold_arrow()
    if label == "reach":                        # hand above the quiver, nock in the fist, point still inside
        mouth, foot = (carried("spine_02", p) for p in P_QUIVER)
        out = (mouth - foot).normalized()
        fist = mouth + out * 24
        reach("upperarm_r", "lowerarm_r", fist + Vector((-2, -3, 4)), (-1, -.4, .2))
        aim("hand_r", fist - PB["hand_r"].head)
        stretch("arrow", fist, fist - out * DB["arrow"].length)
    # nothing under the floor
    low = min(v.z for verts, _, _ in posed().values() for v in verts)
    if low < 0 or action == "Death":
        PB["pelvis"].location += DB["pelvis"].matrix_local.to_3x3().inverted() @ Vector((0, 0, -low + .3))
        update()
        restring(None if not drawn else carried("hand_r", rest_head["hand_r"]))
        if not drawn and label != "release":
            hold_arrow()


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
cam.data.type, cam.data.ortho_scale, cam.data.clip_end = "ORTHO", 270, 10000
ours_meshes = list(meshes.values())


def shots(stem, show):
    for o in ours_meshes + ref_meshes:
        o.hide_render = o not in show
    for view, az in (("side", 90), ("game", 35)):
        a = math.radians(az)
        target = Vector((0, -20, 95))
        cam.location = target + Vector((math.sin(a), -math.cos(a), .35 if view == "game" else 0)) * 900
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = f"{stem}_{view}.png"
        bpy.ops.render.render(write_still=True)


for o in ref_objects:
    if o.type == "MESH" and o not in ref_meshes:
        o.hide_render = True
saved, report = {}, {}
for action, keys in KEYS.items():
    for i, (label, frame, ref_action, ref_frame) in enumerate(keys):
        ref_pose(ref_action, ref_frame)
        pose(action, label)
        shape = posed()
        report[f"{action} {frame} {label}"] = {
            "lowest_point_cm": round(min(v.z for verts, _, _ in shape.values() for v in verts), 2),
            "bow_through": crossings(shape, "Bow", {"hand_l", "lowerarm_l"}),
            "string_through": crossings(shape, "String", {"hand_r", "fingers_r", "hand_l", "lowerarm_l"}),
            "arrow_through": crossings(shape, "Arrow", {"hand_r", "fingers_r", "lowerarm_r", "hand_l"}),
        }
        print("KEY", action, frame, label, report[f"{action} {frame} {label}"])
        saved.setdefault(action, []).append((frame, {pb.name: pb.matrix_basis.copy() for pb in PB}))
        shots(os.path.join(OUT, f"key_{action}_{i}"), ours_meshes)
        shots(os.path.join(REF_OUT, f"ref_{action}_{i}"), ref_meshes)
json.dump(report, open(os.path.join(HERE, "keys.checks.json"), "w"), indent=2)
json.dump({a: [[k[0], k[1]] for k in v] for a, v in KEYS.items()}, open(os.path.join(OUT, "keys.json"), "w"))

for o in ref_objects:
    bpy.data.objects.remove(o)
for a in list(bpy.data.actions):
    bpy.data.actions.remove(a)
bpy.data.orphans_purge(do_recursive=True)
scene.render.fps = 30
rig.animation_data_create()
for action, keys in saved.items():
    act = bpy.data.actions.new("A_Skeleton_Archer_03_" + action)
    act.use_fake_user = True
    rig.animation_data.action = act
    for frame, basis in keys:
        for pb in PB:
            pb.matrix_basis = basis[pb.name]
            pb.rotation_mode = "QUATERNION"
            for path in ("location", "rotation_quaternion", "scale"):
                pb.keyframe_insert(path, frame=frame, group=pb.name)
# leave the rest pose showing, so the outline renders still measure the model
rig.animation_data.action = None
reset()
for o in ours_meshes:
    o.hide_render = False
bpy.data.objects.remove(cam)
bpy.ops.wm.save_mainfile(compress=True)
print("KEYS SAVED", sorted(a.name for a in bpy.data.actions))
