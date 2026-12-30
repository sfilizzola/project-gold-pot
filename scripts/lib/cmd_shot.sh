# scripts/ue shot [out.png] [game args...] — launch the game, capture a screenshot once the arena is up.
OUT="${1:-$LOG_DIR/shot.png}"
[ "$#" -gt 0 ] && shift
MAX_SECONDS=40
if editor_running; then
  echo "SHOT REFUSED: an editor has this project open; close it or use 'scripts/ue live shot'."; exit 3
fi
LOG="$LOG_DIR/shot.log"
MARK="$LOG_DIR/.shot_start"
rm -f "$LOG" "$OUT"          # never let a stale image pass
mkdir -p "$(dirname "$OUT")"
touch "$MARK"
# A menu shot has no team: -SandboxMenu=<screen> opens that screen instead.
MODE=""
TEAM_ARGS=(-SandboxTeam=Elves:Guards,Warriors,Brute -SandboxDumpAfter=3)
case " $* " in
  *" -SandboxMenu="*) MODE=menu; TEAM_ARGS=() ;;
  *" -SandboxTeam="*) MODE=team; TEAM_ARGS=(-SandboxDumpAfter=3) ;;
  *" -SandboxUnit="*) MODE=team; TEAM_ARGS=(-SandboxDumpAfter=3) ;;
esac
RES_ARGS=(-ResX=1280 -ResY=720)
case " $* " in *" -ResX="*) RES_ARGS=(-ForceRes) ;; esac   # larger than this display too
# The game reads the first occurrence of a flag, so the caller's go first and win.
"$EDITOR_APP" "$UPROJECT" -game -nosteam "$@" -windowed ${RES_ARGS[@]+"${RES_ARGS[@]}"} -log -unattended -nosplash \
  ${TEAM_ARGS[@]+"${TEAM_ARGS[@]}"} -SandboxShotAfter=5 -abslog="$LOG" >/dev/null 2>&1 &
PID=$!
FOUND=""
DEADLINE=$((SECONDS + MAX_SECONDS))
while [ "$SECONDS" -lt "$DEADLINE" ]; do
  kill -0 "$PID" 2>/dev/null || break
  FOUND="$(find "$PROJECT_DIR/Saved/Screenshots" -name '*.png' -newer "$MARK" -size +0 2>/dev/null | head -1)"
  [ -n "$FOUND" ] && break
  sleep 1
done
sleep 1   # let the file finish writing
if kill -0 "$PID" 2>/dev/null; then kill "$PID"; wait "$PID" 2>/dev/null; fi
[ -n "$FOUND" ] && cp "$FOUND" "$OUT"
[ -f "$LOG" ] || { echo "SHOT FAIL: game produced no log (did it launch?)"; exit 1; }
python3 "$LIB_DIR/check_shot.py" "$LOG" "$OUT" $MODE
RC=$?
echo "(full log: $LOG)"
exit "$RC"
