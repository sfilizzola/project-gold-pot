#!/usr/bin/env python3
"""Summarise an Unreal or build log: counts errors and warnings, detects crashes.

Usage: filter_log.py <logfile> [--allowlist FILE]
Exit 0 only when there are no errors and no crash markers. Unreadable input is a failure.
"""
import re
import sys

ERROR_RE = re.compile(r": Error:|\berror(?: [A-Z]+\d+)?:")
WARNING_RE = re.compile(r": Warning:|\bwarning(?: [A-Z]+\d+)?:")
CRASH_RE = re.compile(r"Fatal error|Assertion failed|Unhandled Exception|=== Critical error")


def load_allowlist(path):
    if not path:
        return []
    with open(path, encoding="utf-8", errors="replace") as f:
        return [l.strip() for l in f if l.strip() and not l.startswith("#")]


def main(argv):
    args = argv[1:]
    allow_path = None
    if "--allowlist" in args:
        i = args.index("--allowlist")
        allow_path = args[i + 1]
        del args[i:i + 2]
    if len(args) != 1:
        print("usage: filter_log.py <logfile> [--allowlist FILE]", file=sys.stderr)
        return 2
    try:
        allow = load_allowlist(allow_path)
        with open(args[0], encoding="utf-8", errors="replace") as f:
            lines = f.read().splitlines()
    except OSError as e:
        print(f"cannot read input: {e}", file=sys.stderr)
        return 2

    errors, warnings, crash = [], 0, False
    for line in lines:
        if any(a in line for a in allow):
            continue
        if CRASH_RE.search(line):
            crash = True
        if ERROR_RE.search(line):
            errors.append(line)
        elif WARNING_RE.search(line):
            warnings += 1

    print(f"ERRORS: {len(errors)}")
    print(f"WARNINGS: {warnings}")
    print(f"CRASH: {'yes' if crash else 'no'}")
    for line in errors:
        print(line)
    return 0 if not errors and not crash else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
