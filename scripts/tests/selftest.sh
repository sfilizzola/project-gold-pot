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
out=$(python3 -m unittest discover -s "$HERE" -p 'test_*.py' 2>&1); rc=$?; check "python unit tests" 0 $rc "OK" "$out"

run_filter() { out=$(python3 "$LIB/filter_log.py" "$@" 2>&1); rc=$?; }

run_filter "$FX/build_ok.log";    check "filter passes clean build" 0 $rc "ERRORS: 0" "$out"
run_filter "$FX/build_fail.log";  check "filter fails on compiler error" 1 $rc "ERRORS: 1" "$out"
run_filter "$FX/editor_crash.log";check "filter fails on crash marker" 1 $rc "CRASH: yes" "$out"
run_filter "$FX/noise_only.log" --allowlist "$FX/allow.txt"
check "filter ignores allowlisted noise" 0 $rc "ERRORS: 0" "$out"

run_check() { out=$(python3 "$LIB/check_run.py" "$@" 2>&1); rc=$?; }
run_check "$FX/run_ok.log";           check "run passes with 4-character dump" 0 $rc "RUN PASS" "$out"
run_check "$FX/run_no_dump.log";      check "run fails without dump markers" 1 $rc "RUN FAIL" "$out"
run_check "$FX/run_two_characters.log";  check "run fails with wrong character count" 1 $rc "expected 4 characters" "$out"
run_check "$FX/editor_crash.log";     check "run fails on crash" 1 $rc "RUN FAIL" "$out"

run_report() { out=$(python3 "$LIB/parse_test_report.py" "$@" 2>&1); rc=$?; }
run_report "$FX/test_report_fail.json"
check "report: failures fail and name the test" 1 $rc "FAIL.*SkirmishSandbox.Move.OnlyPossessedMoves" "$out"
run_report "$FX/test_report_pass.json";   check "report: all success passes" 0 $rc "TESTS PASS: 3 passed" "$out"
run_report "$FX/test_report_empty.json";  check "report: zero tests ran is a failure" 1 $rc "no tests ran" "$out"
run_report "$FX/does_not_exist.json";     check "report: missing report is a failure" 1 $rc "TESTS FAIL" "$out"

# A menu shot opens the screen it is asked for, so no team is added to the launch.
SHOTDIR="$(mktemp -d)"; printf '#!/bin/bash\necho "$*" > "$SHOT_ARGS"\n' > "$SHOTDIR/app"; chmod +x "$SHOTDIR/app"
SHOT_ARGS="$SHOTDIR/args" bash -c 'LIB_DIR="$1"; LOG_DIR="$2"; PROJECT_DIR="$2"; EDITOR_APP="$2/app"; UPROJECT=x
  editor_running() { return 1; }; shift 2; source "$LIB_DIR/cmd_shot.sh"' _ "$LIB" "$SHOTDIR" "$SHOTDIR/out.png" -SandboxMenu=Main >/dev/null 2>&1
grep -q -- '-SandboxMenu=Main' "$SHOTDIR/args" && ! grep -q -- '-SandboxTeam=' "$SHOTDIR/args"; check "shot: a menu shot launches without a team" 0 $?
rm -rf "$SHOTDIR"

run_shot() { out=$(python3 "$LIB/check_shot.py" "$@" 2>&1); rc=$?; }
: > "$FX/empty.png"
run_shot "$FX/run_ok.log" "$FX/tiny.png";       check "shot: ready log + valid png passes" 0 $rc "SHOT PASS" "$out"
run_shot "$FX/run_no_dump.log" "$FX/tiny.png";  check "shot: arena never ready fails" 1 $rc "arena" "$out"
run_shot "$FX/run_ok.log" "$FX/missing.png";    check "shot: missing image fails" 1 $rc "SHOT FAIL" "$out"
run_shot "$FX/run_ok.log" "$FX/empty.png";      check "shot: empty image fails" 1 $rc "SHOT FAIL" "$out"
rm -f "$FX/empty.png"

