#!/usr/bin/env python3
"""Judge a screenshot run: the arena must have spawned (state dump present, no errors) and the PNG must be real.

Usage: check_shot.py <logfile> <image.png> [menu|team]
With "menu" a menu screen must have opened instead of the arena; with "team" the
team was chosen by the caller, so any number of characters will do.
Prints SHOT PASS or SHOT FAIL: <reason>. Exit 0 only on pass.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


def fail(reason):
    print(f"SHOT FAIL: {reason}")
    return 1


def main(argv):
    menu = len(argv) == 4 and argv[3] == "menu"
    team = len(argv) == 4 and argv[3] == "team"
    if len(argv) != 3 and not menu and not team:
        print("usage: check_shot.py <logfile> <image.png> [menu|team]", file=sys.stderr)
        return 2
    log, image = argv[1], argv[2]

    if menu:
        with open(log, encoding="utf-8", errors="replace") as f:
            text = f.read()
        if "SANDBOX_MENU WBP_" not in text or "SANDBOX_MENU missing" in text:
            return fail("no menu screen opened")
    else:
        run = subprocess.run([sys.executable, os.path.join(HERE, "check_run.py"), log, "--characters", "any" if team else "9"], capture_output=True, text=True)
        if run.returncode != 0:
            print(run.stdout.strip())
            return fail("the arena was not up (no valid state dump), so a screenshot would not show the game")
    if not os.path.isfile(image):
        return fail(f"no image was written at {image}")
    if os.path.getsize(image) == 0:
        return fail("the image file is empty")
    with open(image, "rb") as f:
        if f.read(8) != PNG_MAGIC:
            return fail("the file is not a PNG")
    print(f"SHOT PASS: {image} ({os.path.getsize(image)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
