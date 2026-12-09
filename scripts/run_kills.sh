#!/bin/bash
# usage: run_kills.sh <speeds> [repeats] [VAR=value ...]
# Kills scenario: the example bot of d2-headless-bot-api (stage R, one game) kills KILLS monsters in Blood Moor
# while this script measures its wall time, CPU time and peak memory. Runs are sequential, one process at a time.
#   <speeds>   comma separated presets: x1 (real time), x4, x10, x18, x30 (see docs/METHODOLOGY.md), e.g. x1,x10,x18
#   [repeats]  runs per speed (default 1); run r uses map seed KILLS_SEED + r - 1, the same seeds at every speed
#   VAR=value  passed to the bot after the preset, e.g. BOT_FPS=300 BOT_PUMP_MS=25
# Environment: D2_MPQ_DIR (required), KILLS (kills asked, 1 to 100, default 20), KILLS_SEED (default 12345),
#   KILLS_TIMEOUT (seconds per run, default 600), BENCH_D2S (default saves/Barbarian.d2s), BENCH_BASE_PORT
#   (default 4100; the bot listens on base + 1), KILLS_LINES (also save the [kills] lines to this file),
#   KILLS_LOGS (keep each run's bot output in this folder), BOT_API_SRC (your own bot API checkout).
# Prints one [kills] line per run and one [kills-summary] line per speed. Exit code 0 only if every run got its kills.
set -euo pipefail
[ $# -ge 1 ] || { sed -n '2,12p' "$0" >&2; exit 2; }
SPEEDS=$1; REPEATS=${2:-1}
shift $(($# >= 2 ? 2 : 1))
die() { echo "run_kills.sh: $*" >&2; exit 2; }
positive() { [[ $2 =~ ^[1-9][0-9]*$ ]] || die "$1 must be a positive integer, got \"$2\""; }
KILLS=${KILLS:-20}; SEED=${KILLS_SEED:-12345}; TIMEOUT=${KILLS_TIMEOUT:-600}
positive "[repeats]" "$REPEATS"; positive KILLS "$KILLS"; positive KILLS_TIMEOUT "$TIMEOUT"
[[ $SEED =~ ^[0-9]+$ ]] || die "KILLS_SEED must be a non-negative integer, got \"$SEED\""
[ "$KILLS" -le 100 ] || die "KILLS must be 1 to 100 (the bot's limit), got $KILLS"
for v in "$@"; do [[ $v =~ ^[A-Z_][A-Z0-9_]*=.*$ ]] || die "extra arguments must look like VAR=value, got \"$v\""; done
IFS=, read -r -a LIST <<< "$SPEEDS"
# Sets FPS to the BOT_FPS and BOT_PUMP_MS of a preset; x1 leaves both unset (real time).
preset() {
  case $1 in
    x1) FPS=() ;;
    x4) FPS=(BOT_FPS=100 BOT_PUMP_MS=25) ;;
    x10) FPS=(BOT_FPS=250 BOT_PUMP_MS=25) ;;
    x18) FPS=(BOT_FPS=500 BOT_PUMP_MS=25) ;;
    x30) FPS=(BOT_FPS=1000 BOT_PUMP_MS=25) ;;
    *) die "unknown speed \"$1\": use x1, x4, x10, x18 or x30" ;;
  esac
}
FPS=()
for sp in "${LIST[@]}"; do preset "$sp"; done
ROOT=$(cd "$(dirname "$0")/.." && pwd)
: "${D2_MPQ_DIR:?set D2_MPQ_DIR to your own Diablo II 1.14d folder}"
BOT=${BOT_API_SRC:-$ROOT/build/bot-api}/build/simple_bot
[ -x "$ROOT/build/measure" ] && [ -x "$BOT" ] || die "missing build/measure or the bot: run scripts/build_kills.sh first"
D2S=${BENCH_D2S:-$ROOT/saves/Barbarian.d2s}
[ -f "$D2S" ] || die "no save at $D2S (set BENCH_D2S)"
PORT=$((${BENCH_BASE_PORT:-4100} + 1))
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
: > "$T/lines.txt"
for sp in "${LIST[@]}"; do
  preset "$sp"
  for r in $(seq 1 "$REPEATS"); do
    seed=$((SEED + r - 1))
    log=$T/bot_${sp}_$r.log; rep=$T/measure_${sp}_$r.txt
    # env -u: a stray BOT_* variable of the caller must not change the scenario.
    env -u BOT_FPS -u BOT_PUMP_MS "${FPS[@]}" "$@" D2_MPQ_DIR="$D2_MPQ_DIR" BOT_D2S="$D2S" BOT_STAGE=R BOT_RUNS=1 BOT_KILLS="$KILLS" \
      BOT_SEED="$seed" BOT_PORT="$PORT" "$ROOT/build/measure" "$rep" "$TIMEOUT" "$BOT" > "$log" 2>&1 || true
    "$ROOT/scripts/kills_report.sh" "$sp" "$r" "$seed" "$KILLS" "$log" "$rep" | tee -a "$T/lines.txt"
    if [ -n "${KILLS_LOGS:-}" ]; then mkdir -p "$KILLS_LOGS" && cp "$log" "$KILLS_LOGS/"; fi
  done
done
"$ROOT/scripts/kills_summary.sh" < "$T/lines.txt" | tee "$T/summary.txt"
if [ -n "${KILLS_LINES:-}" ]; then cat "$T/lines.txt" "$T/summary.txt" > "$KILLS_LINES"; fi
! grep -q ' ok=0 ' "$T/lines.txt"
