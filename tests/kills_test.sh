#!/bin/bash
# usage: kills_test.sh <path to the measure binary>
# Tests of the kills scenario that need neither the engine nor game files: the measure tool on ordinary
# commands, the per-run report and the per-speed summary on canned bot output, and the argument checks of
# run_kills.sh. Run by scripts/test.sh.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
MEASURE=${1:?usage: kills_test.sh <path to the measure binary>}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
FAILS=0 CHECKS=0
check() {  # check <description> <command...>: passes when the command succeeds
  local what=$1
  shift
  CHECKS=$((CHECKS + 1))
  if ! "$@"; then
    FAILS=$((FAILS + 1))
    echo "FAIL: $what" >&2
  fi
}
has() { [[ $1 == *"$2"* ]]; }                 # has <text> <substring>
equals() { [[ $1 == "$2" ]]; }                # equals <a> <b>
file_has() { grep -qF -- "$2" "$1"; }  # file_has <file> <substring>

# --- measure --------------------------------------------------------------------------------------
"$MEASURE" "$T/r1" 10 sh -c 'exit 3'
check "measure passes the exit code" equals $? 3
check "report has exit=3" file_has "$T/r1" "exit=3 signal=0 timeout=0"

"$MEASURE" "$T/r2" 10 sh -c 'kill -9 $$'
check "measure reports a signal as 128 + signal" equals $? 137
check "report has signal=9" file_has "$T/r2" "signal=9"

START=$(date +%s)
"$MEASURE" "$T/r3" 1 sleep 30
check "measure times out with 124" equals $? 124
END=$(date +%s)
check "the time limit stops the command early" [ $((END - START)) -lt 10 ]
check "report has timeout=1" file_has "$T/r3" "timeout=1"

"$MEASURE" "$T/r4" 10 /nonexistent/command 2> /dev/null
check "measure reports a missing command as 127" equals $? 127

"$MEASURE" "$T/r5" 10 sh -c 'echo out; echo err >&2' > "$T/o5" 2> "$T/e5"
read -r GOT < "$T/o5"
check "the command's stdout is passed through" equals "$GOT" out
read -r GOT < "$T/e5"
check "the command's stderr is passed through" equals "$GOT" err
check "report has a peak memory" grep -qE 'maxrss_kb=[1-9][0-9]*' "$T/r5"

"$MEASURE" "$T/r6" 0 true 2> /dev/null
check "measure rejects a zero time limit" equals $? 125
"$MEASURE" "$T/r6" 2> /dev/null
check "measure rejects missing arguments" equals $? 125