# live bridge: editor-side request handler (pure, runs outside Unreal)
PYDIR="$HERE/../../Content/Python"
bridge() { out=$(cd "$PYDIR" && python3 -c "$1" 2>&1); rc=$?; }
bridge "import agent_bridge as b, json
r=json.loads(b.handle(json.dumps({'token':'t0k','code':'print(1+1)'}), 't0k'))
print(r['success'], r['output'].strip())"
check "bridge: runs code with the right token and captures output" 0 $rc "^True 2" "$out"
bridge "import agent_bridge as b, json
r=json.loads(b.handle(json.dumps({'token':'WRONG','code':'print(1)'}), 't0k'))
print(r['success'], r['error'])"
check "bridge: wrong token is rejected" 0 $rc "^False bad token" "$out"
bridge "import agent_bridge as b, json
r=json.loads(b.handle('not json', 't0k')); print(r['success'], r['error'])"
check "bridge: malformed request is rejected" 0 $rc "^False bad request" "$out"
bridge "import agent_bridge as b, json
r=json.loads(b.handle(json.dumps({'token':'t0k','code':'raise ValueError(\"boom\")'}), 't0k'))
print(r['success'], 'boom' in r['output'])"
check "bridge: a raising script reports failure with the traceback" 0 $rc "^False True" "$out"

# live client: reading the bridge file
cl() { out=$(cd "$LIB" && python3 -c "$1" 2>&1); rc=$?; }
cl "import live_client as l; print(l.read_bridge('/nonexistent/bridge.json'))"
check "client: missing bridge file means no editor" 0 $rc "^None" "$out"
printf 'garbage' > "$FX/bridge_bad.json"
cl "import live_client as l; print(l.read_bridge('$FX/bridge_bad.json'))"
check "client: malformed bridge file means no editor" 0 $rc "^None" "$out"
rm -f "$FX/bridge_bad.json"
echo '{"port": 1, "token": "x", "pid": 999999}' > "$FX/bridge_stale.json"
cl "import live_client as l; print(l.read_bridge('$FX/bridge_stale.json'))"
check "client: bridge file of a dead editor means no editor" 0 $rc "^None" "$out"
rm -f "$FX/bridge_stale.json"
if pgrep -f "[U]nrealEditor.*SkirmishSandbox.uproject" >/dev/null; then echo "skip: live no-editor test (an editor is open)"; else
  SECONDS=0; out=$(python3 "$LIB/live_client.py" status 2>&1); rc=$?
  check "live: no editor gives exit 4 with a clear message" 4 $rc "no editor reachable" "$out"
  [ "$SECONDS" -le 15 ] || { echo "FAIL: live status took ${SECONDS}s (must not hang)"; FAILS=$((FAILS+1)); }
fi

# scripts/ue test: which tests run, and when the record of a passed run moves. A fake editor writes the report.
REPO="$(mktemp -d)"
( cd "$REPO" && git init -q && git config user.email t@example.com && git config user.name t &&
  echo 'Saved/' > .gitignore && git add -A && git commit -qm first )
STUBS="$(mktemp -d)"
cat > "$STUBS/editor" <<'STUB'
#!/usr/bin/env bash
list= log=
for a in "$@"; do
  case "$a" in
    -abslog=*) log="${a#*=}" ;;
    -ReportExportPath=*) mkdir -p "${a#*=}" && cp "$REPORT_FIXTURE" "${a#*=}/index.json" ;;
    -ExecCmds=*) echo "${a#*=}" >> "$STUB_CALLS"; case "$a" in *"Automation List"*) list=1 ;; esac ;;
  esac
done
if [ -n "$list" ]; then
  mkdir -p "$(dirname "$log")"
  for n in Move.OnlyPossessedMoves Spawn.FourCharactersInsideArena Switch.SelectByIndexAndCycle ${STUB_EXTRA:-}; do
    printf "LogAutomationCommandLine: Display: \t'SkirmishSandbox.%s'\n" "$n"
  done > "$log"
