"""Stage 4 key poses, following the approved Ranger 02 actions on the same bone names.
Renders the key poses beside their references, then saves every frame of each action (stage 5).
Blender --background Skeleton_Archer_03.blend --python keys.py -- <folder for reference sheets>
MOTION=<folder> also renders every frame of both, for videos.py."""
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

with bpy.data.libraries.load(os.path.join(HERE, "../../Elves/Ranger_02/Ranger_02.blend")) as (src, dst):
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
        target = rest_head[end] + (tip - RB[end].head_local) * scale + aside
    else:
        target = PB[upper].head + (tip - start) * scale + aside
    reach(upper, lower, target, mid - (start + tip) / 2)


def ref_bow():
    return (head("bow_l"), ref.pose.bones["string_top"].tail.copy(), ref.pose.bones["string_base"].tail.copy(),
            head("string_top"))


def soles(verts):
    """Lowest point of each foot."""
    low = {}
    for bone, v in verts:
        if bone in ("foot_r", "foot_l"):
            low[bone] = min(low.get(bone, 1e9), v.z)
    return low


def ref_verts():
    deps = bpy.context.evaluated_depsgraph_get()
    for o in ref_meshes:
        names = [g.name for g in o.vertex_groups]
        mesh = o.evaluated_get(deps).data
        for v, rest in zip(mesh.vertices, o.data.vertices):
            if rest.groups:
                yield names[max(rest.groups, key=lambda g: g.weight).group], o.matrix_world @ v.co


def pose(action, label):
    reset()
    legs = length(DB, "thigh_l", "calf_l") / length(RB, "thigh_l", "calf_l")
    move = (head("pelvis") - RB["pelvis"].head_local) * legs
    PB["pelvis"].location = DB["pelvis"].matrix_local.to_3x3().inverted() @ move
    for name in ("pelvis", "spine_01", "spine_02", "neck_01", "head", "clavicle_r", "clavicle_l", "tabard"):
        orient(name, delta(name))
    ref_soles = soles(ref_verts())
    for _ in range(4):
        short = 0
        for s in "rl":
            lift = 0
            for i in range(1 if action == "Death" else 3):   # our sole stays as high off the floor as the reference's
                copy_limb("thigh_" + s, "calf_" + s, "foot_" + s, Vector((0, SLIDE.get((action, s), {}).get(scene.frame_current, 0), lift)))
                orient("foot_" + s, delta("foot_" + s))
                if action == "Death":
                    break
                body, _faces, bones = posed()["SK_Skeleton_Archer_03"]
                off = soles(zip(bones, body))["foot_" + s] - .3 - ref_soles["foot_" + s] * legs
                lift -= off
            if action != "Death":
                short = max(short, off)
        if short < .1:
            break
        # a straight leg cannot reach the floor: lower the hips instead
        PB["pelvis"].location += DB["pelvis"].matrix_local.to_3x3().inverted() @ Vector((0, 0, -short - .2))
    for s in "rl":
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
            PB["arrow"].scale = (.001, .001, .001)  # zero imports into Unreal as infinite       # it has left; the game throws its own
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
    if action == "Death":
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
def foot_verts():
    body, _faces, bones = posed()["SK_Skeleton_Archer_03"]
    return {s: [v.copy() for b, v in zip(bones, body) if b == "foot_" + s] for s in "rl"}


