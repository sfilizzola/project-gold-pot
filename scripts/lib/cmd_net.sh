# scripts/ue net [seconds] [--lag] [game args...] — a host and a guest on this machine play a match by themselves; judge their logs.
# --lag: a round trip of 150 ms, and 1% of the packets lost.
SECONDS_MAX="${1:-240}"
[ "$#" -gt 0 ] && shift
if [ "${1:-}" = "--lag" ]; then shift; set -- -PktLag=75 -PktLoss=1 "$@"; fi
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
# Through the first match, the rematch from the other ends, and into the one on a new map.
for WHO in host guest; do await $((END - SECONDS)) "SANDBOX_NET match=3 phase=Arranging" "$WHO" "$HOST" "$GUEST"; done
stop_all
trap - EXIT
touch "$LOG_DIR"/net-{host,guest,kicked,late}.log
python3 "$LIB_DIR/check_net.py" "$LOG_DIR"/net-{host,guest,kicked,late}.log
RC=$?
echo "(full logs: $LOG_DIR/net-*.log)"
exit "$RC"
