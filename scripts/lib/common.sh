# Shared helpers for scripts/ue. Source this file; do not execute it.
LIB_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$LIB_DIR/../.." && pwd)"
UPROJECT="$PROJECT_DIR/SkirmishSandbox.uproject"
ENGINE_ROOT="${ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
LOG_DIR="$PROJECT_DIR/Saved/AgentLogs"
ALLOWLIST="$LIB_DIR/noise_allowlist.txt"
EDITOR_APP="$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
EDITOR_CMD="$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd"
mkdir -p "$LOG_DIR"

# Returns 0 if an Unreal editor process has THIS project's .uproject in its arguments.
editor_running() {
  pgrep -f "[U]nrealEditor.*$UPROJECT" >/dev/null 2>&1
}

# Runs filter_log.py with the allowlist. Prints its summary, returns its exit code.
filter_log() {
  python3 "$LIB_DIR/filter_log.py" "$1" --allowlist "$ALLOWLIST"
}
