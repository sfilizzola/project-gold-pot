#!/usr/bin/env bash
# Self-tests for the ue helper scripts. Run: bash scripts/tests/selftest.sh
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
LIB="$HERE/../lib"
FX="$HERE/fixtures"
FAILS=0
check() { # name expected_exit actual_exit [output pattern] [output]
  local name="$1" want="$2" got="$3" pat="${4:-}" out="${5:-}"
  if [ "$want" != "$got" ] || { [ -n "$pat" ] && ! grep -q -- "$pat" <<<"$out"; }; then
    echo "FAIL: $name (exit want=$want got=$got pattern='$pat')"; echo "$out" | sed 's/^/    /'; FAILS=$((FAILS+1))
  else echo "ok:   $name"; fi
}
run_filter() { out=$(python3 "$LIB/filter_log.py" "$@" 2>&1); rc=$?; }

run_filter "$FX/build_ok.log";    check "filter passes clean build" 0 $rc "ERRORS: 0" "$out"
run_filter "$FX/build_fail.log";  check "filter fails on compiler error" 1 $rc "ERRORS: 1" "$out"
run_filter "$FX/editor_crash.log";check "filter fails on crash marker" 1 $rc "CRASH: yes" "$out"
run_filter "$FX/noise_only.log" --allowlist "$FX/allow.txt"
check "filter ignores allowlisted noise" 0 $rc "ERRORS: 0" "$out"

run_check() { out=$(python3 "$LIB/check_run.py" "$@" 2>&1); rc=$?; }
run_check "$FX/run_ok.log";           check "run passes with 4-dummy dump" 0 $rc "RUN PASS" "$out"
run_check "$FX/run_no_dump.log";      check "run fails without dump markers" 1 $rc "RUN FAIL" "$out"
run_check "$FX/run_two_dummies.log";  check "run fails with wrong dummy count" 1 $rc "expected 4 dummies" "$out"
run_check "$FX/editor_crash.log";     check "run fails on crash" 1 $rc "RUN FAIL" "$out"

run_report() { out=$(python3 "$LIB/parse_test_report.py" "$@" 2>&1); rc=$?; }
run_report "$FX/test_report_fail.json"
check "report: failures fail and name the test" 1 $rc "FAIL.*SkirmishSandbox.Move.OnlyPossessedMoves" "$out"
run_report "$FX/test_report_pass.json";   check "report: all success passes" 0 $rc "TESTS PASS: 3 passed" "$out"
run_report "$FX/test_report_empty.json";  check "report: zero tests ran is a failure" 1 $rc "no tests ran" "$out"
run_report "$FX/does_not_exist.json";     check "report: missing report is a failure" 1 $rc "TESTS FAIL" "$out"

run_shot() { out=$(python3 "$LIB/check_shot.py" "$@" 2>&1); rc=$?; }
: > "$FX/empty.png"
run_shot "$FX/run_ok.log" "$FX/tiny.png";       check "shot: ready log + valid png passes" 0 $rc "SHOT PASS" "$out"
run_shot "$FX/run_no_dump.log" "$FX/tiny.png";  check "shot: arena never ready fails" 1 $rc "arena" "$out"
run_shot "$FX/run_ok.log" "$FX/missing.png";    check "shot: missing image fails" 1 $rc "SHOT FAIL" "$out"
run_shot "$FX/run_ok.log" "$FX/empty.png";      check "shot: empty image fails" 1 $rc "SHOT FAIL" "$out"
rm -f "$FX/empty.png"

# live bridge: node selection and the no-editor path
out=$(cd "$LIB" && python3 -c "
import live_client as l
nodes=[{'node_id':'a','project_root':'/other/Proj/'},{'node_id':'b','project_root':'/x/mine/'}]
print(l.find_node(nodes,'/x/mine')['node_id'], l.find_node(nodes,'/nope'))" 2>&1); rc=$?
check "live: picks the node for this project only" 0 $rc "^b None" "$out"
if pgrep -f "[U]nrealEditor.*SkirmishSandbox.uproject" >/dev/null; then echo "skip: live no-editor test (an editor is open)"; else
  SECONDS=0; out=$(python3 "$LIB/live_client.py" status 2>&1); rc=$?
  check "live: no editor gives exit 4 with a clear message" 4 $rc "no editor reachable" "$out"
  [ "$SECONDS" -le 15 ] || { echo "FAIL: live status took ${SECONDS}s (must not hang)"; FAILS=$((FAILS+1)); }
fi

[ "$FAILS" -eq 0 ] && echo "ALL PASS" || { echo "$FAILS FAILED"; exit 1; }
