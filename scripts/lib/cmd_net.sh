# scripts/ue net [seconds] [--lag] [--drop] [game args...] — a host and a guest on this machine play a match by themselves; judge their logs.
# --lag: a round trip of 150 ms, and 1% of the packets lost.
# --drop: kill the guest mid-fight, wait for the host to pause, and relaunch a second guest with -SandboxNetRejoin.
SECONDS_MAX="${1:-240}"
[ "$#" -gt 0 ] && shift
DROP=""
EXTRA=()
while [ "$#" -gt 0 ]; do
  case "$1" in
    --lag) shift; EXTRA+=(-PktLag=75 -PktLoss=1) ;;
    --drop) shift; DROP=1 ;;
    *) break ;;
  esac
done
set -- "${EXTRA[@]}" "$@"
if editor_running; then
  echo "NET REFUSED: an editor or game has this project open; close it first."; exit 3
fi
rm -f "$LOG_DIR"/net-*.log
STARTED=()
# At a steady 60 frames a second, as in play: unlimited, a guest runs out of room for its moves; asleep, macOS allows 15.
# launch <log name> <map or address> [args...]: PID is the one started.
launch() {
  local log="$LOG_DIR/net-$1.log" where="$2"; shift 2
  "$EDITOR_APP" "$UPROJECT" "$where" -game -nosteam -nullrhi -nosound -unattended -nosplash -SandboxNetAuto -SandboxSeed=1 \
    -SandboxTeam=Elves:Guards,Warriors,Brute -ExecCmds="t.MaxFPS 60,p.NetShowCorrections 1" -NSAppSleepDisabled YES -abslog="$log" "$@" >/dev/null 2>&1 &
  PID=$!
  STARTED+=("$PID")
}
stop() { kill "$1" 2>/dev/null; wait "$1" 2>/dev/null; }
stop_all() { local pid; for pid in "${STARTED[@]}"; do stop "$pid"; done; }
trap stop_all EXIT
# await <seconds> <pattern> <log name> <pid>...: until the log has it, a process is gone or time is up.
await() {
  local until=$((SECONDS + $1)) pattern="$2" log="$LOG_DIR/net-$3.log" pid; shift 3
  while [ "$SECONDS" -lt "$until" ]; do
    grep -qE "$pattern" "$log" 2>/dev/null && return 0
    for pid in "$@"; do kill -0 "$pid" 2>/dev/null || return 1; done
    sleep 1
  done
  return 1
}

launch host "SkirmishArena?listen" "$@"; HOST=$PID
await 90 "SANDBOX_NET match=0 phase=Waiting" host "$HOST"
# One whose map is another is put out, and the host waits for the next.
launch kicked 127.0.0.1 -SandboxNetBadMap "$@"; KICKED=$PID
await 90 "SANDBOX_NET told: " kicked "$HOST" "$KICKED"
stop "$KICKED"
launch guest 127.0.0.1 "$@"; GUEST=$PID
END=$((SECONDS + SECONDS_MAX))
if await "$SECONDS_MAX" "SANDBOX_NET match=1 phase=Fighting" guest "$HOST" "$GUEST"; then
  # One more is turned away while they fight.
  launch late 127.0.0.1 "$@"; LATE=$PID
  await 90 "SANDBOX_NET told: " late "$HOST" "$LATE"
  stop "$LATE"
fi
ACTIVE_GUEST=guest
ACTIVE_PID="$GUEST"
if [ -n "$DROP" ]; then
  # Let the first guest run its fighting checks and save its rejoin URL, then kill it without warning.
  await $((END - SECONDS)) "SANDBOX_NET led=" guest "$HOST" "$GUEST"
  kill -9 "$GUEST" 2>/dev/null; wait "$GUEST" 2>/dev/null
  # Wait for the host to notice the drop and pause the match.
  await 30 "SANDBOX_NET paused=1" host "$HOST"
  # A second process starts at the main menu and clicks Rejoin using the saved URL.
  launch rejoin SkirmishArena -SandboxNetRejoin "$@"; REJOIN=$PID
  ACTIVE_GUEST=rejoin
  ACTIVE_PID="$REJOIN"
  await 60 "SANDBOX_NET paused=0" host "$HOST" "$REJOIN"
fi
# Through the first match, the rematch from the other ends, and into the one on a new map.
for WHO in host "$ACTIVE_GUEST"; do await $((END - SECONDS)) "SANDBOX_NET match=3 phase=Arranging" "$WHO" "$HOST" "$ACTIVE_PID"; done
stop_all
trap - EXIT
touch "$LOG_DIR"/net-{host,guest,kicked,late}.log
if [ -n "$DROP" ]; then
  touch "$LOG_DIR/net-rejoin.log"
  python3 "$LIB_DIR/check_net.py" --drop "$LOG_DIR"/net-{host,guest,kicked,late,rejoin}.log
else
  python3 "$LIB_DIR/check_net.py" "$LOG_DIR"/net-{host,guest,kicked,late}.log
fi
RC=$?
echo "(full logs: $LOG_DIR/net-*.log)"
exit "$RC"
