# scripts/ue run [seconds] [game args...] — launch the game, wait for the state dump, report.
SECONDS_MAX="${1:-20}"
[ "$#" -gt 0 ] && shift
if editor_running; then
  echo "RUN REFUSED: an editor has this project open; close it or use 'scripts/ue live'."; exit 3
fi
LOG="$LOG_DIR/run.log"
rm -f "$LOG" "$LOG_DIR/state.json"
"$EDITOR_APP" "$UPROJECT" -game -nosteam -windowed -ResX=1280 -ResY=720 -log -unattended -nosplash \
  -SandboxTeam=Elves:Guards,Warriors,Brute -SandboxDumpAfter=3 -abslog="$LOG" "$@" >/dev/null 2>&1 &
PID=$!
DEADLINE=$((SECONDS + SECONDS_MAX))
while [ "$SECONDS" -lt "$DEADLINE" ]; do
  kill -0 "$PID" 2>/dev/null || break
  grep -q "SANDBOX_DUMP_END" "$LOG" 2>/dev/null && break
  sleep 1
done
if kill -0 "$PID" 2>/dev/null; then kill "$PID"; wait "$PID" 2>/dev/null; fi
[ -f "$LOG" ] || { echo "RUN FAIL: game produced no log (did it launch?)"; exit 1; }
python3 "$LIB_DIR/check_run.py" "$LOG" --characters 9   # the Commander and -SandboxTeam=Elves:Guards,Warriors,Brute: 1 + 4 + 3 + 1 figures
RC=$?
echo "(full log: $LOG)"
exit "$RC"
