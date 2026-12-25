"""Creates the Stickman animation sequences (run with scripts/ue py): walk, jog, idle, melee, shoot and defend.

The Fab Stickman pack ships a skeleton and no animations. This builds /Game/Characters/Stickman/A_Stickman_*
from the skeleton's reference pose by adding rotations in component space (the T-pose's
bone axes are flipped, so deltas are converted into each bone's parent frame). An existing asset is rewritten in place.
"""
import math
import unreal

MESH = "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged"
OUT_DIR = "/Game/Characters/Stickman"
FPS = 30
# Flip a sign if the mesh faces the other way or a limb swings the wrong way.
SWING_SIGN = 1.0          # +1 swings the left leg forward when its phase is positive
DROP_SIGN = -1.0          # +1 lowers the arms from the T-pose


# Quaternions are (x, y, z, w). qmul(a, b) applies b first, then a.
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qaxis(axis, degrees):
    half = math.radians(degrees) / 2.0
    s = math.sin(half)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(half))


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def to_tuple(q):
    return (q.x, q.y, q.z, q.w)


def load_reference():
    mesh = unreal.load_asset(MESH)
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    bones, order = {}, []
    for info in sub.list_bones(mesh):
        name = str(info.name)
        bones[name] = {
            "parent": str(info.parent_name) or None,
            "rot": to_tuple(info.local_transform.rotation),
            "pos": info.local_transform.translation,
            "scale": info.local_transform.scale3d,
            "comp_rot": to_tuple(info.component_transform.rotation),
            "comp_pos": info.component_transform.translation,
        }
        order.append(name)
    measure_leg(bones)
    return mesh, bones, order


def check_conventions(bones, order):
    """The parent's component rotation times a bone's local rotation must give its component rotation."""
    worst = 0.0
    for name in order:
        parent = bones[name]["parent"]
        if not parent:
            continue
        got = qmul(bones[parent]["comp_rot"], bones[name]["rot"])
        want = bones[name]["comp_rot"]
        worst = max(worst, 1.0 - abs(sum(g * w for g, w in zip(got, want))))
    print("convention check, worst quaternion mismatch:", worst)
    if worst > 1e-3:
        raise RuntimeError("quaternion convention does not match the engine; the animation would be wrong")


def smooth(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3.0 - 2.0 * x)


# Leg measurements from the reference pose, in the sagittal plane (y forward, z up), filled in by load_reference().
# The shin belongs to the Leg bone and ends on the floor; the Foot bones skin no vertices.
LEG = {}


def measure_leg(bones):
    hip, knee = bones["LeftUpLeg_015"]["comp_pos"], bones["LeftLeg_016"]["comp_pos"]
    root = bones["Root_00"]["comp_pos"]
    thigh, shin = (knee.y - hip.y, knee.z - hip.z), (0.0, -knee.z)
    LEG.update(hip_y=hip.y, hip_z=hip.z, root_above_hip=root.z - hip.z,
               thigh=math.hypot(*thigh), shin=math.hypot(*shin),
               thigh_rest=math.degrees(math.atan2(thigh[0], -thigh[1])))


def solve_leg(sole_y, sole_z, hip_z):
    """(hip, knee) rotations about X that put the sole at (sole_y, sole_z) with the hip at hip_z, knee forward."""
    dy, dz = sole_y - LEG["hip_y"], sole_z - hip_z
    a, b = LEG["thigh"], LEG["shin"]
    reach = max(abs(a - b) + 0.1, min(a + b - 0.01, math.hypot(dy, dz)))
    toward = math.degrees(math.atan2(dy, -dz))             # from straight down, positive is forward
    at_hip = math.degrees(math.acos(max(-1.0, min(1.0, (a * a + reach * reach - b * b) / (2.0 * a * reach)))))
    at_sole = math.degrees(math.acos(max(-1.0, min(1.0, (b * b + reach * reach - a * a) / (2.0 * b * reach)))))
    hip = toward + at_hip - LEG["thigh_rest"]
    knee = (toward - at_sole) - hip
    return hip, knee


