"""Measures the Stickman clips (run with scripts/ue py): foot planting, foot sliding and the right hand's path.

The mesh faces +Y and stands on Z = 0, so a planted foot should move toward -Y at the speed the body travels.
The Foot bones sit at the knee and skin no vertices: the shin belongs to the Leg bone and ends on the floor. A
"sole" here is the point on the floor under the knee in the reference pose, carried by the Leg bone.
"""
import unreal

DIR = "/Game/Characters/Stickman/"
MESH = "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged"
FPS = 30
PLANTED_CM = 3.0                                      # a foot this close to its lowest height is on the ground
FEET = ("LeftSole", "RightSole")
SHINS = {"LeftSole": "LeftLeg_016", "RightSole": "RightLeg_019"}
# Size: walk speed (cm/s), body scale, clip, clip speed the play rate assumes, rate clamp.
SIZES = {
    "Small": (600.0, 0.5, "Walk", 450.0, 3.0),
    "Medium": (450.0, 1.0, "Walk", 450.0, 3.0),
    "Large": (300.0, 1.5, "Walk", 450.0, 3.0),
}


def right_hand():
    mesh = unreal.load_asset(MESH)
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    return next(str(b.name) for b in sub.list_bones(mesh) if str(b.parent_name) == "RightForeArm_013")


def sample(clip, bones):
    """{bone: [location per frame, 0..N]} in component space."""
    seq = unreal.load_asset(DIR + "A_Stickman_" + clip)
    frames = unreal.AnimationLibrary.get_num_frames(seq)
    out = {bone: [] for bone in bones}
    options = unreal.AnimPoseEvaluationOptions()
    math = unreal.MathLibrary
    for frame in range(frames + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(seq, frame, options)
        for bone in bones:
            shin = SHINS.get(bone, bone)
            at = unreal.AnimPoseExtensions.get_bone_pose(pose, shin, unreal.AnimPoseSpaces.WORLD)
            if bone in SHINS:
                ref = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, shin, unreal.AnimPoseSpaces.WORLD)
                floor = unreal.Vector(ref.translation.x, ref.translation.y, 0.0)
                out[bone].append(math.transform_location(at, math.inverse_transform_location(ref, floor)))
            else:
                out[bone].append(at.translation)
    return out


def planted(track):
    low = min(p.z for p in track)
    return [p.z <= low + PLANTED_CM for p in track]


def stance_speeds(poses):
    """Backward speed (cm/s, at body scale 1) of a foot over every frame interval it stays planted."""
    speeds = []
    for foot in FEET:
        down = planted(poses[foot])
        for f in range(len(poses[foot]) - 1):
            if down[f] and down[f + 1]:
                speeds.append(-(poses[foot][f + 1].y - poses[foot][f].y) * FPS)
    return speeds


def play_rate(speed, scale, clip_speed, clamp):
    return max(0.3, min(clamp, speed / (clip_speed * scale)))


def slip(speeds, ground, scale, rate):
    return 100.0 * sum(abs(v * scale * rate - ground) for v in speeds) / (len(speeds) * ground)


def main():
    hand = right_hand()
    bones = FEET + (hand, "Head_05", "Root_00")
    clips = {}
    for clip in sorted({s[2] for s in SIZES.values()} | {"Melee"}):
        poses = clips[clip] = sample(clip, bones)
        print("CLIP", clip, "frames", len(poses["Root_00"]) - 1)
        for bone in FEET + (hand,):
            print(" ", bone, "yz", " ".join("%.0f,%.0f" % (p.y, p.z) for p in poses[bone]))
    for size, (ground, scale, clip, clip_speed, clamp) in SIZES.items():
        speeds = stance_speeds(clips[clip])
        rate = play_rate(ground, scale, clip_speed, clamp)
        print("SLIP %s clip=%s rate=%.2f slip=%.0f%% planted_speed=%.0f" % (size, clip, rate, slip(speeds, ground, scale, rate), sum(speeds) / len(speeds)))


main()
