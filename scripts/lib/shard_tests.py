#!/usr/bin/env python3
"""Split the full suite over several editors and judge their reports as one run.

Usage: shard_tests.py plan <list.log> <n>          print one test filter per editor
       shard_tests.py merge <list.log> <report>... judge the shards' index.json files
"""
import json
import re
import sys

from select_tests import AREAS, filter_for

LISTED = re.compile(r"Display: \t'(SkirmishSandbox\.[^']+)'")


def listed(log_text):
    """Our test names as `Automation List` printed them."""
    return LISTED.findall(log_text)


def area_of(name):
    return name.split(".")[1]


def shards(names, n):
    """Whole areas, the largest first onto the emptiest shard. No shard is empty."""
    by_area = {}
    for name in names:
        by_area.setdefault(area_of(name), []).append(name)
    out = [[] for _ in range(max(1, min(n, len(by_area))))]
    for area in sorted(by_area, key=lambda a: (-len(by_area[a]), a)):
        min(out, key=len).extend(by_area[area])
    return [shard for shard in out if shard]


def shard_filter(names):
    areas = {area_of(n) for n in names} & set(AREAS)
    strays = sorted(n for n in names if area_of(n) not in AREAS)
    return "+".join(([filter_for(areas)] if areas else []) + strays)


def merge(expected, reports):
    """(passed, lines to print). A test counts only if a report says it succeeded."""
    lines, states, bad = [], {}, False
    for path in reports:
        try:
            with open(path, encoding="utf-8-sig") as f:  # Unreal writes a UTF-8 BOM
                report = json.load(f)
        except (OSError, json.JSONDecodeError) as e:
            lines.append(f"NO REPORT from {path}: {e}")
            bad = True
            continue
        if report.get("notRun", 0) + report.get("inProcess", 0):
            lines.append(f"INCOMPLETE {path}")
            bad = True
        for test in report.get("tests", []):
            name = test.get("fullTestPath", test.get("testDisplayName", "?"))
            ok = test.get("state") == "Success"
            states[name] = states.get(name, True) and ok
            lines.append(f"{'PASS' if ok else 'FAIL'}  {name}  [{test.get('state', '?')}] {'' if ok else path}".rstrip())
            if not ok:
                for entry in test.get("entries", []):
                    event = entry.get("event", {})
                    if event.get("type") in ("Error", "Warning"):
                        lines.append(f"      {event['type']}: {event.get('message', '')}")
    missing = sorted(set(expected) - set(states))
    lines += [f"NOT RUN  {name}" for name in missing]
    failed = sum(1 for ok in states.values() if not ok)
    if not expected:
        lines.append("TESTS FAIL: the engine listed no tests")
        return False, lines
    if bad or missing or failed:
        lines.append(f"TESTS FAIL: {failed} failed, {len(missing)} not run, {len(expected)} listed")
        return False, lines
    lines.append(f"TESTS PASS: {len(states)} passed")
    return True, lines


def read_names(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return listed(f.read())
    except OSError:
        return []


def main(argv):
    if len(argv) == 4 and argv[1] == "plan":
        names = read_names(argv[2]) or [f"SkirmishSandbox.{area}." for area in AREAS]
        for shard in shards(names, int(argv[3])):
            print(shard_filter(shard))
        return 0
    if len(argv) >= 4 and argv[1] == "merge":
        passed, lines = merge(read_names(argv[2]), argv[3:])
        print("\n".join(lines))
        return 0 if passed else 1
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
