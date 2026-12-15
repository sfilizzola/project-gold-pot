"""Creates the Stickman walk and idle animation sequences (run with scripts/ue py).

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


def build(name, bones, order, frames, walking, skeleton, tools):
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
            t = (k % frames) / float(frames)
            delta = pose_deltas(t, walking).get(bone)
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
    build("A_Stickman_Walk", bones, order, WALK_FRAMES, True, skeleton, tools)
    build("A_Stickman_Idle", bones, order, 1, False, skeleton, tools)


main()
