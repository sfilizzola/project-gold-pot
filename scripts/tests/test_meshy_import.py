import shutil, subprocess, tempfile, unittest
from pathlib import Path

BLENDER = Path("/Applications/Blender.app/Contents/MacOS/Blender")
SCRIPT = Path(__file__).resolve().parents[2] / ".claude/skills/meshy-units/import_unit.py"
FIXTURE = """
import bpy, sys
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.mesh.primitive_cube_add()
d = sys.argv[-1]
bpy.ops.export_scene.gltf(filepath=d + "/cube.glb")
img = bpy.data.images.new("drawing", 64, 64)
img.filepath_raw = d + "/drawing.png"
img.file_format = "PNG"
img.save()
"""


def blender(*args):
    return subprocess.run([str(BLENDER), "-b", "--factory-startup", "--python-exit-code", "1", *args],
                          capture_output=True, text=True, timeout=300)


@unittest.skipUnless(BLENDER.exists(), "Blender is not installed")
class MeshyImport(unittest.TestCase):
    def test_imports_once_and_never_overwrites(self):
        d = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, d)
        self.assertEqual(blender("--python-expr", FIXTURE, "--", str(d)).returncode, 0)
        out, sheet = d / "New_Unit/Cube_meshy.blend", d / "sheet.png"
        args = ["-P", str(SCRIPT), "--", str(d / "cube.glb"), str(out), str(sheet)] + [str(d / "drawing.png")] * 3
        run = blender(*args)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn("TRIS 12", run.stdout)
        self.assertTrue(out.is_file() and sheet.is_file())
        before = out.read_bytes()
        self.assertNotEqual(blender(*args).returncode, 0)
        self.assertEqual(out.read_bytes(), before)


if __name__ == "__main__":
    unittest.main()
