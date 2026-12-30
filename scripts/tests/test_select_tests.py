import os
import subprocess
import sys
import tempfile
import unittest

LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib")
sys.path.insert(0, LIB)

from select_tests import changed, filter_for, select, snapshot  # noqa: E402

M = "Source/SkirmishSandbox/"


def areas(paths, read=lambda path: None):
    return select(paths, read)[0]


class SelectTests(unittest.TestCase):
    def test_folder_decides(self):
        self.assertEqual(areas([M + "Movement/Anything.cpp"]), {"Movement"})
        self.assertEqual(areas([M + "Map/MapPlan.cpp"]), {"Map", "Movement"})
        self.assertEqual(areas([M + "Characters/SkirmishProjectile.h"]), {"Characters", "Movement", "Combat"})

    def test_a_file_runs_what_its_folder_runs(self):
        self.assertEqual(areas([M + "Characters/SkirmishAttackComponent.cpp"]), {"Characters", "Movement", "Combat"})
        self.assertEqual(areas([M + "Sight/ScoutedGround.cpp"]), {"Sight"})

    def test_game_runs_what_it_assembles(self):
        self.assertEqual(areas([M + "Game/SkirmishLaunchOptions.cpp"]), {"Player", "Match", "Sandbox", "UI"})

    def test_ui_generator_runs_ui(self):
        self.assertEqual(areas(["Source/SkirmishSandboxUIGen/SkirmishUIGenLibrary.cpp"]), {"UI"})

    def test_a_test_in_an_unknown_area_runs_all(self):
        text = 'T(FA, "SkirmishSandbox.Map.X") T(FB, "SkirmishSandbox.Loot.Y")'
        self.assertIsNone(areas([M + "Map/Tests/A.cpp"], lambda p: text))

    def test_areas_add_up(self):
        self.assertEqual(areas([M + "Sight/SkirmishSight.cpp", M + "Movement/SkirmishDeploy.cpp"]), {"Sight", "Movement"})

    def test_shared_and_unknown_run_all(self):
        for p in ("Army/ArmyTeam.cpp", "TestSupport/SkirmishTestWorld.h", "Loot/Loot.cpp",
                  "Loose.cpp", "SkirmishSandbox.Build.cs"):
            self.assertIsNone(areas([M + p]), p)
        for p in ("Config/DefaultGame.ini", "Content/Maps/SkirmishArena.umap"):
            self.assertIsNone(areas([p]), p)

    def test_one_all_wins(self):
        self.assertIsNone(areas([M + "Sight/SkirmishSight.cpp", "Config/DefaultGame.ini"]))

    def test_documents_run_nothing(self):
        self.assertEqual(areas(["docs/roadmap.md", "scripts/ue", "SourceArt/UI/a.png"]), set())

    def test_test_file_runs_the_areas_it_names(self):
        text = 'ORDER_TEST(FA, "Movement.Map.X")\n#define T(C, N) X(C, "SkirmishSandbox.Combat." N)'
        self.assertEqual(areas([M + "Army/Tests/A.cpp"], lambda p: text), {"Movement", "Combat"})

    def test_deleted_test_file_runs_all(self):
        self.assertIsNone(areas([M + "Map/Tests/Gone.cpp"]))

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
        self.assertEqual(self.git("rev-parse", "refs/worktree/ue/last-passed").strip(), tree)
        self.assertEqual(self.command("changed", tree), "NONE")

    def test_each_worktree_keeps_its_own_record(self):
        self.command("record", self.command("snapshot"))
        other = os.path.join(self.repo, "other")
        self.git("worktree", "add", "-q", "-b", "other", other)
        seen = subprocess.run(["git", "-C", other, "rev-parse", "-q", "--verify", "refs/worktree/ue/last-passed"])
        self.assertNotEqual(seen.returncode, 0)
        self.assertTrue(self.git("rev-parse", "refs/worktree/ue/last-passed").strip())


if __name__ == "__main__":
    unittest.main()
