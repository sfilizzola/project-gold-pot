#!/usr/bin/env python3
"""Summarise an Unreal automation report (index.json).

Usage: parse_test_report.py <index.json>
Prints one line per test and TESTS PASS / TESTS FAIL. Exit 0 only if at least one test ran
and every test succeeded. The Unreal process exit code is not trustworthy, so this is the verdict.
"""
import json
import sys


def main(argv):
    if len(argv) != 2:
        print("usage: parse_test_report.py <index.json>", file=sys.stderr)
        return 2
    try:
        with open(argv[1], encoding="utf-8-sig") as f:  # Unreal writes a UTF-8 BOM
            report = json.load(f)
    except (OSError, json.JSONDecodeError) as e:
        print(f"TESTS FAIL: cannot read report: {e}")
        return 1

    tests = report.get("tests", [])
    if not tests:
        print("TESTS FAIL: no tests ran (wrong filter, or the module did not load)")
        return 1

    bad = 0
    for t in tests:
        state = t.get("state", "?")
        ok = state in ("Success",)
        bad += 0 if ok else 1
        print(f"{'PASS' if ok else 'FAIL'}  {t.get('fullTestPath', t.get('testDisplayName', '?'))}  [{state}]")
        if not ok:
            for e in t.get("entries", []):
                ev = e.get("event", {})
                if ev.get("type") in ("Error", "Warning"):
                    print(f"      {ev['type']}: {ev.get('message', '')}")
    not_run = report.get("notRun", 0) + report.get("inProcess", 0)
    if bad or not_run:
        print(f"TESTS FAIL: {bad} failed, {not_run} not completed, {len(tests)} total")
        return 1
    print(f"TESTS PASS: {len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
