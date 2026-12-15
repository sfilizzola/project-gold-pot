#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/.."

if git rev-parse --show-toplevel >/dev/null 2>&1 || [ -e .git ]; then
    echo "A Git repository already exists here or in a parent directory. No changes made." >&2
    exit 1
fi
if ! git lfs version >/dev/null 2>&1; then
    echo "Git LFS is required. Install it with: brew install git-lfs" >&2
    exit 1
fi
if ! git config --get user.name >/dev/null || ! git config --get user.email >/dev/null; then
    echo "Configure Git user.name and user.email before creating the initial commit." >&2
    exit 1
fi

# Keep the locally generated Android File Server configuration out of Git.
# Preserve the working copy so the editor's local settings are unchanged.
config_blob=$(python3 - <<'PY' | git hash-object --stdin
from pathlib import Path
import re
import sys

config = Path("Config/DefaultEngine.ini").read_text()
config = re.sub(
    r"(?ms)^\[/Script/AndroidFileServerEditor\.AndroidFileServerRuntimeSettings\]\n.*?(?=^\[|\Z)",
    "",
    config,
)
if re.search(r"(?im)^\s*SecurityToken\s*=", config):
    raise SystemExit("Unexpected security token in project configuration; review it before committing.")
sys.stdout.write(config.rstrip() + "\n")
PY
)

git init -b main
git lfs install --local
git add -A -- . ':(exclude)Config/DefaultEngine.ini'

# Write the sanitized version to the index without changing the working file.
config_blob=$(python3 - <<'PY' | git hash-object -w --stdin
from pathlib import Path
import re
import sys

config = Path("Config/DefaultEngine.ini").read_text()
config = re.sub(
    r"(?ms)^\[/Script/AndroidFileServerEditor\.AndroidFileServerRuntimeSettings\]\n.*?(?=^\[|\Z)",
    "",
    config,
)
if re.search(r"(?im)^\s*SecurityToken\s*=", config):
    raise SystemExit("Unexpected security token in project configuration; review it before committing.")
sys.stdout.write(config.rstrip() + "\n")
PY
)
git update-index --add --cacheinfo 100644 "$config_blob" Config/DefaultEngine.ini
git commit -m "Initial project baseline"
git branch dev
echo
git branch -vv
echo
echo "The local Android File Server section remains in Config/DefaultEngine.ini."
echo "It will appear as a local modification. Keep its token out of future commits."
