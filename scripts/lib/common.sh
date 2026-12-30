# Shared helpers for scripts/ue. Source this file; do not execute it.
LIB_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$LIB_DIR/../.." && pwd)"
UPROJECT="$PROJECT_DIR/SkirmishSandbox.uproject"
if [[ "$OSTYPE" == msys* ]]; then
  PLATFORM=Win64
  if [[ -z "${ENGINE_ROOT:-}" && ! -d "$HOME/Epic Games/UE_5.9" ]]; then
    ENGINE_ROOT="C:/Program Files/Epic Games/UE_5.9"
  fi

  ENGINE_ROOT="$(cygpath -u "${ENGINE_ROOT:-$HOME/Epic Games/UE_5.9}")"
  BUILD_TOOL="$ENGINE_ROOT/Engine/Build/BatchFiles/Build.bat"
  EDITOR_APP="$ENGINE_ROOT/Engine/Binaries/Win64/UnrealEditor.exe"
  EDITOR_CMD="$ENGINE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
  UPROJECT="$(cygpath -m "$UPROJECT")"
  # Git Bash often finds the Windows Store alias instead of Python.
  python3() { "$ENGINE_ROOT/Engine/Binaries/ThirdParty/Python3/3.13/Win64/python.exe" -X utf8 "$@"; }
else
  PLATFORM=Mac
  ENGINE_ROOT="${ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
  BUILD_TOOL="$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh"
  EDITOR_APP="$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
  EDITOR_CMD="$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd"
  # macOS installations without GNU coreutils still need a limit on headless runs.
  if ! command -v timeout >/dev/null; then
    timeout() {
      python3 -c 'import subprocess, sys
try:
    sys.exit(subprocess.call(sys.argv[2:], timeout=int(sys.argv[1])))
except subprocess.TimeoutExpired:
    sys.exit(124)' "$@"
    }
  fi
fi
LOG_DIR="$PROJECT_DIR/Saved/AgentLogs"
ALLOWLIST="$LIB_DIR/noise_allowlist.txt"
mkdir -p "$LOG_DIR"

# Returns 0 if an Unreal editor process has THIS project's .uproject in its arguments.
editor_running() {
  if [[ "$PLATFORM" == Win64 ]]; then
    UE_PROJECT="$UPROJECT" powershell.exe -NoProfile -Command '
      $running = Get-CimInstance Win32_Process -Filter "Name = `"UnrealEditor.exe`"" |
        Where-Object { $_.CommandLine -and $_.CommandLine.Replace("\", "/").IndexOf($env:UE_PROJECT, [StringComparison]::OrdinalIgnoreCase) -ge 0 }
      if ($running) { exit 0 }
      exit 1'
    return
  fi
  pgrep -f "[U]nrealEditor.*$UPROJECT" >/dev/null 2>&1
}

# Runs filter_log.py with the allowlist. Prints its summary, returns its exit code.
filter_log() {
  python3 "$LIB_DIR/filter_log.py" "$1" --allowlist "$ALLOWLIST"
}
