"""Creates the Stickman animation sequences (run with scripts/ue py): walk, idle, melee, shoot and defend.

The Fab Stickman pack ships a skeleton and no animations. This builds /Game/Characters/Stickman/A_Stickman_Walk
and A_Stickman_Idle from the skeleton's reference pose by adding rotations in component space (the T-pose's
bone axes are flipped, so deltas are converted into each bone's parent frame). An existing asset is replaced.
"""
import math
import unreal

MESH = "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged"
OUT_DIR = "/Game/Characters/Stickman"
FPS = 30
WALK_FRAMES = 30          # one stride cycle, one second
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
        }
        order.append(name)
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


def pose_deltas(t, walking):
    """Component-space rotation delta per bone at phase t in [0, 1)."""
    phase = 2.0 * math.pi * t
    amp = 1.0 if walking else 0.0
    swing = SWING_SIGN * 30.0 * math.sin(phase) * amp
    deltas = {}
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        leg = sign * swing                                   # opposite legs are half a cycle apart
        flex = 40.0 * max(0.0, math.sin(phase + (math.pi / 2.0) * sign)) * amp
        knee = -SWING_SIGN * flex                            # the knee flexes as the leg swings through
        deltas[side + "UpLeg_" + ("015" if sign > 0 else "018")] = qaxis(X, leg)
        deltas[side + "Leg_" + ("016" if sign > 0 else "019")] = qaxis(X, knee)
        deltas[side + "Foot_" + ("017" if sign > 0 else "020")] = qaxis(X, -0.6 * (leg + knee))
        # Arms hang down from the T-pose (rotation about the forward axis) and swing against the legs.
        drop = qaxis(Y, -sign * DROP_SIGN * 75.0)
        arm_swing = qaxis(X, -sign * swing * 0.9)
        arm = "LeftArm_08" if sign > 0 else "RightArm_012"
        forearm = "LeftForeArm_09" if sign > 0 else "RightForeArm_013"
        deltas[arm] = qmul(arm_swing, drop)
        deltas[forearm] = qaxis(X, SWING_SIGN * (12.0 + 10.0 * amp))
    deltas["Spine_01"] = qaxis(Z, 4.0 * math.sin(phase) * amp)
    deltas["Spine2_03"] = qaxis(Z, -6.0 * math.sin(phase) * amp)
    deltas["Head_05"] = qaxis(Z, 2.0 * math.sin(phase) * amp)
    return deltas


def smooth(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3.0 - 2.0 * x)


def arm_deltas(side, sign, swing, bend, drop_deg=75.0):
    """An arm hangs down from the T-pose, swings forward by `swing` degrees and bends the elbow by `bend` degrees."""
    arm = "LeftArm_08" if sign > 0 else "RightArm_012"
    forearm = "LeftForeArm_09" if sign > 0 else "RightForeArm_013"
    drop = qaxis(Y, -sign * DROP_SIGN * drop_deg)
    return {arm: qmul(qaxis(X, SWING_SIGN * swing), drop), forearm: qaxis(X, SWING_SIGN * bend)}


def shoot_deltas(t):
    """Ranged attack: both arms come up and point forward, the shot kicks them up, then they lower again."""
    aim = smooth(t / 0.25) * (1.0 - smooth((t - 0.7) / 0.3))
    kick = max(0.0, 1.0 - t / 0.2) * (1.0 if t > 0.12 else t / 0.12)   # recoil right after the shot at t ~ 0.12
    raise_deg = 85.0 * aim + 12.0 * kick
    deltas = {}
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        deltas.update(arm_deltas(side, sign, raise_deg, 8.0 * aim + 10.0 * (1.0 - aim)))
    deltas["Spine2_03"] = qaxis(X, -6.0 * kick)           # lean back with the recoil
    deltas["Head_05"] = qaxis(X, 4.0 * aim)
    return deltas