def sole_path(phase, duty, stride, lift):
    """Where a sole is at phase [0, 1) of its own cycle: planted and moving back at a steady rate for `duty` of the
    cycle, then swinging forward. The lift rises quickly so a swinging foot never reads as planted."""
    phase %= 1.0
    if phase < duty:
        return stride / 2.0 - stride * phase / duty, 0.0
    swing = (phase - duty) / (1.0 - duty)
    return -stride / 2.0 + stride * smooth(swing), lift * math.sqrt(max(0.0, math.sin(math.pi * swing)))


def leg_deltas(left, right, hip_z):
    """Both legs, given each sole's (y, z) and the hips' height."""
    deltas = {}
    for bones, (y, z) in ((("LeftUpLeg_015", "LeftLeg_016"), left), (("RightUpLeg_018", "RightLeg_019"), right)):
        hip, knee = solve_leg(y, z, hip_z)
        deltas[bones[0]] = qaxis(X, hip)
        deltas[bones[1]] = qaxis(X, knee)
    return deltas


def arm_deltas(side, sign, swing, bend, drop_deg=75.0):
    """An arm hangs down from the T-pose, swings forward by `swing` degrees and bends the elbow by `bend` degrees."""
    arm = "LeftArm_08" if sign > 0 else "RightArm_012"
    forearm = "LeftForeArm_09" if sign > 0 else "RightForeArm_013"
    drop_angle = -sign * DROP_SIGN * drop_deg
    drop = qaxis(Y, drop_angle)
    # The elbow turns about the axis that is X once the arm has dropped. Turning about X itself only twists the forearm.
    axis = (math.cos(math.radians(drop_angle)), 0.0, math.sin(math.radians(drop_angle)))
    return {arm: qmul(qaxis(X, SWING_SIGN * swing), drop), forearm: qaxis(axis, SWING_SIGN * bend)}


# Positive rotation about X swings a hanging limb forward, so it tips the upright spine backward: lean forward is negative.
WALK_DUTY, WALK_STRIDE, WALK_LIFT = 0.58, 60.0, 9.0
JOG_DUTY, JOG_STRIDE, JOG_LIFT = 0.35, 70.0, 22.0


def walk_deltas(t):
    """A walk: each foot is down for more than half the cycle, the hips rise over the planted leg."""
    hip_z = 72.4 - 2.6 * math.cos(4.0 * math.pi * t)
    deltas = leg_deltas(sole_path(t, WALK_DUTY, WALK_STRIDE, WALK_LIFT),
                        sole_path(t + 0.5, WALK_DUTY, WALK_STRIDE, WALK_LIFT), hip_z)
    swing = math.cos(2.0 * math.pi * t)                     # +1 when the left foot lands ahead
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        arm = -sign * 25.0 * swing
        deltas.update(arm_deltas(side, sign, arm, 15.0 + 12.0 * max(0.0, arm / 25.0)))
    deltas["Spine_01"] = qmul(qaxis(Z, 5.0 * swing), qaxis(X, -4.0))
    deltas["Spine2_03"] = qaxis(Z, -9.0 * swing)
    deltas["Head_05"] = qaxis(Z, 4.0 * swing)
    deltas["root"] = (1.5 * math.sin(2.0 * math.pi * t), hip_z)     # weight over the planted foot
    return deltas


def jog_deltas(t):
    """A jog: short contacts with a flight phase between them, a forward lean and bent arms driving."""
    half = (t % 0.5) / 0.5
    ground = 2.0 * JOG_DUTY                                  # share of each half cycle with a foot down
    hip_z = 67.5 - 1.5 * math.sin(math.pi * half / ground) if half < ground else 67.5 + 6.0 * math.sin(math.pi * (half - ground) / (1.0 - ground))
    deltas = leg_deltas(sole_path(t, JOG_DUTY, JOG_STRIDE, JOG_LIFT),
                        sole_path(t + 0.5, JOG_DUTY, JOG_STRIDE, JOG_LIFT), hip_z)
    swing = math.cos(2.0 * math.pi * t)
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        deltas.update(arm_deltas(side, sign, -sign * 42.0 * swing, 85.0))
    deltas["Spine_01"] = qmul(qaxis(Z, 6.0 * swing), qaxis(X, -18.0))
    deltas["Spine2_03"] = qaxis(Z, -11.0 * swing)
    deltas["Head_05"] = qmul(qaxis(Z, 5.0 * swing), qaxis(X, 10.0))       # eyes stay on the way ahead
    deltas["root"] = (0.0, hip_z)
    return deltas


