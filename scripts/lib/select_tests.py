#!/usr/bin/env python3
"""Choose which test areas to run from the files changed since the last tests that passed.

Usage: select_tests.py snapshot        print a git tree of the working tree as it is now
       select_tests.py changed <tree>  print ALL, NONE or a test filter (reasons go to stderr)
       select_tests.py record <tree>   remember <tree> as tested
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

REF = "refs/ue/last-passed"
AREAS = ("Army", "Map", "Characters", "Movement", "Combat", "Sight", "Orders", "Match", "Player", "UI", "Sandbox")

MODULE = "Source/SkirmishSandbox/"
UI_GEN = "Source/SkirmishSandboxUIGen/"
NOTHING_DIRS = ("docs/", "scripts/", "SourceArt/")
NOTHING_FILES = (".gitignore", ".gitattributes", ".mcp.json")

# A file runs its folder's areas. Army is the base of everything, so it and any unlisted folder run everything.
FOLDERS = {area: (area,) for area in AREAS if area != "Army"}
FOLDERS.update(Map=("Map", "Movement"), Characters=("Characters", "Movement", "Combat"),
               Game=("Player", "Match", "Sandbox", "UI"))   # no tests of its own

# Files that still do more than one job, or that tests of other areas check: more areas, by file name.
# A row goes when the file is split.
EXTRA = {stem: tuple(areas.split()) for stem, areas in (
    ("SkirmishAttackComponent", "Sight"),
    ("SkirmishCameraRigComponent", "Player"),
    ("GroupCommandComponent", "Movement"),
    ("GroupOrders", "Movement Combat"),
    ("SkirmishFieldComponent", "Sandbox"),
    ("SkirmishController", "Match Orders"),
    ("SkirmishOrders", "Orders"),
    ("SkirmishMenu", "UI"),
    ("SkirmishHudState", "Sight Player Orders Sandbox"),
    ("SkirmishHudWidgets", "Sight"),
    ("SkirmishMenuWidgets", "Player Sandbox"),
    ("SandboxSetupWidget", "Sandbox"),
    ("TestCourse", "Sight"),
    ("ScoutedGround", "UI"),
)}

NAMED = re.compile(r'"(?:SkirmishSandbox\.)?(' + "|".join(AREAS) + r')\.')
FULL_NAME_AREA = re.compile(r'"SkirmishSandbox\.(\w+)\.')


def areas_for(path, read):
    """The areas one changed file needs, or None for all of them."""
    if path.startswith(NOTHING_DIRS) or path.endswith(".md") or path in NOTHING_FILES:
        return set()
    if path.startswith(UI_GEN):
        return {"UI"}
    parts = path[len(MODULE):].split("/") if path.startswith(MODULE) else []
    if len(parts) == 3 and parts[1] == "Tests":
        text = read(path) if path.endswith(".cpp") else None
        if not text or set(FULL_NAME_AREA.findall(text)) - set(AREAS):  # a misspelt or new area
            return None
        return set(NAMED.findall(text)) or None
    stem, extension = os.path.splitext(parts[-1] if parts else "")
    if len(parts) < 2 or parts[0] not in FOLDERS or extension not in (".cpp", ".h"):
        return None
    return set(FOLDERS[parts[0]]) | set(EXTRA.get(stem, ()))


def select(paths, read):
    """(areas, one reason per path). areas is None for everything and empty for nothing."""
    chosen, everything, reasons = set(), False, []
    for path in paths:
        areas = areas_for(path, read)
        if areas is None:
            everything = True
        else:
            chosen |= areas
        reasons.append(f"{path}: {'everything' if areas is None else ' '.join(sorted(areas)) or 'nothing'}")
    return (None if everything else chosen), reasons


def filter_for(areas):
    return "+".join(f"^SkirmishSandbox.{area}." for area in sorted(areas))


def git(repo, *args, env=None):
    return subprocess.run(["git", "-C", repo, *args], check=True, capture_output=True, text=True, env=env).stdout


def snapshot(repo):
    """A tree of the tracked and untracked files as they are on disk. The real index is left alone."""
    index = os.path.join(repo, git(repo, "rev-parse", "--git-path", "index").strip())
    with tempfile.TemporaryDirectory() as temp:
        copy = os.path.join(temp, "index")
        if os.path.exists(index):
            shutil.copy2(index, copy)  # keeps git's file times, so unchanged files are not read again
        env = dict(os.environ, GIT_INDEX_FILE=copy)
        git(repo, "add", "-A", env=env)
        return git(repo, "write-tree", env=env).strip()


def changed(repo, since, now):
    return sorted(p for p in git(repo, "diff", "--no-renames", "--name-only", "-z", since, now).split("\0") if p)


def exists(repo, tree):
    return bool(tree) and subprocess.run(["git", "-C", repo, "cat-file", "-e", tree + "^{tree}"],
                                         capture_output=True).returncode == 0


def main(argv):
    repo = git(".", "rev-parse", "--show-toplevel").strip()
    if argv[1:] == ["snapshot"]:
        print(snapshot(repo))
        return 0
    if len(argv) == 3 and argv[1] == "record":
        git(repo, "update-ref", REF, argv[2])
        return 0
    if len(argv) == 3 and argv[1] == "changed":
        if not exists(repo, argv[2]):
            print("no record of a passed run: running everything", file=sys.stderr)
            print("ALL")
            return 0

        def read(path):
            try:
                with open(os.path.join(repo, path), encoding="utf-8", errors="replace") as f:
                    return f.read()
            except OSError:
                return None

        areas, reasons = select(changed(repo, argv[2], snapshot(repo)), read)
        for reason in reasons:
            print(reason, file=sys.stderr)
        print("ALL" if areas is None else filter_for(areas) if areas else "NONE")
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
