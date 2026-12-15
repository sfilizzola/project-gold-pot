# scripts/ue log [n] — errors and warnings from the newest project log.
N="${1:-20}"
LATEST="$(ls -t "$PROJECT_DIR"/Saved/Logs/*.log 2>/dev/null | head -1)"
if [ -z "$LATEST" ]; then echo "No project log found in Saved/Logs."; exit 1; fi
echo "Log: $LATEST"
filter_log "$LATEST" | head -n $((N + 3))
exit "${PIPESTATUS[0]}"
