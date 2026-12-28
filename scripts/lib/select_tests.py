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
TESTS = MODULE + "Private/Tests/"
NOTHING_DIRS = ("docs/", "scripts/", "SourceArt/")
NOTHING_FILES = (".gitignore", ".gitattributes", ".mcp.json")
UI_DIRS = (MODULE + "Public/UI/", MODULE + "Private/UI/", "Source/SkirmishSandboxUIGen/")

# Source file name without extension -> the areas whose tests cover it. A file that is not here runs everything.
TABLE = {stem: tuple(areas.split()) for stems, areas in (
    ("GeneratedMap MapGenSettings MapLayers MapMeshComponent MapPath MapPlan MapScatter MapShapes MapTerrain "
     "SandboxArena SandboxSky", "Map Movement"),
    ("SandboxAnimInstance AnimNotify_SandboxStrike SandboxArmyBodies SandboxProjectile", "Characters Movement Combat"),
    ("SandboxDummy", "Characters Movement Combat Sight Player"),
    ("SkirmishFormation SkirmishPlacement ArmyDeploy", "Movement"),
    ("ArmyBattleComponent ArmyCombat ArmyEngage ArmyFieldQueries", "Combat"),
    ("ArmySight ArmySightComponent", "Sight"),
    ("ScoutedGround", "Sight UI"),
    ("GroupCommandComponent", "Orders Movement Combat Sandbox"),
    ("GroupOrders", "Orders Movement Combat"),
    ("ArmyMatch", "Match"),
    ("SandboxGameMode", "Match Sandbox"),
    ("SandboxController", "Player Match Orders"),
    ("SandboxOrders", "Player Orders"),
    ("SandboxArrange SandboxCamera SandboxGamepad", "Player"),
    ("SandboxMenu", "UI Player"),
    ("SandboxHUD", "UI"),
    ("SandboxUnitTest SandboxUnitTestController SandboxCombatLog SandboxDebug", "Sandbox"),
    ("TestCourse", "Sandbox Sight"),
    # UI files, and ScoutedGround, that tests of other areas check too.
    ("SandboxHudState", "UI Sight Player Orders Sandbox"),
    ("SandboxHudWidgets", "UI Sight"),
    ("SandboxMenuWidgets", "UI Player Sandbox"),
    ("SandboxSetupWidget", "UI Sandbox"),
) for stem in stems.split()}

NAMED = re.compile(r'"(?:SkirmishSandbox\.)?(' + "|".join(AREAS) + r')\.')
FULL_NAME_AREA = re.compile(r'"SkirmishSandbox\.(\w+)\.')


def areas_for(path, read):
    """The areas one changed file needs, or None for all of them."""
    if path.startswith(NOTHING_DIRS) or path.endswith(".md") or path in NOTHING_FILES:
        return set()
    if path.startswith(TESTS):
        text = read(path) if path.endswith(".cpp") else None
        if not text or set(FULL_NAME_AREA.findall(text)) - set(AREAS):  # a misspelt or new area
            return None
        return set(NAMED.findall(text)) or None
    stem, extension = os.path.splitext(os.path.basename(path))
    if path.startswith(MODULE) and extension in (".cpp", ".h") and stem in TABLE:
        return set(TABLE[stem])
    return {"UI"} if path.startswith(UI_DIRS) else None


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