def idle_deltas(t):
    """Standing and breathing: the knees give a little and the arms follow."""
    breath = math.sin(2.0 * math.pi * t)
    hip_z = 76.0 + 0.35 * breath                             # a nearly straight leg bends a lot per cm
    stand = (LEG["hip_y"] + 2.2, 0.0)
    deltas = leg_deltas(stand, stand, hip_z)
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        deltas.update(arm_deltas(side, sign, 2.0 * breath, 12.0 + 2.0 * breath, drop_deg=75.0 - 1.5 * breath))
    deltas["Spine2_03"] = qaxis(X, 2.0 * breath)
    deltas["Head_05"] = qaxis(X, -1.5 * breath)
    deltas["root"] = (0.0, hip_z)
    return deltas


def shoot_deltas(t):
    """Ranged attack: both arms come up and point forward, the shot kicks them up, then they lower again."""
    aim = smooth(t / 0.25) * (1.0 - smooth((t - 0.7) / 0.3))
    kick = max(0.0, 1.0 - t / 0.2) * (1.0 if t > 0.12 else t / 0.12)   # recoil right after the shot at t ~ 0.12
    raise_deg = 85.0 * aim + 12.0 * kick
    deltas = {}
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        deltas.update(arm_deltas(side, sign, raise_deg, 8.0 * aim + 10.0 * (1.0 - aim)))
    deltas["Spine2_03"] = qaxis(X, 6.0 * kick)            # lean back with the recoil
    deltas["Head_05"] = qaxis(X, -4.0 * aim)
    return deltas


# The blow lands here (seconds into the 0.6 s swing).
MELEE_STRIKE_SECONDS = 10.0 / 30.0


def melee_deltas(t):
    """Melee attack: a slow wind-up overhead, a fast strike down and forward, a short recovery."""
    wind = smooth(t / 0.38)
    chop = max(0.0, min(1.0, (t - 0.42) / 0.14)) ** 2      # accelerates into the blow, done at the strike
    back = smooth((t - 0.68) / 0.32)
    arm = (170.0 * wind - 120.0 * chop) * (1.0 - back)     # hanging -> overhead -> forward and down -> hanging
    bend = (10.0 + 65.0 * wind - 65.0 * chop) * (1.0 - back) + 12.0 * back
    deltas = arm_deltas("Right", -1.0, arm, bend)
    deltas.update(arm_deltas("Left", 1.0, (30.0 * wind - 45.0 * chop) * (1.0 - back), 20.0))
    twist = (-22.0 * wind + 44.0 * chop) * (1.0 - back)
    lean = (7.0 * wind - 25.0 * chop) * (1.0 - back)       # rears back, then drives into the blow
    deltas["Spine_01"] = qaxis(Z, 0.5 * twist)
    deltas["Spine2_03"] = qmul(qaxis(X, lean), qaxis(Z, 0.5 * twist))
    return deltas


def defend_deltas(t):
    """Defend: both forearms raised in front of the chest in a guard, with a slow breathing sway."""
    sway = math.sin(2.0 * math.pi * t)
    deltas = {}
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        # Upper arms hang almost straight and a little forward; the forearms fold up in front of the chest.
        deltas.update(arm_deltas(side, sign, 35.0 + 2.0 * sway, 115.0 + 3.0 * sway, drop_deg=80.0))
        # Turn the upper arms in so the fists meet in front of the chest.
        arm = "LeftArm_08" if sign > 0 else "RightArm_012"
        deltas[arm] = qmul(qaxis(Z, sign * 15.0), deltas[arm])
    deltas["Spine2_03"] = qaxis(X, -(10.0 + sway))         # hunch forward behind the guard
    deltas["Head_05"] = qaxis(X, 4.0)
    return deltas