def unslide(action, end):
    """Fore-and-aft ankle correction per frame so a planted sole passes backwards at one steady speed."""
    feet = []
    for frame in range(1, end):         # the last frame repeats the first
        ref_pose(action, frame)
        pose(action, "")
        feet.append(foot_verts())
    n = end - 1
    for s in "rl":
        step = {}                       # frame index -> how far the planted sole travelled into it
        for i in range(n):
            down = [q.y - p.y for p, q in zip(feet[i - 1][s], feet[i][s]) if p.z < .8 and q.z < .8]
            if down:
                step[i] = sum(down) / len(down)
        speed = sorted(step.values())[len(step) // 2]
        fixed = {}
        first = next(i for i in range(n) if i in step and (i - 1) % n not in step)
        run = []
        for k in range(n + 1):
            i = (first + k) % n
            if k < n and i in step:
                if not run:
                    run = [((i - 1) % n, 0)]
                run.append((i, run[-1][1] + speed - step[i]))
            elif run:
                middle = sum(c for _, c in run) / len(run)
                fixed.update({j: c - middle for j, c in run})
                run = []
        for i in range(n):              # in the air, ease from one footfall's correction to the next
            if i not in fixed:
                a = next(k for k in range(1, n) if (i - k) % n in fixed)
                b = next(k for k in range(1, n) if (i + k) % n in fixed)
                SWING.setdefault((s, action), {})[i] = fixed[(i - a) % n] + (fixed[(i + b) % n] - fixed[(i - a) % n]) * a / (a + b)
        fixed.update(SWING.get((s, action), {}))
        found = {i + 1: c for i, c in fixed.items()}
        found[end] = found[1]
        total = SLIDE.get((action, s), {})
        SLIDE[(action, s)] = {f: total.get(f, 0) + c for f, c in found.items()}


SLIDE, SWING = {}, {}
for action, end in (("Walk", 33), ("Run", 21)):
    for _ in range(3):
        SWING.clear()
        unslide(action, end)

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

LENGTH = {"Idle": 61, "Walk": 33, "Run": 21, "Guard": 61, "Hit": 22, "Death": 47, "Shoot": 80}
RIGHT = ("clavicle_r", "upperarm_r", "lowerarm_r", "hand_r", "fingers_r", "thumb_r")
MOTION = os.environ.get("MOTION")


def snapshot():
    return {pb.name: pb.matrix_basis.copy() for pb in PB}


def held():
    """Where the arrow sits in the right hand."""
    update()
    return PB["hand_r"].matrix.inverted() @ PB["arrow"].matrix


def smooth(f, a, b):
    t = min(1, max(0, (f - a) / (b - a)))
    return t * t * (3 - 2 * t)


# the shot: the draw follows the reference frame by frame, the rest moves between the approved keys
shoot_keys = {}
for label, frame, ref_action, ref_frame in KEYS["Shoot"]:
    ref_pose(ref_action, ref_frame)
    pose("Shoot", label)
    shoot_keys[frame] = (snapshot(), held())


def place(basis):
    for pb in PB:
        pb.matrix_basis = basis[pb.name]
    update()


def between(body, right):
    """Blend two key poses, the right arm on its own clock, then hang the arrow and string on the result."""
    (a, b, t), (c, d, u) = body, right
    for pb in PB:
        x, y, w = (c, d, u) if pb.name in RIGHT else (a, b, t)
        pb.matrix_basis = shoot_keys[x][0][pb.name].lerp(shoot_keys[y][0][pb.name], w)
    restring()


def bow_out(t):
    """Swing the drawing hand out to its own side half way between two keys."""
    update()
    bulge = math.sin(math.pi * t)
    if bulge < .01:
        return
    hand = PB["hand_r"].matrix.to_3x3()
    elbow = PB["lowerarm_r"].head - (PB["upperarm_r"].head + PB["hand_r"].head) / 2
    reach("upperarm_r", "lowerarm_r", PB["hand_r"].head + Vector((-14, 0, 0)) * bulge, elbow)
    update()
    turn("hand_r", (hand @ PB["hand_r"].matrix.to_3x3().inverted()).to_quaternion())


def shoot(frame):
    if 36 <= frame <= 57:
        ref_pose("Shoot", frame)
        pose("Shoot", "anchor")
        return
    if frame < 36:
        t = smooth(frame, 13, 36)
        between((1, 36, t), (1, 36, t))
        bow_out(t)
        rel = shoot_keys[1][1].lerp(shoot_keys[36][1], t)
    else:
        right = (58, 65, smooth(frame, 58, 65)) if frame < 65 else (65, 80, smooth(frame, 65, 80))
        between((58, 80, smooth(frame, 62, 80)), right)
        if frame < 65:
            bow_out(right[2])                   # the hand goes round the skull, not through it
        rel = shoot_keys[65][1].lerp(shoot_keys[80][1], smooth(frame, 65, 80))
    if 58 <= frame < 77:                        # loosed; the game hides the arrow until frame 77 too
        PB["arrow"].scale = (.001, .001, .001)  # zero imports into Unreal as infinite
    else:
        PB["arrow"].matrix = PB["hand_r"].matrix @ rel
    if 58 <= frame < 65:                        # the fingers open on release
        turn("fingers_r", Matrix.Rotation(math.radians(OPEN * min(1, (65 - frame) / 4)), 3,
             PB["hand_r"].matrix.to_3x3().col[0].normalized()).to_quaternion())
    update()


OPEN = 40
motion, checks = {}, {}
scene.render.resolution_x, scene.render.resolution_y = 500, 560
for action, end in LENGTH.items():
    feet = []
    for frame in range(1, end + 1):
        if action == "Shoot":
            ref_pose("Shoot", frame)
            shoot(frame)
        else:
            ref_pose(action, frame)
            pose(action, "")
        shape = posed()
        body, _faces, bones = shape["SK_Skeleton_Archer_03"]
        feet.append({s: [v.copy() for b, v in zip(bones, body) if b == "foot_" + s] for s in "rl"})
        checks.setdefault(action, []).append({
            "low": min(v.z for verts, _, _ in shape.values() for v in verts),
            "turn": 0,
            "bow": crossings(shape, "Bow", {"hand_l", "lowerarm_l"}),
            "string": crossings(shape, "String", {"hand_r", "fingers_r", "hand_l", "lowerarm_l"}),
            "arrow": [] if PB["arrow"].scale.length < .1 else
                     crossings(shape, "Arrow", {"hand_r", "fingers_r", "lowerarm_r", "hand_l"}),
        })
        motion.setdefault(action, []).append(snapshot())
        if MOTION:
            shots(os.path.join(MOTION, f"ours_{action}_{frame:03}"), ours_meshes)
            shots(os.path.join(MOTION, f"ref_{action}_{frame:03}"), ref_meshes)
    if action in ("Walk", "Run"):
        # planted sole against the floor passing backwards, as in the Elf verifier
        for s in "rl":
            planted, steps = 0, []
            for i in range(1, end):
                down = [(p, q) for p, q in zip(feet[i - 1][s], feet[i][s]) if p.z < .8 and q.z < .8]
                if down:
                    steps.append(sum(q.y - p.y for p, q in down) / len(down) * 30)
            speed = sorted(steps)[len(steps) // 2] if steps else 0
            checks.setdefault(action + " feet", {})[s] = {
                "planted_intervals": len(steps), "cm_per_s": round(speed, 1),
                "slide_cm_per_frame": round(max((abs(v - speed) for v in steps), default=0) / 30, 2)}
        checks[action + " feet"]["airborne_frames"] = [
            i + 1 for i in range(end) if min(v.z for s in "rl" for v in feet[i][s]) > .8]

for o in ref_objects:
    bpy.data.objects.remove(o)
for a in list(bpy.data.actions):
    bpy.data.actions.remove(a)
bpy.data.orphans_purge(do_recursive=True)
scene.render.fps = 30
rig.animation_data_create()
for action, frames in motion.items():
    act = bpy.data.actions.new("A_Skeleton_Archer_03_" + action)
    act.use_fake_user = True
    rig.animation_data.action = act
    last = {}
    for i, basis in enumerate(frames):
        for pb in PB:
            pb.rotation_mode = "QUATERNION"
            location, rotation, scale = basis[pb.name].decompose()
            if pb.name in last:
                rotation.make_compatible(last[pb.name])
                if scale.length > .1 and pb.name != "arrow":
                    checks[action][i]["turn"] = max(checks[action][i]["turn"],
                        math.degrees(rotation.rotation_difference(last[pb.name]).angle) % 360)
            last[pb.name] = rotation
            pb.location, pb.rotation_quaternion, pb.scale = location, rotation, scale
            for path in ("location", "rotation_quaternion", "scale"):
                pb.keyframe_insert(path, frame=i + 1, group=pb.name)
summary = {}
for name, data in checks.items():
    if name.endswith("feet"):
        summary[name] = data
        continue
    summary[name] = {
        "frames": len(data), "lowest_cm": round(min(f["low"] for f in data), 2),
        "fastest_bone_turn_deg_per_frame": round(max(f["turn"] for f in data), 1),
        "loop_gap": round(max(abs(motion[name][0][p][r][c] - motion[name][-1][p][r][c])
                              for p in motion[name][0] for r in range(4) for c in range(4)), 4),
        **{f"{k}_crossings": {b: [i + 1 for i, f in enumerate(data) if b in f[k]]
                              for b in sorted({b for f in data for b in f[k]})} for k in ("bow", "string", "arrow")},
    }
for k, v in summary.items():
    print("KEY MOTION", k, v)
json.dump(summary, open(os.path.join(HERE, "motion.checks.json"), "w"), indent=2)
assert set(motion) == set(LENGTH) and all(summary[a]["loop_gap"] < .001 for a in motion if a != "Death"), "loops"
assert all(summary[a + " feet"][s]["slide_cm_per_frame"] < .3 for a in ("Walk", "Run") for s in "rl"), "feet slide"
assert not summary["Walk feet"]["airborne_frames"] and summary["Run feet"]["airborne_frames"], "support"
# leave the rest pose showing, so the outline renders still measure the model
rig.animation_data.action = None
reset()
for o in ours_meshes:
    o.hide_render = False
bpy.data.objects.remove(cam)
bpy.ops.wm.save_mainfile(compress=True)
print("KEYS SAVED", sorted(a.name for a in bpy.data.actions))