# --- kills_report.sh ------------------------------------------------------------------------------
report() {  # report <bot log text> <measure report text>: one run of 20 kills at x10
  printf '%s\n' "$1" > "$T/log"
  printf '%s\n' "$2" > "$T/rep"
  "$ROOT/scripts/kills_report.sh" x10 1 12345 20 "$T/log" "$T/rep"
}
CLEAN="exit=0 signal=0 timeout=0"
L=$(report '[run] run 1/1: 19 of 20 kills
[run] run 1/1 done: 20 kills, level 2, xp 510, leaving the game
[bot] exit 0' "wall=11.040 user=0.600 sys=0.200 cpu=0.800 maxrss_kb=19558 $CLEAN")
check "good run" equals "$L" "[kills] speed=x10 run=1 seed=12345 target=20 kills=20 ok=1 wall=11.0s cpu=0.8s cpu%=7.2 rss=19.1MB fail=none"

L=$(report '[run] run 1/1: 7 of 20 kills
[run] run 1/1: 12 of 20 kills' "wall=600.000 user=9.000 sys=1.000 cpu=10.000 maxrss_kb=20000 exit=0 signal=0 timeout=1")
check "a timeout keeps the kills so far" has "$L" "kills=12 ok=0"
check "a timeout is classified" has "$L" "fail=timeout"

L=$(report '[run] run 1/1: 3 of 20 kills' "wall=5.000 user=1.000 sys=0.000 cpu=1.000 maxrss_kb=20000 exit=0 signal=11 timeout=0")
check "a crash is classified" has "$L" "kills=3 ok=0 wall=5.0s cpu=1.0s cpu%=20.0 rss=19.5MB fail=crash"

L=$(report '[bot] FAIL: no path to the target
[bot] exit 1' "wall=30.000 user=1.000 sys=0.000 cpu=1.000 maxrss_kb=20000 exit=1 signal=0 timeout=0")
check "a bot failure is classified" has "$L" "fail=bot_fail"
check "a bot failure keeps its reason" has "$L" 'reason="no path to the target"'

L=$(report '[run] run 1/1 done: 15 kills, level 2, xp 1, leaving the game
[bot] exit 0' "wall=30.000 user=1.000 sys=0.000 cpu=1.000 maxrss_kb=20000 $CLEAN")
check "fewer kills than asked is a failure" has "$L" "kills=15 ok=0 wall=30.0s cpu=1.0s cpu%=3.3 rss=19.5MB fail=short"

L=$(report '' "wall=1.000 user=0.000 sys=0.000 cpu=0.000 maxrss_kb=20000 $CLEAN")
check "no bot output is a failure" has "$L" "kills=0 ok=0"

: > "$T/empty"
L=$("$ROOT/scripts/kills_report.sh" x1 2 7 20 "$T/log" "$T/empty")
check "a missing measure report is a failure" has "$L" "ok=0 wall=0.0s cpu=0.0s cpu%=0.0 rss=0.0MB fail=no_report"

# --- kills_summary.sh -----------------------------------------------------------------------------
S=$("$ROOT/scripts/kills_summary.sh" << 'LINES'
[kills] speed=x1 run=1 seed=1 target=20 kills=20 ok=1 wall=100.0s cpu=2.0s cpu%=2.0 rss=19.0MB fail=none
[kills] speed=x1 run=2 seed=2 target=20 kills=20 ok=1 wall=110.0s cpu=2.2s cpu%=2.0 rss=19.5MB fail=none
[kills] speed=x10 run=1 seed=1 target=20 kills=20 ok=1 wall=12.0s cpu=1.0s cpu%=8.3 rss=19.1MB fail=none
[kills] speed=x10 run=2 seed=2 target=20 kills=9 ok=0 wall=600.0s cpu=9.0s cpu%=1.5 rss=21.0MB fail=timeout
LINES
)
COUNT=$(grep -c '^.kills-summary' <<< "$S" || true)
check "one summary line per speed" equals "$COUNT" 2
check "summary of a clean speed" has "$S" "speed=x1 runs=2 ok=2 failed=0 (timeout=0 crash=0 bot_fail=0 short=0 no_report=0) kills=40/40 kills/s=0.19 wall=105.0s (100.0 to 110.0) cpu=2.1s (2.0 to 2.2) cpu%=2.0 rss_peak=19.5MB"
check "summary counts a timeout" has "$S" "speed=x10 runs=2 ok=1 failed=1 (timeout=1 crash=0 bot_fail=0 short=0 no_report=0) kills=29/40"
check "summary means ignore the failed run" has "$S" "kills/s=1.67 wall=12.0s (12.0 to 12.0)"
check "summary peak memory covers every run" has "$S" "rss_peak=21.0MB"

# --- run_kills.sh argument checks (they fail before anything is started) -----------------------------
rk() { env -u D2_MPQ_DIR "$@" 2>&1; }
RK=$ROOT/scripts/run_kills.sh
OUT=$("$RK" 2>&1 || true)
check "no argument prints the usage" has "$OUT" "usage: run_kills.sh"
OUT=$(rk "$RK" x10 0 || true)
check "repeats must be positive" has "$OUT" "[repeats] must be a positive integer"
OUT=$(rk KILLS=101 "$RK" x10 || true)
check "KILLS above 100 is refused" has "$OUT" "KILLS must be 1 to 100"
OUT=$(rk KILLS=abc "$RK" x10 || true)
check "KILLS must be a number" has "$OUT" "KILLS must be a positive integer"
OUT=$(rk KILLS_SEED=-1 "$RK" x10 || true)
check "KILLS_SEED must be a number" has "$OUT" "KILLS_SEED must be"
OUT=$(rk "$RK" x10 1 not-an-assignment || true)
check "extra arguments must be VAR=value" has "$OUT" "VAR=value"
OUT=$(rk "$RK" x99 || true)
check "an unknown speed is refused" has "$OUT" 'unknown speed "x99"'
OUT=$(rk "$RK" x10 || true)
check "D2_MPQ_DIR is required" has "$OUT" "D2_MPQ_DIR"

echo "$CHECKS checks, $FAILS failures"
[ "$FAILS" -eq 0 ]
