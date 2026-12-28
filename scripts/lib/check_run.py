#!/usr/bin/env python3
"""Judge a game run from its log: no errors/crash, and a state dump with the expected characters.

Usage: check_run.py <logfile> [--characters N|any]
Prints RUN PASS or RUN FAIL: <reason>, plus the character positions. Exit 0 only on pass.
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def fail(reason):
    print(f"RUN FAIL: {reason}")
    return 1


def extract_dump(lines):
    """Return the JSON text logged between SANDBOX_DUMP_BEGIN and SANDBOX_DUMP_END, or None."""
    inside, payload = False, []
    for line in lines:
        if "SANDBOX_DUMP_BEGIN" in line:
            inside, payload = True, []
        elif "SANDBOX_DUMP_END" in line and inside:
            return "\n".join(payload)
        elif inside and "{" in line:
            payload.append(line[line.index("{"):])
    return None


def main(argv):
    args = argv[1:]
    expected = 4
    if "--characters" in args:
        i = args.index("--characters")
        expected = None if args[i + 1] == "any" else int(args[i + 1])
        del args[i:i + 2]
    if len(args) != 1:
        print("usage: check_run.py <logfile> [--characters N]", file=sys.stderr)
        return 2
    log = args[0]

    cmd = [sys.executable, os.path.join(HERE, "filter_log.py"), log,
           "--allowlist", os.path.join(HERE, "noise_allowlist.txt")]
    filt = subprocess.run(cmd, capture_output=True, text=True)
    if filt.returncode != 0:
        print(filt.stdout, end="")
        return fail("log has errors or a crash" if filt.returncode == 1 else "log unreadable")

    with open(log, encoding="utf-8", errors="replace") as f:
        raw = extract_dump(f.read().splitlines())
    if raw is None:
        return fail("no complete state dump (SANDBOX_DUMP_BEGIN/END) in the log; the game may not have reached play")
    try:
        state = json.loads(raw)
    except json.JSONDecodeError as e:
        return fail(f"state dump is not valid JSON: {e}")

    characters = state.get("characters", [])
    if (expected is None and not characters) or (expected is not None and len(characters) != expected):
        return fail(f"expected {expected or 'some'} characters, dump has {len(characters)}")
    for d in characters:
        x, y, z = d["location"]
        print(f"  slot {d['slot']}: ({x:.0f}, {y:.0f}, {z:.0f}){' [possessed]' if d.get('possessed') else ''}")
    print(f"RUN PASS: {len(characters)} characters, active slot {state.get('activeSlot')}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