POSES = {
    "walk": walk_deltas,
    "jog": jog_deltas,
    "idle": idle_deltas,
    "shoot": shoot_deltas,
    "melee": melee_deltas,
    "defend": defend_deltas,
}


def build(name, bones, order, frames, pose, skeleton, tools):
    """pose is a POSES key. walk, jog, defend and idle loop (the last key repeats the first); shoot and melee play once."""
    loops = pose in ("walk", "jog", "defend", "idle")
    path = OUT_DIR + "/" + name
    # An existing clip is rewritten in place: deleting it would empty the references ABP_Stickman holds.
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        seq = unreal.load_asset(path)
        unreal.AnimationLibrary.remove_all_animation_notify_tracks(seq)
    else:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", skeleton)
        seq = tools.create_asset(name, OUT_DIR, unreal.AnimSequence, factory)
    ctrl = seq.get_editor_property("controller")
    ctrl.open_bracket("build " + name)
    ctrl.remove_all_bone_tracks()
    ctrl.set_frame_rate(unreal.FrameRate(FPS, 1))
    ctrl.set_number_of_frames(unreal.FrameNumber(frames))
    keys = frames + 1
    for bone in order:
        ref = bones[bone]
        positions, rotations, scales = [], [], []
        for k in range(keys):
            t = (k % frames) / float(frames) if loops else k / float(frames)
            deltas = POSES[pose](t)
            delta = deltas.get(bone)
            rot = ref["rot"]
            if delta and ref["parent"]:
                p = bones[ref["parent"]]["comp_rot"]
                rot = qmul(qmul(qmul(qinv(p), delta), p), rot)
            pos = unreal.Vector(ref["pos"].x, ref["pos"].y, ref["pos"].z)
            if bone == "Root_00" and "root" in deltas:
                sway, hip_z = deltas["root"]
                pos.x += sway
                pos.z = hip_z + LEG["root_above_hip"]
            # Keys are interpolated componentwise, so neighbouring ones must not differ in sign.
            if rotations:
                last = to_tuple(rotations[-1])
                if sum(a * b for a, b in zip(last, rot)) < 0.0:
                    rot = tuple(-c for c in rot)
            positions.append(pos)
            rotations.append(unreal.Quat(*rot))
            scales.append(ref["scale"])
        ctrl.add_bone_track(bone)
        ctrl.set_bone_track_keys(bone, positions, rotations, scales)
    ctrl.close_bracket()
    if pose == "melee":
        # The frame the blow lands: ASandboxDummy applies the damage there (C++ class UAnimNotify_SandboxStrike).
        unreal.AnimationLibrary.add_animation_notify_track(seq, "Strike")
        unreal.AnimationLibrary.add_animation_notify_event(seq, "Strike", MELEE_STRIKE_SECONDS, unreal.AnimNotify_SandboxStrike)
    unreal.EditorAssetLibrary.save_asset(path)
    print("created", path)


def main():
    mesh, bones, order = load_reference()
    check_conventions(bones, order)
    skeleton = mesh.get_editor_property("skeleton")
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    build("A_Stickman_Walk", bones, order, 24, "walk", skeleton, tools)         # 0.8 s cycle
    build("A_Stickman_Jog", bones, order, 18, "jog", skeleton, tools)           # 0.6 s cycle
    build("A_Stickman_Idle", bones, order, 60, "idle", skeleton, tools)         # 2 s breath
    build("A_Stickman_Shoot", bones, order, 15, "shoot", skeleton, tools)      # 0.5 s, plays once
    build("A_Stickman_Melee", bones, order, 18, "melee", skeleton, tools)      # 0.6 s, plays once
    build("A_Stickman_Defend", bones, order, 30, "defend", skeleton, tools)    # 1 s guard loop


main()
