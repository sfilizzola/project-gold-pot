# scripts/ue test [--changed|filter] — run automation tests headlessly and judge the report.
# No argument runs everything, --changed the areas changed since the last pass, a filter just that.
if editor_running; then
  echo "TESTS REFUSED: an editor has this project open; close it first."; exit 3
fi
cd "$PROJECT_DIR" || exit 2
SELECT="$LIB_DIR/select_tests.py"
FILTER="${1:-SkirmishSandbox}"
TESTED=""   # the snapshot to record on a pass; a filtered run records nothing
if [ -z "${1:-}" ] || [ "$1" = "--changed" ]; then
  # Taken before the run, so that a file edited while the tests run is picked up next time.
  TESTED="$(python3 "$SELECT" snapshot)" || exit 2
fi
if [ "${1:-}" = "--changed" ]; then
  FILTER="$(python3 "$SELECT" changed "$(git rev-parse -q --verify refs/ue/last-passed)")" || exit 2
  case "$FILTER" in
    NONE) python3 "$SELECT" record "$TESTED"; echo "TESTS PASS: nothing to run"; exit 0 ;;
    ALL) FILTER="SkirmishSandbox" ;;
  esac
  echo "running: $FILTER"
fi
REPORT="$LOG_DIR/test-report"
LOG="$LOG_DIR/test.log"
rm -rf "$REPORT" "$LOG"
timeout 600 "$EDITOR_CMD" "$UPROJECT" -ExecCmds="Automation RunTests $FILTER; Quit" \
  -unattended -nop4 -nosplash -NullRHI -log -abslog="$LOG" -ReportExportPath="$REPORT" >/dev/null 2>&1
python3 "$LIB_DIR/parse_test_report.py" "$REPORT/index.json"
RC=$?
if [ "$RC" -eq 0 ] && [ -n "$TESTED" ]; then python3 "$SELECT" record "$TESTED"; fi
echo "(full log: $LOG)"
exit "$RC"
