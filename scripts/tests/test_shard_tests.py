import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))

from shard_tests import listed, merge, shard_filter, shards  # noqa: E402


def names(**areas):
    return [f"SkirmishSandbox.{area}.T{i}" for area, count in areas.items() for i in range(count)]


class ListedTests(unittest.TestCase):
    def test_reads_only_our_names(self):
        log = ("[x]LogAutomationCommandLine: Display: Found 2 Automation Tests\n"
               "[x]LogAutomationCommandLine: Display: \t'AI.Other.Test'\n"
               "[x]LogAutomationCommandLine: Display: \t'SkirmishSandbox.Map.Haze'\n"
               "[x]LogInit: -ExecCmds=\"Automation RunTests SkirmishSandbox.Nope\"\n")
        self.assertEqual(listed(log), ["SkirmishSandbox.Map.Haze"])


class ShardTests(unittest.TestCase):
    def test_whole_areas_balanced(self):
        all_names = names(Army=5, Map=3, Sight=2, UI=2)
        two = shards(all_names, 2)
        self.assertEqual(sorted(len(s) for s in two), [5, 7])
        self.assertEqual(sorted(n for s in two for n in s), sorted(all_names))

    def test_no_empty_shard(self):
        self.assertEqual(len(shards(names(Army=5, Map=3, Sight=2, UI=2), 9)), 4)

    def test_a_name_outside_the_areas_is_placed(self):
        out = shards(names(Army=1) + ["SkirmishSandbox.Odd.T"], 2)
        self.assertEqual(sum(len(s) for s in out), 2)

    def test_filter_names_areas_and_strays(self):
        self.assertEqual(shard_filter(names(Map=2, Army=1) + ["SkirmishSandbox.Odd.T"]),
                         "^SkirmishSandbox.Army.+^SkirmishSandbox.Map.+SkirmishSandbox.Odd.T")


class MergeTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def report(self, name, states):
        path = os.path.join(self.dir.name, name)
        with open(path, "w", encoding="utf-8-sig") as f:
            json.dump({"tests": [{"fullTestPath": n, "state": s} for n, s in states.items()]}, f)
        return path

    def test_all_passed(self):
        ok, lines = merge(["a", "b"], [self.report("1", {"a": "Success"}), self.report("2", {"b": "Success"})])
        self.assertTrue(ok)
        self.assertEqual(lines[-1], "TESTS PASS: 2 passed")

    def test_missing_test_fails_by_name(self):
        ok, lines = merge(["a", "gone"], [self.report("1", {"a": "Success"})])
        self.assertFalse(ok)
        self.assertIn("gone", "\n".join(lines))

    def test_missing_report_fails_by_shard(self):
        ok, lines = merge(["a"], [self.report("1", {"a": "Success"}), os.path.join(self.dir.name, "shard-2")])
        self.assertFalse(ok)
        self.assertIn("shard-2", "\n".join(lines))

    def test_failed_test_fails(self):
        ok, lines = merge(["a"], [self.report("1", {"a": "Fail"})])
        self.assertFalse(ok)
        self.assertTrue(lines[-1].startswith("TESTS FAIL"))

    def test_nothing_listed_fails(self):
        self.assertFalse(merge([], [self.report("1", {"a": "Success"})])[0])


if __name__ == "__main__":
    unittest.main()
