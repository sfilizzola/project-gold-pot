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

[ "$FAILS" -eq 0 ] && echo "ALL PASS" || { echo "$FAILS FAILED"; exit 1; }
