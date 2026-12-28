#!/usr/bin/env python3
"""Check which areas include which.  Usage: check_boundaries.py <repo>

An area may include its own layer and the earlier ones. Known violations are listed in boundary_baseline.txt:
a new one fails, and so does a listed one that is gone, so the list only gets shorter.
Also fails when docs/code-map.md and the source files disagree, so the map can be trusted.
"""
import os
import re
import sys

from select_tests import MODULE, NAMED

LAYERS = (("Army",), ("Map",), ("Movement",), ("Characters",), ("Combat",), ("Sight",), ("Orders",), ("Match",),
          ("Player",), ("Sandbox",), ("UI",), ("Game",))
LAYER = {area: number for number, areas in enumerate(LAYERS) for area in areas}
EXEMPT = ("TestSupport",)  # and every <Area>/Tests folder
BASELINE = "scripts/lib/boundary_baseline.txt"

CODE_MAP = "docs/code-map.md"
MAPPED = re.compile(r'^\| `(\w+)` \|', re.M)

COMMENT = re.compile(r'/\*.*?\*/|//[^\n]*', re.S)
INCLUDE = re.compile(r'^\s*#\s*include\s+["<]([^">]+)[">]', re.M)


def violations(files):
    """files: path under the module -> text. The sorted list of what breaks the rules."""
    headers = {os.path.basename(path) for path in files if path.endswith(".h")}
    found = set()
    for path, text in files.items():
        parts = path.split("/")
        if len(parts) < 2:
            if path.split(".")[0] != "SkirmishSandbox":
                found.add(f"{path} -> not in an area folder")
            continue
        if parts[0] in EXEMPT:
            continue
        area = parts[0]
        if parts[1] == "Tests":
            found.update(f"{path} -> test named for {name}" for name in NAMED.findall(text) if name != area)
            continue
        if area not in LAYER:
            found.add(f"{path} -> {area} is not an area")
            continue
        for include in INCLUDE.findall(COMMENT.sub("", text)):
            if include in files:
                other = include.split("/")[0]
                if LAYER.get(other, len(LAYERS)) > LAYER[area]:
                    found.add(f"{path} -> {include}")
            elif os.path.basename(include) in headers:
                found.add(f"{path} -> {include} (write it with its area)")
    return sorted(found)


LONGEST = 600


def oversized(files):
    """(path, lines) of each source file over LONGEST, tests aside. A warning to the owner, never a failure."""
    return sorted((path, text.count("\n")) for path, text in files.items() if text.count("\n") > LONGEST
                  and path.split("/")[0] not in EXEMPT and "/Tests/" not in path)


def unmapped(files, code_map):
    """Where the code map and the files (tests aside) disagree. A .h and its .cpp are one row."""
    stems = {os.path.splitext(path)[0] for path in files
             if "/" in path and path.split("/")[0] not in EXEMPT and "/Tests/" not in path}
    listed = set(MAPPED.findall(code_map))
    names = {stem.rsplit("/", 1)[-1] for stem in stems}
    return ([f"{stem} is not in {CODE_MAP}" for stem in sorted(stems) if stem.rsplit("/", 1)[-1] not in listed]
            + [f"{name} is in {CODE_MAP} but no file has that name" for name in sorted(listed - names)])


def judge(found, baseline):
    """(passed, the lines to show)."""
    new = [f"NEW    {line}" for line in found if line not in baseline]
    gone = [f"FIXED  {line} (remove it from {BASELINE})" for line in baseline if line not in found]
    return not new and not gone, new + gone


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    module = os.path.join(argv[1], MODULE)
    files = {os.path.relpath(os.path.join(folder, name), module).replace(os.sep, "/"): read(os.path.join(folder, name))
             for folder, _, names in os.walk(module) for name in names if name.endswith((".h", ".cpp"))}
    if not files:
        return 0
    listed = os.path.join(argv[1], BASELINE)
    baseline = [line for line in read(listed).splitlines() if line] if os.path.exists(listed) else []
    found = violations(files)
    passed, lines = judge(found, baseline)
    for path, count in oversized(files):
        print(f"WARNING {path} has {count} lines (over {LONGEST}): it probably needs a refactor")
    code_map = os.path.join(argv[1], CODE_MAP)
    if os.path.exists(code_map):
        stale = unmapped(files, read(code_map))
        passed, lines = passed and not stale, lines + stale
    for line in lines:
        print(line)
    print(f"BOUNDARIES PASS: {len(found)} known violations" if passed else f"BOUNDARIES FAIL: {len(lines)} changes")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
