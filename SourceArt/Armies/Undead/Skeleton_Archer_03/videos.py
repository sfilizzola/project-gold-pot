"""Stage 5 review videos: Ranger 02 on the left, the skeleton on the right, real and slow speed.
python3 videos.py <frames folder from keys.py with MOTION set> <output folder>   (needs Pillow)"""
import os, subprocess, sys

BLENDER = "/Applications/Blender.app/Contents/MacOS/Blender"
# action: (frames, times shown); a loop's last frame repeats its first, so it is skipped
PLAYS = {"Idle": (60, 1), "Walk": (32, 3), "Run": (20, 4), "Guard": (60, 1), "Hit": (22, 2), "Death": (47, 1), "Shoot": (80, 2)}


def compose(frames, out):
    from PIL import Image, ImageDraw
    for view in ("side", "game"):
        folder = os.path.join(out, "frames_" + view)
        os.makedirs(folder, exist_ok=True)
        n = 0
        for action, (length, times) in PLAYS.items():
            cycle = list(range(1, length + 1)) * times + ([length] * 20 if action == "Death" else [])
            for f in cycle:
                sheet = Image.new("RGB", (1000, 560), (205, 214, 225))
                for x, who in ((0, "ref"), (500, "ours")):
                    im = Image.open(os.path.join(frames, f"{who}_{action}_{f:03}_{view}.png")).convert("RGBA")
                    sheet.paste(im, (x, 0), im)
                d = ImageDraw.Draw(sheet)
                d.text((10, 8), f"{action}  frame {f}", fill="black", font_size=22)
                d.text((10, 532), "Ranger 02", fill="black", font_size=18)
                d.text((510, 532), "Skeleton Archer 03", fill="black", font_size=18)
                n += 1
                sheet.save(os.path.join(folder, f"{n:05}.png"))
        for speed, fps in (("real", 30), ("slow", 12)):
            subprocess.run([BLENDER, "--background", "--factory-startup", "--python", __file__, "--",
                            folder, os.path.join(out, f"motion_{view}_{speed}.mp4"), str(fps)],
                           check=True, capture_output=True)


def encode(folder, target, fps):
    import bpy
    scene = bpy.context.scene
    names = sorted(os.listdir(folder))
    strips = scene.sequence_editor_create().strips
    strip = strips.new_image("frames", os.path.join(folder, names[0]), 1, 1)
    for name in names[1:]:
        strip.elements.append(name)
    strip.frame_final_duration = len(names)
    scene.frame_start, scene.frame_end = 1, len(names)
    r = scene.render
    r.resolution_x, r.resolution_y, r.fps = 1000, 560, fps
    scene.view_settings.view_transform = "Standard"
    r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format, r.ffmpeg.codec, r.ffmpeg.constant_rate_factor = "MPEG4", "H264", "HIGH"
    r.filepath = target
    bpy.ops.render.render(animation=True)
    assert os.path.getsize(target) > 10000


if "--" in sys.argv:
    folder, target, fps = sys.argv[sys.argv.index("--") + 1:]
    encode(folder, target, int(fps))
else:
    compose(*sys.argv[1:3])
