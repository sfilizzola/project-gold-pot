# scripts/ue test [--changed|filter] — run automation tests headlessly and judge the reports.
# No argument runs everything, --changed the areas changed since the last pass, a filter just that.
# The include check runs first, in every mode, without an editor.
# A full or --changed run builds first; a failed one makes the next --changed run everything.
# Everything is split over UE_TEST_SHARDS editors (default 3).
if editor_running; then
  echo "TESTS REFUSED: an editor has this project open; close it first."; exit 3
fi
cd "$PROJECT_DIR" || exit 2
SELECT="$LIB_DIR/select_tests.py"
SHARD="$LIB_DIR/shard_tests.py"
python3 "$LIB_DIR/check_boundaries.py" "$PROJECT_DIR" || exit 1

editor() { # log report command
  timeout 600 "$EDITOR_CMD" "$UPROJECT" -ExecCmds="$3; Quit" \
    -unattended -nop4 -nosplash -NullRHI -log -abslog="$1" -ReportExportPath="$2" >/dev/null 2>&1
}

type build_project >/dev/null 2>&1 || build_project() { ( source "$LIB_DIR/cmd_build.sh" ); }

keep_logs() { # of the last failed run
  rm -rf "$LOG_DIR/failed"; mkdir -p "$LOG_DIR/failed"; cp -R "$@" "$LOG_DIR/failed/" 2>/dev/null
  echo "(logs kept in $LOG_DIR/failed)"
}

run_filtered() {
  local report="$LOG_DIR/test-report" log="$LOG_DIR/test.log" rc
  rm -rf "$report" "$log"
  editor "$log" "$report" "Automation RunTests $1"
  python3 "$LIB_DIR/parse_test_report.py" "$report/index.json"; rc=$?
  echo "(full log: $log)"
  [ "$rc" -eq 0 ] || keep_logs "$log" "$report"
  return "$rc"
}

run_everything() {
  local filters filter i=0 rc reports=()
  rm -rf "$LOG_DIR"/shard-* "$LOG_DIR/list.log"
  # Shards are balanced from the last run's list; this run's list, made alongside, says what had to run.
  filters="$(python3 "$SHARD" plan "$LOG_DIR/listed.log" "${UE_TEST_SHARDS:-3}")" || return 2
  editor "$LOG_DIR/list.log" "$LOG_DIR/shard-list" "Automation List" &
  while IFS= read -r filter; do
    i=$((i+1)); mkdir -p "$LOG_DIR/shard-$i"
    editor "$LOG_DIR/shard-$i/test.log" "$LOG_DIR/shard-$i/report" "Automation RunTests $filter" &
    reports+=("$LOG_DIR/shard-$i/report/index.json")
  done <<< "$filters"
  wait
  python3 "$SHARD" merge "$LOG_DIR/list.log" "${reports[@]}"; rc=$?
  [ -s "$LOG_DIR/list.log" ] && cp "$LOG_DIR/list.log" "$LOG_DIR/listed.log"
  echo "(logs: $LOG_DIR/shard-*/test.log)"
  [ "$rc" -eq 0 ] || keep_logs "$LOG_DIR/list.log" "$LOG_DIR"/shard-[0-9]*
  return "$rc"
}

FILTER="${1:-}"
TESTED=""   # the snapshot to record on a pass; a filtered run records nothing
if [ -z "$FILTER" ] || [ "$FILTER" = "--changed" ]; then
  # Taken before the run, so that a file edited while the tests run is picked up next time.
  TESTED="$(python3 "$SELECT" snapshot)" || exit 2
fi
if [ "$FILTER" = "--changed" ]; then
  FILTER="$(python3 "$SELECT" changed "$(git rev-parse -q --verify refs/worktree/ue/last-passed)")" || exit 2
  case "$FILTER" in
    NONE) python3 "$SELECT" record "$TESTED"; echo "TESTS PASS: nothing to run"; exit 0 ;;
    ALL) FILTER=""; echo "running: everything" ;;
    *) echo "running: $FILTER" ;;
  esac
fi
# What is recorded as tested must be what was built.
if [ -n "$TESTED" ]; then build_project || exit 1; fi
if [ -n "$FILTER" ]; then run_filtered "$FILTER"; else run_everything; fi
RC=$?
if [ -n "$TESTED" ]; then
  if [ "$RC" -eq 0 ]; then python3 "$SELECT" record "$TESTED"
  # Forget the record, so that a later narrow pass cannot hide this failure: the next --changed runs everything.
  else git update-ref -d refs/worktree/ue/last-passed; fi
fi
exit "$RC"
