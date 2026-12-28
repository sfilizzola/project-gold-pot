import os
import subprocess
import sys
import tempfile
import unittest

LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib")
sys.path.insert(0, LIB)

from select_tests import changed, filter_for, select, snapshot  # noqa: E402

P = "Source/SkirmishSandbox/Private/"


def areas(paths, read=lambda path: None):
    return select(paths, read)[0]


class SelectTests(unittest.TestCase):
    def test_movement_file_runs_movement_only(self):
        self.assertEqual(areas([P + "SkirmishFormation.cpp"]), {"Movement"})

    def test_map_file_adds_movement(self):
        self.assertEqual(areas([P + "MapPlan.cpp"]), {"Map", "Movement"})

    def test_ui_header(self):
        self.assertEqual(areas(["Source/SkirmishSandbox/Public/UI/SandboxBuilderWidget.h"]), {"UI"})

    def test_ui_files_that_other_areas_test_run_those_too(self):
        ui = "Source/SkirmishSandbox/Private/UI/"
        self.assertEqual(areas([ui + "SandboxHudState.cpp"]), {"UI", "Sight", "Player", "Orders", "Sandbox"})
        self.assertEqual(areas([ui + "SandboxHudWidgets.cpp"]), {"UI", "Sight"})
        self.assertEqual(areas([ui + "SandboxMenuWidgets.cpp"]), {"UI", "Player", "Sandbox"})
        self.assertEqual(areas([ui + "SandboxSetupWidget.cpp"]), {"UI", "Sandbox"})
        self.assertEqual(areas([P + "ScoutedGround.cpp"]), {"Sight", "UI"})

    def test_a_test_in_an_unknown_area_runs_all(self):
        text = 'T(FA, "SkirmishSandbox.Map.X") T(FB, "SkirmishSandbox.Loot.Y")'
        self.assertIsNone(areas([P + "Tests/A.cpp"], lambda p: text))

    def test_areas_add_up(self):
        self.assertEqual(areas([P + "ArmySight.cpp", P + "ArmyDeploy.cpp"]), {"Sight", "Movement"})

    def test_unknown_file_runs_all(self):
        self.assertIsNone(areas([P + "Brandnew.cpp"]))

    def test_shared_files_run_all(self):
        for p in (P + "ArmyRules.cpp", P + "Tests/SandboxTestWorld.h", "Config/DefaultGame.ini",
                  "Content/Maps/SandboxArena.umap", "Source/SkirmishSandbox/SkirmishSandbox.Build.cs"):
            self.assertIsNone(areas([p]), p)

    def test_one_all_wins(self):
        self.assertIsNone(areas([P + "ArmySight.cpp", "Config/DefaultGame.ini"]))

    def test_documents_run_nothing(self):
        self.assertEqual(areas(["docs/roadmap.md", "scripts/ue", "SourceArt/UI/a.png"]), set())

    def test_test_file_runs_the_areas_it_names(self):
        text = 'ORDER_TEST(FA, "Movement.Map.X")\n#define T(C, N) X(C, "SkirmishSandbox.Combat." N)'
        self.assertEqual(areas([P + "Tests/A.cpp"], lambda p: text), {"Movement", "Combat"})

    def test_deleted_test_file_runs_all(self):
        self.assertIsNone(areas([P + "Tests/Gone.cpp"]))

    def test_filter(self):
        self.assertEqual(filter_for({"Movement", "Combat"}),
                         "^SkirmishSandbox.Combat.+^SkirmishSandbox.Movement.")


class SnapshotTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.repo = self.dir.name
        self.git("init", "-q")
        self.git("config", "user.email", "t@example.com")
        self.git("config", "user.name", "t")
        self.write("a.txt", "one\n")
        self.git("add", "-A")
        self.git("commit", "-qm", "first")

    def tearDown(self):
        self.dir.cleanup()

    def git(self, *args):
        return subprocess.run(["git", "-C", self.repo, *args], check=True, capture_output=True, text=True).stdout

    def write(self, name, text):
        with open(os.path.join(self.repo, name), "w") as f:
            f.write(text)

    def command(self, *args):
        return subprocess.run([sys.executable, os.path.join(LIB, "select_tests.py"), *args], cwd=self.repo,
                              check=True, capture_output=True, text=True).stdout.strip()

    def test_snapshot_sees_uncommitted_and_untracked(self):
        before = snapshot(self.repo)
        self.write("a.txt", "two\n")
        self.write("b c.txt", "new\n")
        status = self.git("status", "--porcelain")
        self.assertEqual(changed(self.repo, before, snapshot(self.repo)), ["a.txt", "b c.txt"])
        self.assertEqual(self.git("status", "--porcelain"), status)

    def test_committing_changes_nothing(self):
        self.write("a.txt", "two\n")
        self.write("b.txt", "new\n")
        before = snapshot(self.repo)
        self.git("add", "-A")
        self.git("commit", "-qm", "second")
        self.assertEqual(snapshot(self.repo), before)

    def test_rename_lists_both_paths(self):
        before = snapshot(self.repo)
        self.git("mv", "a.txt", "d.txt")
        self.assertEqual(changed(self.repo, before, snapshot(self.repo)), ["a.txt", "d.txt"])

    def test_missing_record_means_all(self):
        self.assertEqual(self.command("changed", "0" * 40), "ALL")
        self.assertEqual(self.command("changed", ""), "ALL")

    def test_recorded_snapshot_means_nothing_left(self):
        tree = self.command("snapshot")
        self.command("record", tree)
        self.assertEqual(self.git("rev-parse", "refs/ue/last-passed").strip(), tree)
        self.assertEqual(self.command("changed", tree), "NONE")


if __name__ == "__main__":
    unittest.main()
