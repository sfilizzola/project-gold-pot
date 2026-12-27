"""Downloads the CC0 texture sets of the generated map into SourceArt/MapTextures.

Run: python3 -I scripts/fetch_map_textures.py
Sources and licence: SourceArt/MapTextures/SOURCES.md. Only the named maps are taken out of each archive.
"""
import os
import sys
import tempfile
import urllib.request
import zipfile

SETS = {
    "Grass": "Grass004",
    "Earth": "Ground109",
    "Stone": "Rock062",
    "Bark": "Bark014",
    "Foliage": "ScatteredLeaves009",
    "Water": "Ice003",
}
# Member suffix in the archive -> our suffix.
MAPS = {"Color": "Color", "NormalDX": "Normal", "Roughness": "Rough"}
WANTED = {"Water": ["NormalDX"]}

DEST = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "SourceArt", "MapTextures")


def main():
    os.makedirs(DEST, exist_ok=True)
    for name, asset in SETS.items():
        url = f"https://ambientcg.com/get?file={asset}_1K-JPG.zip"
        with tempfile.TemporaryDirectory() as folder:
            archive = os.path.join(folder, "set.zip")
            request = urllib.request.Request(url, headers={"User-Agent": "map-texture-fetch"})
            with urllib.request.urlopen(request, timeout=120) as response, open(archive, "wb") as out:
                out.write(response.read())
            with zipfile.ZipFile(archive) as zipped:
                for member in WANTED.get(name, list(MAPS)):
                    data = zipped.read(f"{asset}_1K-JPG_{member}.jpg")  # KeyError if missing
                    with open(os.path.join(DEST, f"T_{name}_{MAPS[member]}.jpg"), "wb") as out:
                        out.write(data)
        print(f"{name}: {asset}")


if __name__ == "__main__":
    sys.exit(main())