fi
[ -z "${STUB_WRITES:-}" ] || echo edited > "$STUB_WRITES"
STUB
chmod +x "$STUBS/editor"
ue_test() { # fixture args...
  local fixture="$1"; shift
  : > "$STUBS/calls"
  out=$(REPORT_FIXTURE="$FX/$fixture" STUB_CALLS="$STUBS/calls" bash -c '
    LIB_DIR="$1"; PROJECT_DIR="$2"; LOG_DIR="$2/Saved/AgentLogs"; UPROJECT="$2/x.uproject"; EDITOR_CMD="$3"; mkdir -p "$LOG_DIR"
    editor_running() { return 1; }; timeout() { shift; "$@"; }
    build_project() { echo build >> "$STUB_CALLS"; return "${STUB_BUILD_RC:-0}"; }
    shift 3; source "$LIB_DIR/cmd_test.sh"' _ "$LIB" "$REPO" "$STUBS/editor" "$@" 2>&1); rc=$?
}
record() { git -C "$REPO" rev-parse -q --verify refs/worktree/ue/last-passed || echo none; }
same() { [ "$2" = "$3" ]; check "$1" 0 $?; }

ue_test test_report_fail.json
same "test: a failing run leaves no record" none "$(record)"
ue_test test_report_pass.json Some.Filter
check "test: a filter is passed through" 0 $rc "RunTests Some.Filter;" "$(cat "$STUBS/calls")"
same "test: a filtered pass leaves no record" none "$(record)"
ue_test test_report_pass.json --changed
check "test: with no record, --changed runs everything" 0 $rc "Automation List;" "$(cat "$STUBS/calls")"
first="$(record)"; [ "$first" != none ]; check "test: a passing run records what it tested" 0 $?
mkdir -p "$REPO/docs"; echo x > "$REPO/docs/x.md"
ue_test test_report_pass.json --changed
check "test: only documents changed runs nothing" 0 $rc "nothing to run" "$out"
[ ! -s "$STUBS/calls" ]; check "test: nothing to run starts no editor" 0 $?
mkdir -p "$REPO/Source/SkirmishSandbox/Sight" "$REPO/Source/SkirmishSandbox/Map"; echo x > "$REPO/Source/SkirmishSandbox/Sight/SkirmishSight.cpp"
before="$(record)"
ue_test test_report_fail.json --changed
check "test: a changed area runs its filter" 1 $rc "RunTests ^SkirmishSandbox.Sight.;" "$(cat "$STUBS/calls")"
same "test: a failing run drops the record" none "$(record)"
rm "$REPO/Source/SkirmishSandbox/Sight/SkirmishSight.cpp"
ue_test test_report_pass.json --changed
check "test: after a failure --changed runs everything, so it is not forgotten" 0 $rc "Automation List;" "$(cat "$STUBS/calls")"
check "test: a full run builds first" 0 $rc "^build" "$(head -1 "$STUBS/calls")"
before="$(record)"; echo z > "$REPO/Source/SkirmishSandbox/Sight/SkirmishSight.cpp"
STUB_BUILD_RC=1 ue_test test_report_pass.json --changed
check "test: a failed build runs no tests" 1 $rc "^build$" "$(cat "$STUBS/calls")"
same "test: a failed build starts no editor" 1 "$(wc -l < "$STUBS/calls" | tr -d ' ')"
same "test: a failed build leaves the record" "$before" "$(record)"
STUB_WRITES="$REPO/Source/SkirmishSandbox/Map/MapPlan.cpp" ue_test test_report_pass.json
check "test: with no argument everything runs" 0 $rc "Automation List;" "$(cat "$STUBS/calls")"
ue_test test_report_pass.json --changed
check "test: a file edited during a run is picked up next time" 0 $rc "MapPlan.cpp: Map Movement" "$out"
UE_TEST_SHARDS=2 ue_test test_report_pass.json
same "test: a full run starts one editor per shard and one to list" 3 "$(grep -c Automation "$STUBS/calls")"
echo y > "$REPO/docs/x.md"
STUB_EXTRA=Map.Forgotten ue_test test_report_pass.json
check "test: a listed test that no editor ran fails the run" 1 $rc "NOT RUN  SkirmishSandbox.Map.Forgotten" "$out"
same "test: and drops the record" none "$(record)"
[ -f "$REPO/Saved/AgentLogs/failed/list.log" ]; check "test: a failed run keeps its logs" 0 $?
before="$(record)"
mkdir -p "$REPO/Source/SkirmishSandbox/Combat" "$REPO/Source/SkirmishSandbox/Player"
echo '#include "Player/C.h"' > "$REPO/Source/SkirmishSandbox/Combat/A.cpp"; : > "$REPO/Source/SkirmishSandbox/Player/C.h"
ue_test test_report_pass.json
check "test: a new boundary violation fails the run" 1 $rc "NEW    Combat/A.cpp -> Player/C.h" "$out"
[ ! -s "$STUBS/calls" ]; check "test: and starts no editor" 0 $?
same "test: and leaves the record alone" "$before" "$(record)"
rm -rf "$REPO" "$STUBS"

[ "$FAILS" -eq 0 ] && echo "ALL PASS" || { echo "$FAILS FAILED"; exit 1; }
