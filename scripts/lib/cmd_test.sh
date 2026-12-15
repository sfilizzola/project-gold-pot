# scripts/ue test [filter] — run automation tests headlessly and judge the report.
FILTER="${1:-SkirmishSandbox}"
if editor_running; then
  echo "TESTS REFUSED: an editor has this project open; close it first."; exit 3
fi
REPORT="$LOG_DIR/test-report"
LOG="$LOG_DIR/test.log"
rm -rf "$REPORT" "$LOG"
timeout 600 "$EDITOR_CMD" "$UPROJECT" -ExecCmds="Automation RunTests $FILTER; Quit" \
  -unattended -nop4 -nosplash -NullRHI -log -abslog="$LOG" -ReportExportPath="$REPORT" >/dev/null 2>&1
python3 "$LIB_DIR/parse_test_report.py" "$REPORT/index.json"
RC=$?
echo "(full log: $LOG)"
exit "$RC"
