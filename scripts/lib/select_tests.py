#!/usr/bin/env python3
"""Print the filter for the test areas of the files changed since this branch left dev, or NONE.

Reasons go to stderr. A file that belongs to no area is named there and left for the full run on staging.
"""
import os
import re
import subprocess
import sys

AREAS = ("Army", "Map", "Characters", "Movement", "Combat", "Sight", "Orders", "Match", "Player", "UI", "Sandbox")

MODULE = "Source/SkirmishSandbox/"
UI_GEN = "Source/SkirmishSandboxUIGen/"
NOTHING_DIRS = ("docs/", "scripts/", "SourceArt/")
NOTHING_FILES = (".gitignore", ".gitattributes", ".mcp.json")

# A file runs its folder's areas. What only the full run covers: other areas built on it, and unlisted folders.
FOLDERS = {area: (area,) for area in AREAS}
FOLDERS.update(Map=("Map", "Movement"), Characters=("Characters", "Movement", "Combat"),
               Game=("Player", "Match", "Sandbox", "UI"))   # no tests of its own

NAMED = re.compile(r'"(?:SkirmishSandbox\.)?(' + "|".join(AREAS) + r')\.')


def areas_for(path, read):
    """The areas one changed file needs, or None if it belongs to no area."""
    if path.startswith(NOTHING_DIRS) or path.endswith(".md") or path in NOTHING_FILES:
        return set()
    if path.startswith(UI_GEN):
        return {"UI"}
    parts = path[len(MODULE):].split("/") if path.startswith(MODULE) else []
    if len(parts) < 2 or parts[0] not in FOLDERS:
        return None
    named = NAMED.findall(read(path) or "") if parts[1] == "Tests" else []
    return set(named or FOLDERS[parts[0]])


def select(paths, read):
    """(areas, one reason per path)."""
    chosen, reasons = set(), []
    for path in paths:
        areas = areas_for(path, read)
        chosen |= areas or set()
        reasons.append(f"{path}: {'left for the full run' if areas is None else ' '.join(sorted(areas)) or 'nothing'}")
    return chosen, reasons


def filter_for(areas):
    return "+".join(f"^SkirmishSandbox.{area}." for area in sorted(areas))


def git(repo, *args):
    return subprocess.run(["git", "-C", repo, *args], check=True, capture_output=True, text=True).stdout


def changed(repo):
    """Files that differ from where this branch left dev, committed or not. On dev itself, the uncommitted ones."""
    try:
        base = git(repo, "merge-base", "dev", "HEAD").strip()
    except subprocess.CalledProcessError:
        sys.exit("cannot compare with dev: this repository has no local dev branch")
    names = (git(repo, "diff", "--no-renames", "--name-only", "-z", base)
             + git(repo, "ls-files", "--others", "--exclude-standard", "-z"))
    return sorted({p for p in names.split("\0") if p})


def main():
    repo = git(".", "rev-parse", "--show-toplevel").strip()

    def read(path):
        try:
            with open(os.path.join(repo, path), encoding="utf-8", errors="replace") as f:
                return f.read()
        except OSError:
            return None

    areas, reasons = select(changed(repo), read)
    for reason in reasons:
        print(reason, file=sys.stderr)
    print(filter_for(areas) or "NONE")


if __name__ == "__main__":
    main()
