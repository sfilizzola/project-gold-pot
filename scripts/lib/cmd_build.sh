# scripts/ue build — build the editor target; print errors only.
if editor_running; then
  echo "BUILD REFUSED: an Unreal editor has this project open. Save work and quit it first."
  exit 3
fi
LOG="$LOG_DIR/build.log"
"$BUILD_TOOL" SkirmishSandboxEditor "$PLATFORM" Development \
  -project="$UPROJECT" -WaitMutex -DisableAdaptiveUnity >"$LOG" 2>&1
RC=$?
filter_log "$LOG"
FRC=$?
if [ "$RC" -eq 0 ] && [ "$FRC" -eq 0 ]; then
  echo "BUILD PASS (full log: $LOG)"; exit 0
fi
echo "BUILD FAIL (build exit=$RC, full log: $LOG)"; exit 1
