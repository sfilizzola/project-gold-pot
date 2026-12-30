import os
import subprocess
import sys
import tempfile
import unittest

LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib")
sys.path.insert(0, LIB)

from select_tests import changed, filter_for, select  # noqa: E402

M = "Source/SkirmishSandbox/"


def areas(paths, read=lambda path: None):
    return select(paths, read)[0]


class SelectTests(unittest.TestCase):
    def test_folder_decides(self):
        self.assertEqual(areas([M + "Movement/Anything.cpp"]), {"Movement"})
        self.assertEqual(areas([M + "Map/MapPlan.cpp"]), {"Map", "Movement"})
        self.assertEqual(areas([M + "Characters/SkirmishProjectile.h"]), {"Characters", "Movement", "Combat"})
        self.assertEqual(areas([M + "Army/ArmyTeam.cpp"]), {"Army"})

    def test_game_runs_what_it_assembles(self):
        self.assertEqual(areas([M + "Game/SkirmishLaunchOptions.cpp"]), {"Player", "Match", "Sandbox", "UI"})

    def test_ui_generator_runs_ui(self):
        self.assertEqual(areas(["Source/SkirmishSandboxUIGen/SkirmishUIGenLibrary.cpp"]), {"UI"})

    def test_areas_add_up(self):
        self.assertEqual(areas([M + "Sight/SkirmishSight.cpp", M + "Movement/SkirmishDeploy.cpp"]), {"Sight", "Movement"})

    def test_a_file_of_no_area_is_left_for_the_full_run(self):
        for p in (M + "TestSupport/SkirmishTestWorld.h", M + "Loot/Loot.cpp", M + "SkirmishSandbox.Build.cs",
                  "Config/DefaultGame.ini", "Content/Maps/SkirmishArena.umap"):
            chosen, reasons = select([p, M + "Sight/SkirmishSight.cpp"], lambda path: None)
            self.assertEqual(chosen, {"Sight"}, p)
            self.assertIn("left for the full run", reasons[0], p)

    def test_documents_run_nothing(self):
        self.assertEqual(areas(["docs/roadmap.md", "scripts/ue", "SourceArt/UI/a.png"]), set())

    def test_test_file_runs_the_areas_it_names(self):
        text = 'ORDER_TEST(FA, "Movement.Map.X")\n#define T(C, N) X(C, "SkirmishSandbox.Combat." N)'
        self.assertEqual(areas([M + "Army/Tests/A.cpp"], lambda p: text), {"Movement", "Combat"})

    def test_deleted_test_file_runs_its_folder(self):
        self.assertEqual(areas([M + "Sight/Tests/Gone.cpp"]), {"Sight"})

    def test_filter(self):
        self.assertEqual(filter_for({"Movement", "Combat"}),
                         "^SkirmishSandbox.Combat.+^SkirmishSandbox.Movement.")


class ChangedTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.repo = self.dir.name
        self.git("init", "-q", "-b", "dev")
        self.git("config", "user.email", "t@example.com")
        self.git("config", "user.name", "t")
        self.commit("a.txt")

    def tearDown(self):
        self.dir.cleanup()

    def git(self, *args):
        return subprocess.run(["git", "-C", self.repo, *args], check=True, capture_output=True, text=True).stdout

    def write(self, name, text="x\n"):
        with open(os.path.join(self.repo, name), "w") as f:
            f.write(text)

    def commit(self, name):
        self.write(name)
        self.git("add", "-A")
        self.git("commit", "-qm", name)

    def test_branch_lists_its_own_changes_only(self):
        self.git("switch", "-qc", "feature/x")
        self.commit("committed.txt")
        self.git("switch", "-q", "dev")
        self.commit("other.txt")
        self.git("switch", "-q", "feature/x")
        mine = ["a.txt", "b c.txt", "committed.txt"]
        self.write("a.txt", "edited\n")
        self.write("b c.txt")
        self.assertEqual(changed(self.repo), mine)
        self.git("add", "-A")
        self.git("commit", "-qm", "rest")
        self.git("merge", "-q", "--no-edit", "dev")
        self.assertEqual(changed(self.repo), mine)

    def test_dev_lists_only_uncommitted_files(self):
        self.commit("b.txt")
        self.assertEqual(changed(self.repo), [])
        self.git("mv", "a.txt", "d.txt")
        self.assertEqual(changed(self.repo), ["a.txt", "d.txt"])

    def test_works_inside_a_worktree(self):
        other = os.path.join(self.repo, "other")
        self.git("worktree", "add", "-q", "-b", "fix/y", other)
        self.write("other/new.txt")
        self.assertEqual(changed(other), ["new.txt"])

    def test_no_dev_is_an_error(self):
        self.git("branch", "-m", "trunk")
        with self.assertRaises(SystemExit):
            changed(self.repo)


if __name__ == "__main__":
    unittest.main()
