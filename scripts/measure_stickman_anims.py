"""Measures the Stickman clips (run with scripts/ue py): foot planting, foot sliding and the right hand's path.

The mesh faces +Y and stands on Z = 0, so a planted foot should move toward -Y at the speed the body travels.
The Foot bones sit at the knee and skin no vertices: the shin belongs to the Leg bone and ends on the floor. A
"sole" here is the point on the floor under the knee in the reference pose, carried by the Leg bone.
"""
import os
import re

import unreal

DIR = "/Game/Characters/Stickman/"
MESH = "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged"
FPS = 30
PLANTED_CM = 3.0                                      # a foot this close to its lowest height is on the ground
FEET = ("LeftSole", "RightSole")
SHINS = {"LeftSole": "LeftLeg_016", "RightSole": "RightLeg_019"}
HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "SkirmishSandbox", "Public", "SandboxDummy.h")
RATE_CLAMP = 4.0
# Size: walk speed (cm/s), body scale, clip.
SIZES = {"Small": (600.0, 0.5, "Jog"), "Medium": (450.0, 1.0, "Jog"), "Large": (300.0, 1.5, "Walk")}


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


def planted(track, low):
    return [p.z <= low + PLANTED_CM for p in track]


def floor_of(poses):
    return min(p.z for foot in FEET for p in poses[foot])


def stance_speeds(poses):
    """Backward speed (cm/s, at body scale 1) of a foot over every frame interval it stays planted."""
    speeds = []
    for foot in FEET:
        down = planted(poses[foot], floor_of(poses))
        for f in range(len(poses[foot]) - 1):
            if down[f] and down[f + 1]:
                speeds.append(-(poses[foot][f + 1].y - poses[foot][f].y) * FPS)
    return speeds


def play_rate(speed, scale, clip_speed, clamp):
    return max(0.3, min(clamp, speed / (clip_speed * scale)))


def clip_speed_in_game(clip):
    """The speed the play rate assumes for a clip, as SandboxDummy.h has it."""
    with open(HEADER) as source:
        return float(re.search(r"%sClipSpeed = ([0-9.]+)f" % clip, source.read()).group(1))


def slip(speeds, ground, scale, rate):
    return 100.0 * sum(abs(v * scale * rate - ground) for v in speeds) / (len(speeds) * ground)


def strike_frame():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "create_stickman_anims.py")) as source:
        found = re.search(r"^MELEE_STRIKE_SECONDS = ([0-9.]+) / ([0-9.]+)", source.read(), re.M)
    return int(round(float(found.group(1)) / float(found.group(2)) * FPS)) if found else 9


def flight_frames(poses):
    low = floor_of(poses)
    left, right = (planted(poses[foot], low) for foot in FEET)
    return sum(not a and not b for a, b in zip(left[:-1], right[:-1]))


def mean(values):
    return sum(values) / len(values)


def steadiness(speeds):
    m = mean(speeds)
    return (sum((v - m) ** 2 for v in speeds) / len(speeds)) ** 0.5 / abs(m) if m else 99.0


def checks(clips, hand):
    walk, jog, idle, melee, defend = (clips.get(n) for n in ("Walk", "Jog", "Idle", "Melee", "Defend"))
    out = []

    def check(name, ok, detail):
        print("CHECK", "PASS" if ok else "FAIL", name, detail)
        if not ok:
            out.append(name)

    check("jog_exists", jog is not None, "")
    if jog:
        check("jog_has_flight", flight_frames(jog) >= 2, "%d frames" % flight_frames(jog))
        lean = min(h.y - r.y for h, r in zip(jog["Head_05"], jog["Root_00"]))
        check("jog_leans", lean >= 10.0, "%.1f cm" % lean)
        check("jog_speed", mean(stance_speeds(jog)) >= 300.0, "%.0f cm/s" % mean(stance_speeds(jog)))
    check("walk_has_no_flight", flight_frames(walk) == 0, "%d frames" % flight_frames(walk))
    for name, poses in (("walk", walk), ("jog", jog)):
        if poses:
            v = steadiness(stance_speeds(poses))
            check("stance_steady_" + name, v <= 0.2, "%.0f%%" % (100 * v))
    strike = strike_frame()
    top = max(h.z - head.z for h, head in list(zip(melee[hand], melee["Head_05"]))[:strike])
    check("melee_windup", top > 0.0, "%.0f cm above the head" % top)
    at, head, root = melee[hand][strike], melee["Head_05"][strike], melee["Root_00"][strike]
    check("melee_strike", at.y - root.y > 10.0 and at.z < head.z, "frame %d y=%.0f z=%.0f" % (strike, at.y - root.y, at.z))
    check("melee_length", len(melee["Root_00"]) - 1 <= 18, "%d frames" % (len(melee["Root_00"]) - 1))
    heights = [p.z for p in idle["Head_05"]]
    check("idle_moves", 0.5 <= max(heights) - min(heights) <= 3.0, "%.1f cm" % (max(heights) - min(heights)))
    guard = defend[hand][0]
    check("guard_is_up", guard.z > 100.0 and guard.y > 15.0, "hand y=%.0f z=%.0f" % (guard.y, guard.z))
    lean = defend["Head_05"][0].y - defend["Root_00"][0].y
    check("guard_leans_in", lean > 0.0, "%.1f cm" % lean)
    for name in ("Walk", "Jog", "Idle", "Defend"):
        if clips.get(name):
            gap = max((track[0] - track[-1]).length() for track in clips[name].values())
            check("loops_close_" + name.lower(), gap < 0.5, "%.2f cm" % gap)
    return out


def main():
    hand = right_hand()
    bones = FEET + (hand, "Head_05", "Root_00")
    clips = {}
    names = ["Walk", "Idle", "Melee", "Shoot", "Defend"]
    if unreal.EditorAssetLibrary.does_asset_exist(DIR + "A_Stickman_Jog"):
        names.append("Jog")
    for clip in names:
        poses = clips[clip] = sample(clip, bones)
        print("CLIP", clip, "frames", len(poses["Root_00"]) - 1)
        for bone in FEET + (hand,):
            print(" ", bone, "yz", " ".join("%.0f,%.0f" % (p.y, p.z) for p in poses[bone]))
    print("CLIPSPEED walk=%.0f jog=%.0f" % (mean(stance_speeds(clips["Walk"])), mean(stance_speeds(clips["Jog"])) if "Jog" in clips else 0.0))
    for size, (ground, scale, clip) in SIZES.items():
        speeds = stance_speeds(clips[clip])
        rate = play_rate(ground, scale, clip_speed_in_game(clip), RATE_CLAMP)
        print("SLIP %s clip=%s rate=%.2f slip=%.0f%% planted_speed=%.0f" % (size, clip, rate, slip(speeds, ground, scale, rate), mean(speeds)))
    failed = checks(clips, hand)
    if failed:
        raise RuntimeError("checks failed: " + ", ".join(failed))


main()
