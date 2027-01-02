"""Pick the units to send to Meshy, where each result goes and what it costs."""
import argparse, json, re, sys
from pathlib import Path

ARMIES = {"dwarves": "Dwarves", "elves": "Elves", "humans": "Humans",
          "orcs-goblins": "Orcs_and_Goblins", "undead": "Undead"}
VIEWS = ("front", "left", "back")
CREDITS = 30
ROOT = Path(__file__).resolve().parents[3]


def normal(name):
    return re.sub(r"[ _]+", "-", name.strip().lower())


def describe(root, army, slug):
    drawings = root / "docs/images/units/meshy" / army / slug
    name = "_".join(word.title() for word in slug.split("-"))
    units = root / "SourceArt/Armies" / ARMIES[army]
    folder = units / name
    if not folder.is_dir():
        folder = units / re.sub(r"_\d+$", "", name)
    files = [f.name.lower() for f in folder.glob("*.blend")]
    # Open worktrees too: a model on an unmerged branch is already paid for.
    # Meshy.blend, directly or under Draft/ or Rebuild/, is how hand imports are filed.
    main = root.parents[1] if root.parent.name == "worktrees" else root
    copies = [folder] + [c / folder.relative_to(root) for c in [main, *main.glob("worktrees/*")]]
    has_meshy = any(
        f.name.lower() == "meshy.blend" or f.name.lower().startswith(f"{name.lower()}_meshy")
        for copy in copies for f in [*copy.glob("*.blend"), *copy.glob("*/Meshy.blend")])
    out, n = folder / f"{name}_meshy.blend", 1
    while out.name.lower() in files:
        n += 1
        out = folder / f"{name}_meshy_{n}.blend"
    status = "has_meshy" if has_meshy else "in_game" if f"{folder.name.lower()}.blend" in files else "new"
    return {"army": army, "unit": slug, "status": status,
            "views": [str(drawings / f"{v}.png") for v in VIEWS], "out": str(out)}


def resolve(root, names, army, unapproved):
    drawn = sorted((p.parent.name, p.name) for p in (root / "docs/images/units/meshy").glob("*/*") if p.is_dir())
    if army and army not in ARMIES:
        raise ValueError(f"unknown army '{army}'; one of: {', '.join(ARMIES)}")
    picked = []
    for name in names:
        wanted_army, _, slug = normal(name).rpartition("/")
        hits = [(a, u) for a, u in drawn
                if (not wanted_army or a == wanted_army) and (not army or a == army) and slug in (u, re.sub(r"-\d+$", "", u))]
        if not hits:
            raise ValueError(f"no drawing for '{name}'")
        if len({a for a, _ in hits}) > 1:
            raise ValueError(f"'{name}' is in two armies: " + ", ".join(f"{a}/{u}" for a, u in hits))
        picked += hits
    if not names and (army or unapproved):
        picked = [(a, u) for a, u in drawn if not army or a == army]
    units = [describe(root, a, u) for a, u in dict.fromkeys(picked)]
    if unapproved and not names:
        units = [u for u in units if u["status"] == "new"]
    for unit in units:
        for view in unit["views"]:
            if not Path(view).is_file():
                raise ValueError(f"missing view: {view}")
    return units


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*")
    parser.add_argument("--army")
    parser.add_argument("--unapproved", action="store_true")
    parser.add_argument("--balance", type=int)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    try:
        units = resolve(args.root, args.names, args.army, args.unapproved)
    except ValueError as error:
        print(error, file=sys.stderr)
        return 2
    credits = CREDITS * len(units)
    print(json.dumps({"units": units, "count": len(units), "credits": credits,
                      "enough": None if args.balance is None else args.balance >= credits}, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
