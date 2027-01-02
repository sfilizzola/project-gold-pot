import json, shutil, subprocess, sys, tempfile, unittest
from pathlib import Path

SKILL = Path(__file__).resolve().parents[2] / ".claude/skills/meshy-units"
sys.path.insert(0, str(SKILL))
from meshy_units import resolve


class MeshyUnits(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root)
        for unit in ("dwarves/commander", "dwarves/warrior-01", "dwarves/warrior-02", "elves/ent", "elves/oak-sentinel-01"):
            for view in ("front", "left", "back"):
                self.touch(f"docs/images/units/meshy/{unit}/{view}.png")
        self.touch("SourceArt/Armies/Dwarves/Commander/Commander.blend")
        self.touch("SourceArt/Armies/Elves/Ent/ENT_meshy.blend")

    def touch(self, path):
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).touch()

    def cli(self, *args):
        return subprocess.run([sys.executable, str(SKILL / "meshy_units.py"), "--root", str(self.root), *args],
                              capture_output=True, text=True)

    def test_named_unit(self):
        [u] = resolve(self.root, ["Dwarves/Commander"], None, False)
        self.assertEqual((u["unit"], u["status"]), ("commander", "in_game"))
        self.assertEqual([Path(v).name for v in u["views"]], ["front.png", "left.png", "back.png"])
        self.assertTrue(u["out"].endswith("Dwarves/Commander/Commander_Meshy.blend"))

    def test_unnumbered_name_selects_variants_once(self):
        got = resolve(self.root, ["warrior", "Warrior 01"], None, False)
        self.assertEqual([u["unit"] for u in got], ["warrior-01", "warrior-02"])

    def test_unapproved_skips_in_game_and_has_meshy(self):
        self.assertEqual([u["unit"] for u in resolve(self.root, [], "elves", True)], ["oak-sentinel-01"])

    def test_existing_meshy_file_is_not_reused(self):
        [u] = resolve(self.root, ["ent"], None, False)
        self.assertEqual(u["status"], "has_meshy")
        self.assertTrue(u["out"].endswith("Ent_Meshy_2.blend"))

    def test_meshy_file_of_another_session_counts(self):
        self.touch("SourceArt/Armies/Elves/Oak_Sentinel/Draft/Meshy.blend")
        self.assertEqual(resolve(self.root, [], "elves", True), [])

    def test_meshy_file_in_an_open_worktree_counts(self):
        self.touch("worktrees/oak/SourceArt/Armies/Elves/Oak_Sentinel/Meshy.blend")
        [u] = resolve(self.root, ["oak-sentinel-01"], None, False)
        self.assertEqual(u["status"], "has_meshy")
        self.assertNotIn("worktrees", u["out"])

    def test_named_unit_outside_the_army_is_an_error(self):
        with self.assertRaisesRegex(ValueError, "commander"):
            resolve(self.root, ["commander", "ent"], "elves", False)

    def test_army_settles_an_ambiguous_name(self):
        for view in ("front", "left", "back"):
            self.touch(f"docs/images/units/meshy/humans/commander/{view}.png")
        [u] = resolve(self.root, ["commander"], "humans", False)
        self.assertEqual(u["army"], "humans")

    def test_named_units_are_kept_with_unapproved(self):
        self.assertEqual(len(resolve(self.root, ["commander"], None, True)), 1)

    def test_run_from_a_worktree_sees_the_others(self):
        here = self.root / "worktrees/mine"
        shutil.copytree(self.root / "docs", here / "docs")
        self.touch("worktrees/oak/SourceArt/Armies/Elves/Oak_Sentinel/Meshy.blend")
        [u] = resolve(here, ["oak-sentinel-01"], None, False)
        self.assertEqual(u["status"], "has_meshy")

    def test_unknown_name(self):
        with self.assertRaisesRegex(ValueError, "comander"):
            resolve(self.root, ["comander"], None, False)

    def test_name_in_two_armies(self):
        for view in ("front", "left", "back"):
            self.touch(f"docs/images/units/meshy/humans/commander/{view}.png")
        with self.assertRaisesRegex(ValueError, "dwarves/commander"):
            resolve(self.root, ["commander"], None, False)

    def test_missing_view(self):
        (self.root / "docs/images/units/meshy/dwarves/commander/back.png").unlink()
        with self.assertRaisesRegex(ValueError, "back.png"):
            resolve(self.root, ["commander"], None, False)

    def test_cli_cost_and_balance(self):
        out = json.loads(self.cli("warrior", "--balance", "59").stdout)
        self.assertEqual((out["count"], out["credits"], out["enough"]), (2, 60, False))

    def test_cli_nothing_selected(self):
        out = json.loads(self.cli("--army", "dwarves", "--unapproved", "--balance", "0").stdout)
        self.assertEqual(out["count"], 2)
        out = json.loads(self.cli().stdout)
        self.assertEqual((out["count"], out["credits"], out["enough"]), (0, 0, None))

    def test_cli_error(self):
        run = self.cli("comander")
        self.assertEqual((run.returncode, run.stdout), (2, ""))
        self.assertIn("comander", run.stderr)


if __name__ == "__main__":
    unittest.main()
