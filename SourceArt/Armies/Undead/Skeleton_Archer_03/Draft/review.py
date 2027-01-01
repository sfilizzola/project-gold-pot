"""Builds the model, scores its outline against the drawing and writes the review sheets.
Run from anywhere with a Python that has Pillow and numpy: python3 review.py"""
import json, os, subprocess, tempfile
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
REF, OUT = os.path.join(HERE, "..", "ref"), os.path.join(HERE, "Previews")
RAW = os.path.join(OUT, "raw")
BLENDER = os.environ.get("BLENDER_BIN", "/Applications/Blender.app/Contents/MacOS/Blender")
GATE = os.path.join(HERE, "../../../../../.claude/skills/blender-image-to-3d/scripts/world_gate.py")
BLEND = os.path.join(HERE, "Skeleton_Archer_03.blend")
TMP = tempfile.mkdtemp()


def blender(*args):
    r = subprocess.run([BLENDER, "--background", "--python-exit-code", "1", *args], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout[-3000:] + r.stderr[-3000:]
    return r.stdout


def matte(view):
    a = np.array(Image.open(f"{REF}/turn_{view}.png").convert("RGB")).astype(int)
    d = np.abs(a - 255).sum(2)
    m = d > 40
    m[728:] = (((a.max(2) - a.min(2)) > 18) & (d > 60))[728:] | (d > 220)[728:]  # drop the contact shadow
    path = f"{TMP}/matte_{view}.png"
    Image.fromarray(np.dstack([a * 0, m * 255]).astype(np.uint8), "RGBA").save(path)
    return path


def on_white(path, bg=(255, 255, 255), size=None):
    im = Image.open(path).convert("RGBA")
    if size:
        im = im.resize(size, Image.LANCZOS)
    c = Image.new("RGB", im.size, bg)
    c.paste(im, (0, 0), im)
    return c


def strip(images, name, bg="white"):
    c = Image.new("RGB", (sum(i.width for i in images) + 10 * len(images), max(i.height for i in images)), bg)
    x = 0
    for i in images:
        c.paste(i, (x, 0))
        x += i.width + 10
    c.save(os.path.join(OUT, name))


print(blender("--python", os.path.join(HERE, "build_model.py")).split("PARTS")[1].split("\n")[0])
blender(BLEND, "--python", os.path.join(HERE, "render_model.py"))
print("\n".join(l for l in blender(BLEND, "--python", os.path.join(HERE, "bend.py")).splitlines() if "cm" in l or "BEND" in l))

# the skill's gate assumes metres; these masters are centimetres, so its camera has to stand further off
cm_gate = f"{TMP}/world_gate_cm.py"
open(cm_gate, "w").write(open(GATE).read().replace("0.01, 100.0", "1.0, 10000.0").replace("back * 20.0", "back * 2000.0"))

over, colors = [], []
for view, az, axis in (("front", 0, 176.5), ("side", 270, 150), ("back", 180, 243)):
    blender("--python", cm_gate, "--", "--blend", BLEND, "--out", f"{TMP}/gate", "--matte", matte(view), "--az", str(az),
            "--m-per-px", "0.238420", "--axis-col", str(axis), "--ground-row", "754", "--collections", "LOD0", "--name", view)
    iou = json.load(open(f"{TMP}/gate/gate_{view}.json"))["iou"]
    print(view, "IoU", round(100 * iou, 2))
    ref = Image.open(f"{REF}/turn_{view}.png").convert("RGB")
    gray = on_white(f"{RAW}/{view}.png", size=ref.size)
    color = on_white(f"{RAW}/color_{view}.png", size=ref.size)
    mix = Image.blend(ref, gray, .5)
    ImageDraw.Draw(mix).text((5, 5), f"{view} IoU {100 * iou:.1f}%", fill=(0, 0, 0))
    strip([ref, gray, mix], f"compare_{view}.png")
    strip([ref, color], f"color_{view}.png")
    over.append(mix)
    colors.append((ref, color))
strip(over, "overlays.png")

# drawing left, model right, same crop
crops = {"head": (0, (100, 10, 250, 200), 4), "chest": (0, (90, 180, 260, 390), 3),
         "hand_arrow": (0, (5, 290, 100, 480), 4), "hand_bow": (0, (270, 240, 395, 345), 4),
         "feet": (0, (30, 660, 330, 764), 3), "quiver": (2, (260, 10, 410, 350), 3),
         "skull_back": (2, (180, 10, 300, 150), 4)}
for name, (v, box, k) in crops.items():
    strip([im.crop(box).resize(((box[2] - box[0]) * k, (box[3] - box[1]) * k), Image.LANCZOS) for im in colors[v]],
          f"detail_{name}.png")

gray, light = (225, 225, 225), lambda n: on_white(f"{RAW}/{n}.png", (225, 225, 225))
strip([light(f"color_turn{i}") for i in range(4)], "turnaround.png")
strip([light("color_head"), light("color_weapon0"), light("color_weapon1")], "detail_angles.png")
refs = os.environ.get("REF_SHEETS", f"{TMP}/refs")   # reference frames are never committed
os.makedirs(refs, exist_ok=True)
print("\n".join(l for l in blender(BLEND, "--python", os.path.join(HERE, "keys.py"), "--", refs).splitlines() if l.startswith("KEY")))
for action, keys in json.load(open(f"{RAW}/keys.json")).items():
    for view in ("side", "game"):
        for folder, stem, name in ((RAW, "key", f"{OUT}/keys_{action}_{view}.png"),
                                   (None, None, f"{refs}/compare_{action}_{view}.png")):
            rows = [[on_white(f"{RAW}/key_{action}_{i}_{view}.png", (225, 225, 225)) for i in range(len(keys))]]
            if folder is None:
                rows.insert(0, [on_white(f"{refs}/ref_{action}_{i}_{view}.png", (205, 215, 225)) for i in range(len(keys))])
            w, h = rows[0][0].size
            sheet = Image.new("RGB", (w * len(keys), h * len(rows)), "white")
            draw = ImageDraw.Draw(sheet)
            for r, row in enumerate(rows):
                for i, im in enumerate(row):
                    sheet.paste(im, (i * w, r * h))
                    who = "Ranger 02" if len(rows) == 2 and r == 0 else "Skeleton"
                    draw.text((i * w + 10, r * h + 8), f"{who} - {action} {keys[i][0]} ({keys[i][1]})", fill=(0, 0, 0), font_size=22)
            sheet.save(name)
print("\n".join(l for l in blender(BLEND, "--python", os.path.join(HERE, "lods.py"), "--", RAW).splitlines() if l.startswith("LOD")))
# every level at close size, then at smaller screen heights (pixels of the 230 cm frame)
rows = []
for height in (560, 200, 100, 50):
    rows.append(Image.new("RGB", (4 * 3 * 510, 560), (225, 225, 225)))
    for level in range(4):
        for i in range(3):
            im = on_white(f"{RAW}/lod{level}_{i}.png", (225, 225, 225))
            im = im.resize((round(500 * height / 560), height), Image.LANCZOS)
            rows[-1].paste(im, ((level * 3 + i) * 510, 0))
    rows[-1] = rows[-1].crop((0, 0, rows[-1].width, height + 10))
sheet = Image.new("RGB", (rows[0].width, sum(r.height for r in rows) + 40), (225, 225, 225))
draw = ImageDraw.Draw(sheet)
for level in range(4):
    draw.text((level * 1530 + 10, 5), f"LOD{level}", fill=(0, 0, 0), font_size=30)
y = 40
for r in rows:
    sheet.paste(r, (0, y))
    y += r.height
sheet.save(os.path.join(OUT, "lods.png"))
for pose in ("neutral", "crouch", "overhead", "twist", "draw"):
    strip([on_white(f"{RAW}/{pose}_{v}.png", (225, 225, 225)) for v in "abc"], f"bend_{pose}.png")
for n in ("follow", "formation"):
    light(n).save(f"{OUT}/{n}.png")
