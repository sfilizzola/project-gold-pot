import json
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SCRIPTS))

from export_armies import ROOT, exported_parent, listed_masters  # noqa: E402


class ExportArmiesTests(unittest.TestCase):
    def test_only_named_units(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            warrior = root / "Dwarves/Warrior/Warrior.blend"
            troll = root / "Orcs_and_Goblins/Troll/Troll.blend"
            for path in (warrior, troll):
                path.parent.mkdir(parents=True)
                path.write_bytes(b"")
            (root / "units.json").write_text(
                json.dumps({"Dwarves": {"Warrior": "spine_01"}, "Orcs_and_Goblins": {"Troll": "spine_01"}})
            )
            self.assertEqual(listed_masters(root, ["Troll"]), [troll])

    def test_unknown_name_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            warrior = root / "Dwarves/Warrior/Warrior.blend"
            warrior.parent.mkdir(parents=True)
            warrior.write_bytes(b"")
            (root / "units.json").write_text(json.dumps({"Dwarves": {"Warrior": "spine_01"}}))
            with self.assertRaisesRegex(ValueError, "Trol1"):
                listed_masters(root, ["Trol1"])

    def test_arrow_hangs_from_the_chest(self):
        self.assertEqual(exported_parent("arrow", "root"), "spine_02")
        self.assertEqual(exported_parent("point", "arrow"), "arrow")
        self.assertEqual(exported_parent("axe_r", "hand_r"), "hand_r")

    def test_only_listed_masters_are_exported_and_drafts_are_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            ready = root / "Dwarves/Warrior/Warrior.blend"
            draft = root / "Elves/High_Archer/High_Archer.blend"
            for path in (ready, draft):
                path.parent.mkdir(parents=True)
                path.write_bytes(b"")
            (root / "units.json").write_text(json.dumps({"Dwarves": {"Warrior": "spine_01"}}))
            self.assertEqual(listed_masters(root), [ready])

    def test_missing_listed_master_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "units.json").write_text(json.dumps({"Dwarves": {"Ghost": "spine_01"}}))
            with self.assertRaises(FileNotFoundError):
                listed_masters(root)

    def test_empty_unit_list_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "units.json").write_text("{}")
            with self.assertRaises(RuntimeError):
                listed_masters(root)

    def test_repo_units_json_matches_masters_and_manifests(self):
        units = json.loads((ROOT / "units.json").read_text())
        masters = listed_masters(ROOT)
        self.assertEqual(len(masters), 13)
        for army, entries in units.items():
            for unit, bone in entries.items():
                self.assertTrue(bone)
                self.assertTrue((ROOT / army / "FBX" / unit / "manifest.json").is_file(), (army, unit))


if __name__ == "__main__":
    unittest.main()
