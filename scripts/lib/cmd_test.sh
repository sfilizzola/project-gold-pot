# scripts/ue test [--changed|filter] — run automation tests headlessly and judge the reports.
# No argument runs everything, --changed the areas changed since the branch left dev, a filter just that.
# The include check runs first, in every mode, without an editor.
# A full or --changed run builds first. Everything is split over UE_TEST_SHARDS editors (default 3).
if editor_running; then
  echo "TESTS REFUSED: an editor has this project open; close it first."; exit 3
fi
cd "$PROJECT_DIR" || exit 2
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
if [ -z "$FILTER" ] || [ "$FILTER" = "--changed" ]; then BUILD=1; else BUILD=; fi
if [ "$FILTER" = "--changed" ]; then
  REASONS="$LOG_DIR/changed.txt"
  FILTER="$(python3 "$LIB_DIR/select_tests.py" 2> "$REASONS")" || { cat "$REASONS"; exit 2; }
  cat "$REASONS"
  if [ "$FILTER" = "NONE" ]; then
    # A file of no area can still break the build.
    if grep -q "left for the full run" "$REASONS"; then build_project || exit 1; fi
    echo "TESTS PASS: nothing to run"; exit 0
  fi
  echo "running: $FILTER"
fi
if [ -n "$BUILD" ]; then build_project || exit 1; fi
if [ -n "$FILTER" ]; then run_filtered "$FILTER"; else run_everything; fi