def melee_deltas(t):
    """Melee attack: the right arm winds up overhead, chops down and forward, the body twists into it."""
    wind = smooth(t / 0.35)                                # 0 to 0.35 s of the cycle: raise the arm
    chop = smooth((t - 0.35) / 0.2)                        # 0.35 to 0.55: slam it down
    recover = smooth((t - 0.7) / 0.3)
    # Arm angle: back (-30) -> overhead (170) -> forward and down (40) -> hanging (0).
    arm_swing = (-30.0 + 200.0 * wind - 130.0 * chop) * (1.0 - recover) + 0.0 * recover
    arm_swing = arm_swing if recover == 0.0 else 40.0 * (1.0 - recover)
    deltas = arm_deltas("Right", -1.0, arm_swing, 20.0 + 40.0 * wind * (1.0 - chop))
    deltas.update(arm_deltas("Left", 1.0, 25.0 * wind * (1.0 - recover), 20.0))
    twist = (-18.0 * wind + 38.0 * chop) * (1.0 - recover)
    deltas["Spine_01"] = qaxis(Z, 0.5 * twist)
    deltas["Spine2_03"] = qaxis(Z, 0.5 * twist)
    deltas["Spine2_03"] = qmul(qaxis(X, 14.0 * chop * (1.0 - recover)), deltas["Spine2_03"])   # lean into the blow
    return deltas


def defend_deltas(t):
    """Defend: both forearms raised and crossed in front of the chest in a guard, with a slow breathing sway."""
    sway = math.sin(2.0 * math.pi * t)
    deltas = {}
    for side, sign in (("Left", 1.0), ("Right", -1.0)):
        # Upper arms hang almost straight and a little forward; the forearms fold up in front of the chest.
        deltas.update(arm_deltas(side, sign, 35.0 + 2.0 * sway, 110.0 + 3.0 * sway, drop_deg=80.0))
        # Turn the upper arms in so the fists meet in front of the chest.
        arm = "LeftArm_08" if sign > 0 else "RightArm_012"
        deltas[arm] = qmul(qaxis(Z, sign * 15.0), deltas[arm])
    deltas["Spine2_03"] = qaxis(X, 8.0 + sway)             # hunch forward behind the guard
    deltas["Head_05"] = qaxis(X, -4.0)
    return deltas


POSES = {
    "walk": lambda t: pose_deltas(t, True),
    "idle": lambda t: pose_deltas(t, False),
    "shoot": shoot_deltas,
    "melee": melee_deltas,
    "defend": defend_deltas,
}


def build(name, bones, order, frames, pose, skeleton, tools):
    """pose is a POSES key. walk, defend and idle loop (the last key repeats the first); shoot and melee play once."""
    walking = pose == "walk"
    loops = pose in ("walk", "defend", "idle")
    path = OUT_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", skeleton)
    seq = tools.create_asset(name, OUT_DIR, unreal.AnimSequence, factory)
    ctrl = seq.get_editor_property("controller")
    ctrl.open_bracket("build " + name)
    ctrl.set_frame_rate(unreal.FrameRate(FPS, 1))
    ctrl.set_number_of_frames(unreal.FrameNumber(frames))
    keys = frames + 1
    for bone in order:
        ref = bones[bone]
        positions, rotations, scales = [], [], []
        for k in range(keys):
            t = (k % frames) / float(frames) if loops else k / float(frames)
            delta = POSES[pose](t).get(bone)
            rot = ref["rot"]
            if delta and ref["parent"]:
                p = bones[ref["parent"]]["comp_rot"]
                rot = qmul(qmul(qmul(qinv(p), delta), p), rot)
            pos = unreal.Vector(ref["pos"].x, ref["pos"].y, ref["pos"].z)
            if walking and bone == "Root_00":
                pos.z += 2.0 * -math.cos(4.0 * math.pi * t)     # one bob per step
            positions.append(pos)
            rotations.append(unreal.Quat(*rot))
            scales.append(ref["scale"])
        ctrl.add_bone_track(bone)
        ctrl.set_bone_track_keys(bone, positions, rotations, scales)
    ctrl.close_bracket()
    unreal.EditorAssetLibrary.save_asset(path)
    print("created", path)


def main():
    mesh, bones, order = load_reference()
    check_conventions(bones, order)
    skeleton = mesh.get_editor_property("skeleton")
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    build("A_Stickman_Walk", bones, order, WALK_FRAMES, "walk", skeleton, tools)
    build("A_Stickman_Idle", bones, order, 1, "idle", skeleton, tools)
    build("A_Stickman_Shoot", bones, order, 15, "shoot", skeleton, tools)      # 0.5 s, plays once
    build("A_Stickman_Melee", bones, order, 18, "melee", skeleton, tools)      # 0.6 s, plays once
    build("A_Stickman_Defend", bones, order, 30, "defend", skeleton, tools)    # 1 s guard loop


main()
