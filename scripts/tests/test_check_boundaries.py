import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))

from check_boundaries import judge, oversized, unmapped, violations  # noqa: E402


class BoundaryTests(unittest.TestCase):
    def test_later_layer_is_a_violation(self):
        self.assertEqual(violations({"Combat/A.cpp": '#include "Player/C.h"', "Player/C.h": ""}),
                         ["Combat/A.cpp -> Player/C.h"])

    def test_same_and_earlier_layers_pass(self):
        files = {"Combat/A.cpp": '#include "Movement/M.h"\n#include "Army/R.h"\n#include "A.generated.h"\n#include "Components/Button.h"',
                 "Movement/M.h": "", "Army/R.h": ""}
        self.assertEqual(violations(files), [])

    def test_movement_characters_combat_are_ordered(self):
        files = {"Movement/M.cpp": '#include "Characters/C.h"', "Characters/C.cpp": '#include "Combat/F.h"',
                 "Characters/C.h": "", "Combat/F.h": ""}
        self.assertEqual(violations(files), ["Characters/C.cpp -> Combat/F.h", "Movement/M.cpp -> Characters/C.h"])

    def test_the_top_areas_are_ordered(self):
        files = {"Game/G.cpp": '#include "UI/U.h"', "UI/U.cpp": '#include "Sandbox/S.h"', "Sandbox/S.cpp": '#include "UI/U.h"',
                 "Player/P.cpp": '#include "Sandbox/S.h"', "Game/G.h": "", "UI/U.h": "", "Sandbox/S.h": ""}
        self.assertEqual(violations(files), ["Player/P.cpp -> Sandbox/S.h", "Sandbox/S.cpp -> UI/U.h"])

    def test_tests_may_include_anything(self):
        self.assertEqual(violations({"Army/Tests/T.cpp": '#include "UI/W.h"', "TestSupport/H.h": '#include "UI/W.h"',
                                     "UI/W.h": ""}), [])

    def test_include_without_its_area_is_reported(self):
        self.assertEqual(violations({"Combat/A.cpp": '#include "C.h"', "Player/C.h": ""}),
                         ["Combat/A.cpp -> C.h (write it with its area)"])

    def test_commented_include_is_ignored(self):
        self.assertEqual(violations({"Combat/A.cpp": '// #include "Player/C.h"\n/*\n#include "Player/C.h"\n*/',
                                     "Player/C.h": ""}), [])

    def test_every_way_of_writing_an_include_is_read(self):
        files = {"Combat/A.cpp": '#include <Player/C.h>\n', "Combat/B.cpp": '#  include "Player/C.h"\n', "Player/C.h": ""}
        self.assertEqual(violations(files), ["Combat/A.cpp -> Player/C.h", "Combat/B.cpp -> Player/C.h"])

    def test_only_the_module_file_may_sit_at_the_root(self):
        self.assertEqual(violations({"SkirmishSandbox.cpp": "", "Loose.cpp": ""}), ["Loose.cpp -> not in an area folder"])

    def test_test_named_for_another_folder(self):
        self.assertEqual(violations({"Map/Tests/T.cpp": 'X(A, "SkirmishSandbox.Sight.Y")'}),
                         ["Map/Tests/T.cpp -> test named for Sight"])

    def test_only_the_baseline_passes(self):
        self.assertTrue(judge(["a -> b"], ["a -> b"])[0])
        self.assertFalse(judge(["a -> b", "c -> d"], ["a -> b"])[0])   # new
        self.assertFalse(judge([], ["a -> b"])[0])                     # fixed, so the line must go

    def test_a_long_source_file_is_named(self):
        long, limit = "x\n" * 601, "x\n" * 600
        files = {"Army/Long.cpp": long, "Army/Ok.cpp": limit, "Army/Tests/T.cpp": long, "TestSupport/H.h": long}
        self.assertEqual(oversized(files), [("Army/Long.cpp", 601)])

    def test_the_code_map_names_every_source_file(self):
        files = {"Army/A.h": "", "Army/A.cpp": "", "Army/B.cpp": "", "Army/Tests/T.cpp": "", "TestSupport/H.h": "",
                 "SkirmishSandbox.cpp": ""}
        self.assertEqual(unmapped(files, "| `A` | does a |\n| `Gone` | left |\n"),
                         ["Army/B is not in docs/code-map.md", "Gone is in docs/code-map.md but no file has that name"])


if __name__ == "__main__":
    unittest.main()
