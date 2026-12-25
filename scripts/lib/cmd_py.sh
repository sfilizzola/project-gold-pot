# scripts/ue py <script.py> [editor args...] — run a Python script in a headless editor (commandlet), print its output.
SCRIPT_PATH="$1"
[ "$#" -gt 0 ] && shift
if [ -z "$SCRIPT_PATH" ] || [ ! -f "$SCRIPT_PATH" ]; then echo "usage: scripts/ue py <script.py> [editor args...]"; exit 2; fi
SCRIPT_ABS="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)/$(basename "$SCRIPT_PATH")"
if editor_running; then
  echo "PY REFUSED: an editor has this project open; use 'scripts/ue live py' instead."; exit 3
fi
LOG="$LOG_DIR/py.log"
rm -f "$LOG"
timeout 300 "$EDITOR_CMD" "$UPROJECT" -run=pythonscript -script="$SCRIPT_ABS" \
  -unattended -nop4 -nosplash -NullRHI -abslog="$LOG" "$@" >/dev/null 2>&1
# Show only what the script printed: the lines between the commandlet's start and end markers.
awk '/Running Python script:/{on=1; next} /Python script (executed|failed)/{on=0} on' "$LOG" | sed -E 's/^\[[^]]*\]\[[^]]*\]//; s/^LogPython: (Display: )?//'
python3 "$LIB_DIR/filter_log.py" "$LOG" --allowlist "$ALLOWLIST" >/dev/null
RC=$?
[ "$RC" -eq 0 ] && echo "PY PASS (full log: $LOG)" || echo "PY FAIL (full log: $LOG)"
exit "$RC"
